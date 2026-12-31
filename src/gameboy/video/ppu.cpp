#include "gameboy/video/ppu.h"

#include <algorithm>
#include <cstdint>
#include <utility>



uint8_t PPU::tick_mcycle()
{
	// Compute 4 PPU dots.
	if (enabled()) for (int32_t i = 0; i < 4; ++i) step_dot();

	// Get, reset and return the interrupts 
	const uint8_t interrupts = m_interrupts;
	m_interrupts = 0;
	return interrupts;
}



uint8_t PPU::read(uint16_t address) const
{
	switch (address) {
	case 0xFF40: return m_lcdc;
	case 0xFF41: return (
		0x80 | m_stat | (m_ly == m_lyc ? 0x04 : 0) | 
		(enabled() ? static_cast<uint8_t>(m_mode) : 0)
	);
	case 0xFF42: return m_scy;
	case 0xFF43: return m_scx;
	case 0xFF44: return m_ly;
	case 0xFF45: return m_lyc;
	case 0xFF47: return m_bgp;
	case 0xFF48: return m_obp0;
	case 0xFF49: return m_obp1;
	case 0xFF4A: return m_wy;
	case 0xFF4B: return m_wx;
	default: return 0xFF;
	}
}

void PPU::write(uint16_t address, uint8_t value)
{
	switch (address) {
	case 0xFF40: {
		const bool was_enabled = enabled();
		m_lcdc = value;

		// Deactivate the PPU.
		if (was_enabled && !enabled()) {
			m_ly = 0;
			m_line = 0;
			m_dot = 0;
			m_mode = Mode::HBLANK;
			m_window_line = 0;
			m_wy_hit = false;
			m_in_window = false;
			m_stat_line = false;
			m_first_line = false;
			m_frame.fill(0);
			m_framebuffers.publish(m_frame);
		
		// Activate the PPU
		} else if (!was_enabled && enabled()) {
			m_mode = Mode::HBLANK;
			m_dot = 4;
			m_first_line = true;
		}
		break;
	}
	case 0xFF41: m_stat = value & 0x78; break;
	case 0xFF42: m_scy = value; break;
	case 0xFF43: m_scx = value; break;
	case 0xFF45: m_lyc = value; break;
	case 0xFF47: m_bgp = value; break;
	case 0xFF48: m_obp0 = value; break;
	case 0xFF49: m_obp1 = value; break;
	case 0xFF4A: m_wy = value; break;
	case 0xFF4B: m_wx = value; break;
	default: break;
	}
}



void PPU::step_dot()
{
	// Do one dot.
	if (m_mode == Mode::DRAW) draw_dot(); 
	++m_dot;
	if (m_first_line && m_dot == 80) {
		m_first_line = false;
		m_sprite_count = 0;
		start_draw();
	}

	// End of sprite searching.
	if (m_mode == Mode::SCAN && m_dot == 80) {
		scan_oam();
		start_draw();
	// 160 pixels are done.
	} else if (m_mode == Mode::DRAW && m_x == WIDTH) {
		m_mode = Mode::HBLANK;
	// Pass to next line.
	} else if (m_dot == 456) {
		next_line();
	}
	if (m_line == 153 && m_dot == 4) m_ly = 0;

	// Update the PPU state.
	update_stat();
}

void PPU::next_line()
{
	m_dot = 0;
	if (m_in_window) ++m_window_line;
	m_in_window = false;

	// Advance the line untile we reach the end of the screen.
	if (++m_line == 154) {
		m_line = 0;
		m_window_line = 0;
		m_wy_hit = false;
	}
	m_ly = m_line;

	// Scan if there is a line to draw next, VBLANK if we are done.
	if (m_line < HEIGHT) {
		m_mode = Mode::SCAN;
	} else if (m_line == HEIGHT) {
		m_mode = Mode::VBLANK;
		m_interrupts |= 0x01;
		m_framebuffers.publish(m_frame);
	}
}

