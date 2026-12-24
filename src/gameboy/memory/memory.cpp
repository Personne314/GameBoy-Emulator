#include "gameboy/memory/memory.h"

#include <cassert>



uint8_t Memory::read_vram(uint16_t offset) const noexcept
{
	assert(offset < m_vram.size());
	return m_vram[offset];
}

void Memory::write_vram(uint16_t offset, uint8_t value) noexcept
{
	assert(offset < m_vram.size());
	m_vram[offset] = value;
}

uint8_t Memory::read_wram(uint16_t offset) const noexcept
{
	assert(offset < m_wram.size());
	return m_wram[offset];
}

void Memory::write_wram(uint16_t offset, uint8_t value) noexcept
{
	assert(offset < m_wram.size());
	m_wram[offset] = value;
}

uint8_t Memory::read_oam(uint16_t offset) const noexcept
{
	assert(offset < m_oam.size());
	return m_oam[offset];
}

void Memory::write_oam(uint16_t offset, uint8_t value) noexcept
{
	assert(offset < m_oam.size());
	m_oam[offset] = value;
}

uint8_t Memory::read_io(uint16_t offset) const noexcept
{
	assert(offset < m_io.size());
	return m_io[offset];
}

void Memory::write_io(uint16_t offset, uint8_t value) noexcept
{
	assert(offset < m_io.size());
	m_io[offset] = value;
}

uint8_t Memory::read_hram(uint16_t offset) const noexcept
{
	assert(offset < m_hram.size());
	return m_hram[offset];
}

void Memory::write_hram(uint16_t offset, uint8_t value) noexcept
{
	assert(offset < m_hram.size());
	m_hram[offset] = value;
}

uint8_t Memory::read_ie() const noexcept
{
	return m_ie;
}

void Memory::write_ie(uint8_t value) noexcept
{
	m_ie = value;
}
