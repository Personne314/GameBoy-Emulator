
#include "gameboy/gameboy.h"

#include <cmath>
#include <cstdint>
#include <raylib.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <exception>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <utility>



static constexpr char LCD_RESPONSE_FS[] = R"GLSL(
#version 330

in vec2 fragTexCoord;
in vec4 fragColor;

uniform sampler2D texture0;
uniform sampler2D previousFrame;

uniform float retention;

out vec4 finalColor;

void main()
{
	vec4 current = texture(texture0, fragTexCoord) * fragColor;

	// RenderTexture2D is vertically flipped in OpenGL.
	vec2 previousUV = vec2(fragTexCoord.x, 1.0 - fragTexCoord.y);
	vec3 previous = texture(previousFrame, previousUV).rgb;

	// Simulate the LCD response time.
	vec3 result = mix(current.rgb, previous, retention);

	finalColor = vec4(result, current.a);
}
)GLSL";


static constexpr char LCD_DISPLAY_FS[] = R"GLSL(
#version 330

in vec2 fragTexCoord;
in vec4 fragColor;

uniform sampler2D texture0;

uniform vec2 resolution;
uniform float pixelGap;
uniform float gridStrength;
uniform float contrast;

out vec4 finalColor;

void main()
{
	vec4 source = texture(texture0, fragTexCoord) * fragColor;

	// Contrast adjustment.
	vec3 color = (source.rgb - 0.5) * contrast + 0.5;

	// Position inside the current Game Boy pixel.
	vec2 pixelPos = fragTexCoord * resolution;
	vec2 local = fract(pixelPos);

	// Distance to the nearest pixel boundary.
	vec2 edge = min(local, 1.0 - local);

	// Anti-alias the pixel boundaries.
	vec2 aa = max(fwidth(pixelPos) * 0.35, vec2(0.001));

	float x = smoothstep(
		pixelGap - aa.x,
		pixelGap + aa.x,
		edge.x
	);

	float y = smoothstep(
		pixelGap - aa.y,
		pixelGap + aa.y,
		edge.y
	);

	// Pixel aperture: darken the separation between pixels.
	float aperture = x * y;

	float grid = mix(1.0 - gridStrength, 1.0, aperture);

	// Avoid applying the grid when pixels are displayed too small.
	float pixelScale = 1.0 / max(fwidth(pixelPos.x), fwidth(pixelPos.y));
	float visibility = smoothstep(1.5, 2.5, pixelScale);

	color *= mix(1.0, grid, visibility);

	finalColor = vec4(clamp(color, 0.0, 1.0), source.a);
}
)GLSL";

static constexpr std::array<Color, 4> DMG_PALETTE = 
{{
	{224, 248, 208, 255},
	{136, 192, 112, 255},
	{ 52, 104,  86, 255},
	{  8,  24,  32, 255}
}};

static AudioBuffer *g_audio_buffer = nullptr;

static void audio_callback(void *buffer_data, uint32_t frames)
{
	auto *output = static_cast<float *>(buffer_data);
	if (g_audio_buffer) g_audio_buffer->pop(output, frames);
	else std::fill_n(output, frames * 2, 0.0f);
}