void PPU::scan_oam()
{
	const int32_t height = (m_lcdc & 0x04) ? 16 : 8;
	m_sprite_count = 0;

	// Loop over the 40 entry in OAM and get the first 10 sprites that crosses the current line.
	for (int32_t i = 0; i < 40 && m_sprite_count < 10; ++i) {
		const int32_t y = m_memory.read_oam(i*4) - 16;
		if (m_ly < y || m_ly >= y + height) continue;
		m_sprites[m_sprite_count++] = {
			m_memory.read_oam(i*4),
			m_memory.read_oam(i*4+1),
			m_memory.read_oam(i*4+2),
			m_memory.read_oam(i*4+3)
		};
	}

	// Sort by X then th order in OAM.
	std::stable_sort(
		m_sprites.begin(), m_sprites.begin() + m_sprite_count,
		[](const Sprite &a, const Sprite &b) { return a.x < b.x; }
	);
}

void PPU::start_draw()
{
	m_mode = Mode::DRAW;
	if (m_ly == m_wy) m_wy_hit = true;
	m_x = 0;
	m_warmup = 6;
	m_discard = m_scx & 7;
	m_fetch_step = 0;
	m_fetch_x = 0;
	m_fifo_size = 0;
	m_next_sprite = 0;
	m_sprite_wait = 0;
	m_obj_fifo.fill({});
}

void PPU::draw_dot()
{
	if (m_warmup > 0) {
		--m_warmup;
		return;
	}

	// Suspend the drawing while loading a sprite.
	if (m_sprite_wait > 0) {
		if (--m_sprite_wait == 0) load_sprite(m_sprites[m_next_sprite++]);
		return;
	}
	if (m_fifo_size > 0 && m_discard == 0 && (m_lcdc & 0x02) &&
		m_next_sprite < m_sprite_count && m_sprites[m_next_sprite].x <= m_x + 8) {
		m_sprite_wait = 6;
		return;
	}

	// Clear on window start.
	if (!m_in_window && (m_lcdc & 0x20) && m_wy_hit && m_x + 7 >= m_wx) {
		m_in_window = true;
		m_fifo_size = 0;
		m_fetch_step = 0;
		m_fetch_x = 0;
		m_discard = m_wx < 7 ? 7 - m_wx : 0;
	}

	// Draw one pixel.
	if (m_fifo_size > 0) {
		const uint8_t color = ((m_fifo_high >> 6) & 2) | (m_fifo_low >> 7);
		m_fifo_low <<= 1;
		m_fifo_high <<= 1;
		--m_fifo_size;
		if (m_discard > 0) --m_discard;
		else output_pixel(color);
	}
	fetch_dot();
}

void PPU::fetch_dot()
{
	const int32_t y = m_in_window ? m_window_line : (m_ly + m_scy) & 0xFF;

	// Fetch a bloc of 8 pixel.
	// This is done in 3 reading, one every 2 dot.
	if (m_fetch_step < 6) {
		++m_fetch_step;
		if (m_fetch_step == 2) {
			const uint16_t map = (m_lcdc & (m_in_window ? 0x40 : 0x08)) ? 0x1C00 : 0x1800;
			const int32_t x = m_in_window ? m_fetch_x : m_scx / 8 + m_fetch_x;
			m_tile = m_memory.read_vram(map + (y / 8) * 32 + (x & 31));
		} else if (m_fetch_step == 4 || m_fetch_step == 6) {
			const int32_t base = (m_lcdc & 0x10) ? m_tile * 16 : 0x1000 + static_cast<int8_t>(m_tile) * 16;
			const int32_t address = base + (y % 8) * 2;
			if (m_fetch_step == 4) m_low = m_memory.read_vram(address);
			else m_high = m_memory.read_vram(address + 1);
		}
	}

	// Send them in the FIFO.
	if (m_fetch_step == 6 && m_fifo_size == 0) {
		m_fifo_low = m_low;
		m_fifo_high = m_high;
		m_fifo_size = 8;
		m_fetch_step = 0;
		++m_fetch_x;
	}
}

