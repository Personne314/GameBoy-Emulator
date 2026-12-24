#include "gameboy/memory/bus.h"



uint8_t Bus::read(uint16_t address)
{
	if (address <= 0x7FFF) return m_cartridge.read(address);
	if (address <= 0x9FFF) return m_memory.read_vram(address - 0x8000);
	if (address <= 0xBFFF) return m_cartridge.read(address);
	if (address <= 0xDFFF) return m_memory.read_wram(address - 0xC000);
	if (address <= 0xFDFF) return m_memory.read_wram(address - 0xE000);
	if (address <= 0xFE9F) return m_memory.read_oam(address - 0xFE00);
	if (address <= 0xFEFF) return 0xFF;
	if (address <= 0xFF7F) return m_memory.read_io(address - 0xFF00);
	if (address <= 0xFFFE) return m_memory.read_hram(address - 0xFF80);
	return m_memory.read_ie();
}

void Bus::write(uint16_t address, uint8_t value)
{
	if (address <= 0x7FFF) {
		m_cartridge.write(address, value);
		return;
	}
	if (address <= 0x9FFF) {
		m_memory.write_vram(address - 0x8000, value);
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
		m_memory.write_oam(address - 0xFE00, value);
		return;
	}
	if (address <= 0xFEFF) return;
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
