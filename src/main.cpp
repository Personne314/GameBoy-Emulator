
#include "gameboy/gameboy.h"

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
	float volume = 0.5f;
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

		// Render the frame.
		BeginDrawing();
		ClearBackground({16, 16, 20, 255});
		const float scale = std::min(
			static_cast<float>(GetScreenWidth()) / WIDTH,
			static_cast<float>(GetScreenHeight()) / HEIGHT
		);
		const float draw_width = WIDTH * scale;
		const float draw_height = HEIGHT * scale;
		const Rectangle destination = {
			(GetScreenWidth() - draw_width)  * 0.5f,
			(GetScreenHeight() - draw_height) * 0.5f,
			draw_width, draw_height
		};
		DrawTexturePro(
			screen, {0, 0, static_cast<float>(WIDTH), static_cast<float>(HEIGHT)},
			destination, {0, 0}, 0.0f, WHITE
		);
		if (GetTime() < volume_display_until) {
			const char *text = TextFormat("Volume: %d%%", (int32_t)(volume * 100)
			);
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
