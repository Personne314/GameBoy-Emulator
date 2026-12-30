#pragma once

#include <array>
#include <cstdint>

class Memory
{
public:

	Memory() = default;

	
	void reset()
	{
		m_vram.fill(0);
		m_wram.fill(0);
		m_oam.fill(0);
		m_io.fill(0);
		m_hram.fill(0);
		m_ie = 0;
	}

	uint8_t read_vram(uint16_t offset) const noexcept;
	void write_vram(uint16_t offset, uint8_t value) noexcept;

	uint8_t read_wram(uint16_t offset) const noexcept;
	void write_wram(uint16_t offset, uint8_t value) noexcept;

	uint8_t read_oam(uint16_t offset) const noexcept;
	void write_oam(uint16_t offset, uint8_t value) noexcept;

	uint8_t read_io(uint16_t offset) const noexcept;
	void write_io(uint16_t offset, uint8_t value) noexcept;

	uint8_t read_hram(uint16_t offset) const noexcept;
	void write_hram(uint16_t offset, uint8_t value) noexcept;

	uint8_t read_ie() const noexcept;
	void write_ie(uint8_t value) noexcept;

private:

	std::array<uint8_t, 0x2000> m_vram{}; // 8000–9FFF
	std::array<uint8_t, 0x2000> m_wram{}; // C000–DFFF
	std::array<uint8_t, 0x00A0> m_oam{};  // FE00–FE9F
	std::array<uint8_t, 0x0080> m_io{};   // FF00–FF7F
	std::array<uint8_t, 0x007F> m_hram{}; // FF80–FFFE

	uint8_t m_ie{0}; // FFFF ; Interrupt Enable

};