void PPU::load_sprite(const Sprite &sprite)
{
	const int32_t height = (m_lcdc & 0x04) ? 16 : 8;
	int32_t row = m_ly - (sprite.y - 16);
	if (row < 0 || row >= height) return;
	if (sprite.attr & 0x40) row = height - 1 - row; // Vertical flip as needed

	// Get the lower and upper bit of the tile.
	const uint8_t tile = height == 16 ? sprite.tile & 0xFE : sprite.tile;
	const uint8_t low = m_memory.read_vram(tile*16 + row*2);
	const uint8_t high = m_memory.read_vram(tile*16 + row*2 + 1);

	const int32_t skip = m_x + 8 - sprite.x; // Detect the part that is outside at the left of the screen.
	for (int32_t i = skip; i < 8; ++i) {
		const int32_t bit = (sprite.attr & 0x20) ? i : 7 - i; // Horizontal flip if needed.
		const uint8_t color = ((low >> bit) & 1) | (((high >> bit) & 1) << 1);
		ObjPixel &slot = m_obj_fifo[i - skip];
		if (slot.color == 0) slot = {color, sprite.attr}; // First sprite has higher priority.
	}
}

void PPU::output_pixel(uint8_t bg_color)
{
	if (!(m_lcdc & 0x01)) bg_color = 0;

	// Get the first element from FIFO.
	const ObjPixel obj = m_obj_fifo[0];
	std::copy(m_obj_fifo.begin() + 1, m_obj_fifo.end(), m_obj_fifo.begin());
	m_obj_fifo[7] = {};

	// Get the definitive color of the pixel.
	uint8_t color = bg_color;
	uint8_t palette = m_bgp;
	const bool behind = (obj.attr & 0x80) && bg_color != 0;
	if (obj.color != 0 && !behind && (m_lcdc & 0x02)) {
		color = obj.color;
		palette = (obj.attr & 0x10) ? m_obp1 : m_obp0;
	}

	// Store the value in the framebuffer and advance to the next pixel.
	m_frame[m_ly * WIDTH + m_x] = (palette >> (color * 2)) & 0x03;
	++m_x;
}

void PPU::update_stat()
{
	// Detect conditions activated by the user.
	const bool line = 
		((m_stat & 0x40) && m_ly == m_lyc) ||
		((m_stat & 0x20) && m_mode == Mode::SCAN) ||
		((m_stat & 0x10) && m_mode == Mode::VBLANK) ||
		((m_stat & 0x08) && m_mode == Mode::HBLANK);

	// Generate an interrupt on a rising line only.
	if (line && !m_stat_line) m_interrupts |= 0x02;
	m_stat_line = line;
}



void PPU::apply_oam_bug()
{
	const bool read = std::exchange(m_bug_read, false);
	const bool write = std::exchange(m_bug_write, false);
	const int32_t row = m_dot / 4; // 1 OAM line is 8bytes.
	
	// Combinated corruption.
	if (!enabled() || m_mode != Mode::SCAN || row == 0 || !(read || write)) return;

	// Combinated corruption.
	const int32_t cur = row * 8;
	const int32_t prev = cur - 8;
	const int32_t two = cur - 16;
	if (read && write && row >= 4 && row != 19) {

		// Compute the coruption for previous line.
		for (int32_t i = 0; i < 2; ++i) {
			const uint8_t a = m_memory.read_oam(two+i);
			const uint8_t b = m_memory.read_oam(prev+i);
			const uint8_t c = m_memory.read_oam(cur+i);
			const uint8_t d = m_memory.read_oam(prev+4+i);
			m_memory.write_oam(prev+i, (b & (a | c | d)) | (a & c & d));
		}

		// Copy the previous line.
		for (int32_t i = 0; i < 8; ++i) {
			const uint8_t v = m_memory.read_oam(prev+i);
			m_memory.write_oam(cur+i, v);
			m_memory.write_oam(two+i, v);
		}
	}

	// Usual corruption.
	for (int32_t i = 0; i < 2; ++i) {
		const uint8_t a = m_memory.read_oam(cur+i);
		const uint8_t b = m_memory.read_oam(prev+i);
		const uint8_t c = m_memory.read_oam(prev+4+i);
		m_memory.write_oam(cur+i, read ? b | (a & c) : ((a ^ c) & (b ^ c)) ^ c);
	}
	for (int32_t i = 2; i < 8; ++i) m_memory.write_oam(cur+i, m_memory.read_oam(prev+i));
}
