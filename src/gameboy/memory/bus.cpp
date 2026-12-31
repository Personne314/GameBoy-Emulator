#include "gameboy/memory/bus.h"
#include <iostream>

#include "gameboy/memory/dma.hpp"



uint8_t Bus::read(uint16_t address)
{
	touch_oam(address, false);
	if (m_boot_rom_active && address <= 0x00FF) return m_boot_rom[address];
	if (address <= 0x7FFF) return m_cartridge.read(address);
	if (address <= 0x9FFF) {
		if (!m_ppu.vram_accessible()) return 0xFF;
		return m_memory.read_vram(address - 0x8000);
	}
	if (address <= 0xBFFF) return m_cartridge.read(address);
	if (address <= 0xDFFF) return m_memory.read_wram(address - 0xC000);
	if (address <= 0xFDFF) return m_memory.read_wram(address - 0xE000);
	if (address <= 0xFE9F) {
		if (m_dma.active() || !m_ppu.oam_accessible()) return 0xFF;
		return m_memory.read_oam(address - 0xFE00);
	}
	if (address <= 0xFEFF) return 0xFF;
	if (address == 0xFF00) return m_joypad.read();
	if (address >= 0xFF04 && address <= 0xFF07) return m_timer.read(address);
	if (address == 0xFF0F) return m_memory.read_io(0x0F) | 0xE0;
	if (address >= 0xFF10 && address <= 0xFF3F) return m_apu.read(address);
	if (address == 0xFF46) return m_dma.read();
	if (address >= 0xFF40 && address <= 0xFF4B) return m_ppu.read(address);
	if (address <= 0xFF7F) return m_memory.read_io(address - 0xFF00);
	if (address <= 0xFFFE) return m_memory.read_hram(address - 0xFF80);
	return m_memory.read_ie();
}

void Bus::write(uint16_t address, uint8_t value)
{
	touch_oam(address, true);
	if (address <= 0x7FFF) {
		m_cartridge.write(address, value);
		return;
	}
	if (address <= 0x9FFF) {
		if (m_ppu.vram_accessible()) m_memory.write_vram(address - 0x8000, value);
		return;
	}
	if (address <= 0xBFFF) {
		m_cartridge.write(address, value);
		return;
	}
	if (address <= 0xDFFF) {
		m_memory.write_wram(address - 0xC000, value);
		return;
	}
	if (address <= 0xFDFF) {
		m_memory.write_wram(address - 0xE000, value);
		return;
	}
	if (address <= 0xFE9F) {
		if (!m_dma.active() && m_ppu.oam_accessible()) m_memory.write_oam(address - 0xFE00, value);
		return;
	}
	if (address <= 0xFEFF) return;
	if (address == 0xFF00) {
		m_joypad.write(value);
		return;
	}
	if (address == 0xFF02 && value == 0x81) { // Temp print for debug. Will be replaced by a proper serial component later. 
		std::cout << static_cast<char>(m_memory.read_io(0x01)) << std::flush;
	}
	if (address >= 0xFF04 && address <= 0xFF07) {
		m_timer.write(address, value);
		return;
	}
	if (address >= 0xFF10 && address <= 0xFF3F) {
		m_apu.write(address, value);
		return;
	}
	if (address == 0xFF46) {
		m_dma.write(value);
		return;
	}
	if (address >= 0xFF40 && address <= 0xFF4B) {
		m_ppu.write(address, value);
		return;
	}
	if (address == 0xFF50) { 
		if (value) m_boot_rom_active = false;
		return;
	}
	if (address <= 0xFF7F) {
		m_memory.write_io(address - 0xFF00, value);
		return;
	}
	if (address <= 0xFFFE) {
		m_memory.write_hram(address - 0xFF80, value);
		return;
	}
	m_memory.write_ie(value);
}



uint8_t Bus::pending_interrupts() const
{
	return m_memory.read_ie() & m_memory.read_io(0x0F) & 0x1F;
}

void Bus::acknowledge_interrupt(uint8_t bit)
{
	m_memory.write_io(0x0F, m_memory.read_io(0x0F) & ~(1 << bit));
}

void Bus::request_interrupt(uint8_t bit)
{
	// 0 : VBlank
	// 1 : LCD STAT
	// 2 : Timer
	// 3 : Serial
	// 4 : Joypad
	m_memory.write_io(0x0F, m_memory.read_io(0x0F) | (1 << bit));
}

void Bus::touch_oam(uint16_t address, bool write)
{
	if (address >= 0xFE00 && address <= 0xFEFF) m_ppu.touch_oam(write);
}