int32_t main(int32_t argc, char **argv)
{
	if (argc < 2) {
		std::cerr << "Usage: gameboy <rom.gb> [save.sav]\n";
		return 1;
	}
	std::unique_ptr<GameBoy> gameboy = GameBoy::make();

	// Load the cartridge.
	try {
		const std::filesystem::path rom_path = argv[1];
		const std::filesystem::path sav_path = argc >= 3 ? std::filesystem::path(argv[2]) : std::filesystem::path{};
		if (!gameboy->load(rom_path, sav_path)) throw std::runtime_error("Unable to load cartridge");
	} catch (const std::exception &e) {
		std::cerr << "Cartridge error: " << e.what() << '\n';
		return 1;
	}

	// Initialize the window.
	SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
	InitWindow(960, 864, "Game Boy Emulator");
	if (!IsWindowReady()) {
		std::cerr << "Unable to initialize Raylib window\n";
		return 1;
	}
	SetTargetFPS(60);

	// Initialize the audio output.
	InitAudioDevice();
	if (!IsAudioDeviceReady()) {
		std::cerr << "Unable to initialize audio device\n";
		CloseWindow();
		return 1;
	}
	constexpr uint32_t AUDIO_RATE = 48000;
	SetAudioStreamBufferSizeDefault(static_cast<int32_t>(AudioBuffer::TARGET));
	AudioStream audio_stream = LoadAudioStream(AUDIO_RATE, 32, 2);
	if (!IsAudioStreamValid(audio_stream)) {
		std::cerr << "Unable to create audio stream\n";
		CloseAudioDevice();
		CloseWindow();
		return 1;
	}
	g_audio_buffer = &gameboy->audio();
	SetAudioStreamCallback(audio_stream, audio_callback);
	float volume = 0.2f;
	SetAudioStreamVolume(audio_stream, volume);
	gameboy->set_sample_rate(AUDIO_RATE);

	// Create a native-resolution texture.
	Image image = GenImageColor(WIDTH, HEIGHT, BLACK);
	Texture2D screen = LoadTextureFromImage(image);
	UnloadImage(image);
	if (!IsTextureValid(screen)) {
		std::cerr << "Unable to create screen texture\n";
		CloseWindow();
		return 1;
	}
	SetTextureFilter(screen, TEXTURE_FILTER_POINT);

	// CPU-side framebuffer.
	std::array<Color, WIDTH * HEIGHT> pixels{};




	// Load LCD shaders.
	Shader response_shader = LoadShaderFromMemory(nullptr, LCD_RESPONSE_FS);
	Shader display_shader = LoadShaderFromMemory(nullptr, LCD_DISPLAY_FS);

	// Temporal history buffers.
	std::array<RenderTexture2D, 2> history = {
		LoadRenderTexture(WIDTH, HEIGHT),
		LoadRenderTexture(WIDTH, HEIGHT)
	};
	if (!response_shader.id || !display_shader.id || !history[0].id || !history[1].id) {
		std::cerr << "Unable to initialize LCD post-processing\n";
		for (auto &target : history) if (target.id) UnloadRenderTexture(target);
		if (response_shader.id) UnloadShader(response_shader);
		if (display_shader.id) UnloadShader(display_shader);
		UnloadTexture(screen);
		CloseWindow();
		return 1;
	}

	// Initialize history buffers.
	for (auto &target : history) {
		SetTextureFilter(target.texture, TEXTURE_FILTER_POINT);
		BeginTextureMode(target);
		ClearBackground(BLACK);
		EndTextureMode();
	}

	// Shader uniforms.
	const int32_t previous_loc = GetShaderLocation(response_shader, "previousFrame");
	const int32_t retention_loc = GetShaderLocation(response_shader, "retention");
	const int32_t resolution_loc = GetShaderLocation(display_shader, "resolution");
	const int32_t pixel_gap_loc = GetShaderLocation(display_shader, "pixelGap");
	const int32_t grid_strength_loc = GetShaderLocation(display_shader, "gridStrength");
	const int32_t contrast_loc = GetShaderLocation(display_shader, "contrast");

	// LCD parameters.
	const float resolution[] = { (float)(WIDTH), (float)(HEIGHT) };
	const float pixel_gap = 0.05f;
	const float grid_strength = 0.15f;
	const float contrast = 0.9f;
	const float response_time = 0.05f;
	int32_t history_read = 0;
	int32_t history_write = 1;
	bool history_valid = false;

	// Start the emulation.
	std::atomic<bool> emulation_finished{false};
	std::exception_ptr emulation_error;
	std::thread emulation_thread([&]() {
		try {
			if (!gameboy->run()) throw std::runtime_error("Game Boy execution failed");
		} catch (...) {
			emulation_error = std::current_exception();
		}
		emulation_finished.store(true, std::memory_order_release);
	});
	PlayAudioStream(audio_stream);

	// Window and rendering.
	bool postprocessing = true;
	double volume_display_until = 0.0;
	while (!WindowShouldClose() && !emulation_finished.load(std::memory_order_acquire)) {

		// Power off.
		if (IsKeyPressed(KEY_ESCAPE)) break;

		// Directional pad.
		gameboy->joypad().up(IsKeyDown(KEY_W));
		gameboy->joypad().left(IsKeyDown(KEY_A));
		gameboy->joypad().down(IsKeyDown(KEY_S));
		gameboy->joypad().right(IsKeyDown(KEY_D));

		// Action buttons.
		gameboy->joypad().a(IsKeyDown(KEY_E));
		gameboy->joypad().b(IsKeyDown(KEY_LEFT_CONTROL));

		// Start / Select.
		gameboy->joypad().start(IsKeyDown(KEY_ENTER));
		gameboy->joypad().select(IsKeyDown(KEY_LEFT_SHIFT));

		// Post processing.
		if (IsKeyPressed(KEY_P)) postprocessing = !postprocessing;

		// Set the audio volume.
		const float previous_volume = volume;
		if (IsKeyPressed(KEY_UP)) volume = std::min(1.0f, volume + 0.05f);
		if (IsKeyPressed(KEY_DOWN)) volume = std::max(0.0f, volume - 0.05f);
		if (volume != previous_volume) {
			SetAudioStreamVolume(audio_stream, volume);
			volume_display_until = GetTime() + 2.0;
		}

		// Get a frame and convert it into a GPU texture.
		const Frame frame = gameboy->frame();
		for (std::size_t i = 0; i < frame.size(); ++i) {
			pixels[i] = DMG_PALETTE[frame[i] & 0x03];
		}
		UpdateTexture(screen, pixels.data());

		// LCD response pass.
		if (postprocessing) {
			const float dt = GetFrameTime();
			const float retention = history_valid && response_time > 0.0f ? std::exp(-dt / response_time) : 0.0f;
			BeginTextureMode(history[history_write]);
			ClearBackground(BLACK);
			BeginShaderMode(response_shader);
			SetShaderValueTexture(response_shader, previous_loc, history[history_read].texture);
			SetShaderValue(response_shader, retention_loc, &retention, SHADER_UNIFORM_FLOAT);
			DrawTexture(screen, 0, 0, WHITE);
			EndShaderMode();
			EndTextureMode();
			std::swap(history_read, history_write);
			history_valid = true;
		}
		
		// Render the final image.
		BeginDrawing();
		ClearBackground({16, 16, 20, 255});
		const float scale = std::min((float)(GetScreenWidth()) / WIDTH, (float)(GetScreenHeight()) / HEIGHT);
		const float draw_width = WIDTH * scale;
		const float draw_height = HEIGHT * scale;
		const Rectangle destination = {
			(GetScreenWidth() - draw_width) * 0.5f,
			(GetScreenHeight() - draw_height) * 0.5f,
			draw_width, draw_height
		};
		
		// LCD display shader.
		if (postprocessing) {
			BeginShaderMode(display_shader);
			SetShaderValue(display_shader, resolution_loc, resolution, SHADER_UNIFORM_VEC2);
			SetShaderValue(display_shader, pixel_gap_loc, &pixel_gap, SHADER_UNIFORM_FLOAT);
			SetShaderValue(display_shader, grid_strength_loc, &grid_strength, SHADER_UNIFORM_FLOAT);
			SetShaderValue(display_shader, contrast_loc, &contrast, SHADER_UNIFORM_FLOAT);
			DrawTexturePro(
				history[history_read].texture,
				{0, 0, (float)(WIDTH), -(float)(HEIGHT)}, destination,
				{0, 0}, 0.0f, WHITE
			);
		} else {
			DrawTexturePro(
				screen,
				{0, 0, (float)(WIDTH), (float)(HEIGHT)}, destination,
				{0, 0}, 0.0f, WHITE
			);
		}
		if (postprocessing) EndShaderMode();
		
		// Volume overlay.
		if (GetTime() < volume_display_until) {
			const char *text = TextFormat("Volume: %d%%", (int32_t)(volume * 100));
			const int32_t width = MeasureText(text, 18);
			DrawRectangle(10, 10, width + 16, 34, Fade(BLACK, 0.7f));
			DrawText(text, 18, 18, 18, WHITE);
		}
		EndDrawing();

	}

	// Stop the emulation and wait for the worker thread.
	gameboy->stop();
	if (emulation_thread.joinable()) emulation_thread.join();

	// Cleanup.
	StopAudioStream(audio_stream);
	SetAudioStreamCallback(audio_stream, nullptr);
	UnloadAudioStream(audio_stream);
	g_audio_buffer = nullptr;
	CloseAudioDevice();
	UnloadTexture(screen);
	CloseWindow();
	if (emulation_error) {
		try {
			std::rethrow_exception(emulation_error);
		} catch (const std::exception &e) {
			std::cerr << "Emulation error: " << e.what() << '\n';
			return 1;
		} catch (...) {
			std::cerr << "Unknown emulation error\n";
			return 1;
		}
	}
	return 0;

}
