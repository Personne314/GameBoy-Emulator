#pragma once

#include <array>
#include <cstdint>

#include "gameboy/memory/memory.h"
#include "gameboy/video/framebuffer.hpp"



class PPU
{
public:

	PPU(Memory &memory) : 
		m_memory(memory)
	{}

	void reset()
	{
		m_frame.fill(0);
		m_lcdc = 0;
		m_stat = 0;
		m_scy = 0;
		m_scx = 0;
		m_ly = 0;
		m_lyc = 0;
		m_bgp = 0;
		m_obp0 = 0;
		m_obp1 = 0;
		m_wy = 0;
		m_wx = 0;
		m_mode = Mode::HBLANK;
		m_dot = 0;
		m_line = 0;	
		m_bug_read = false;
		m_bug_write = false;
		m_stat_line = false;
		m_first_line = false;
		m_interrupts = 0;
		m_sprites = {};
		m_sprite_count = 0;
		m_next_sprite = 0;
		m_sprite_wait = 0;
		m_x = 0;
		m_warmup = 0;
		m_discard = 0;
		m_fetch_step = 0;
		m_fetch_x = 0;
		m_tile = 0;
		m_low = 0;
		m_high = 0;
		m_fifo_low = 0;
		m_fifo_high = 0;
		m_fifo_size = 0;
		m_obj_fifo = {};
		m_wy_hit = 0;
		m_in_window = false;
		m_window_line = 0;
	}

	uint8_t tick_mcycle(); // Returns IF bits (0 VBlank, 1 STAT)
	void apply_oam_bug();

	uint8_t read(uint16_t address) const; // FF40-FF4B except FF46
	void write(uint16_t address, uint8_t value);

	bool vram_accessible() const
	{
		return m_mode != Mode::DRAW;
	}

	bool oam_accessible() const
	{
		return m_mode != Mode::DRAW && m_mode != Mode::SCAN;
	}

	void touch_oam(bool write)
	{
		(write ? m_bug_write : m_bug_read) = true;
	}

	const Frame &frame() const
	{
		return m_framebuffers.acquire();
	}

private:

	enum class Mode : uint8_t
	{
		HBLANK = 0,
		VBLANK = 1,
		SCAN = 2,
		DRAW = 3
	};

	struct Sprite
	{
		uint8_t y;
		uint8_t x;
		uint8_t tile;
		uint8_t attr;
	};

	struct ObjPixel
	{
		uint8_t color{0};
		uint8_t attr{0};
	};

	bool enabled() const
	{
		return m_lcdc & 0x80;
	}

	void step_dot();
	void next_line();
	void scan_oam();
	void start_draw();
	void draw_dot();
	void fetch_dot();
	void load_sprite(const Sprite &sprite);
	void output_pixel(uint8_t bg_color);
	void update_stat();

	Memory &m_memory;
	Frame m_frame{};
	FrameBuffers m_framebuffers{};
	bool m_bug_read{false};
	bool m_bug_write{false};
	bool m_first_line{false};

	// PPU Registers.
	uint8_t m_lcdc{0x91};
	uint8_t m_stat{0};
	uint8_t m_scy{0};
	uint8_t m_scx{0};
	uint8_t m_ly{0};
	uint8_t m_lyc{0};
	uint8_t m_bgp{0xFC};
	uint8_t m_obp0{0xFF};
	uint8_t m_obp1{0xFF};
	uint8_t m_wy{0};
	uint8_t m_wx{0};

	// PPU state.
	Mode m_mode{Mode::SCAN};
	int32_t m_dot{0};
	int32_t m_line{0};
	bool m_stat_line{false};
	uint8_t m_interrupts{0};

	// Line sprites.
	std::array<Sprite, 10> m_sprites{};
	int32_t m_sprite_count{0};
	int32_t m_next_sprite{0};
	int32_t m_sprite_wait{0};

	// Fetch and FIFO.
	int32_t m_x{0};
	int32_t m_warmup{0};
	int32_t m_discard{0};
	int32_t m_fetch_step{0};
	int32_t m_fetch_x{0};
	uint8_t m_tile{0};
	uint8_t m_low{0};
	uint8_t m_high{0};
	uint8_t m_fifo_low{0};
	uint8_t m_fifo_high{0};
	int32_t m_fifo_size{0};
	std::array<ObjPixel, 8> m_obj_fifo{};

	// Window.
	bool m_wy_hit{false};
	bool m_in_window{false};
	int32_t m_window_line{0};

};
