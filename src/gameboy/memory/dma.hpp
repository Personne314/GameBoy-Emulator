#pragma once

#include <cstdint>

#include "gameboy/memory/bus.h"
#include "gameboy/memory/memory.h"



class DMA
{
public:

	DMA(Bus &bus, Memory &memory) :
		m_bus(bus), m_memory(memory)
	{}

	void reset()
	{
		m_register = 0xFF;
		m_delay = 0;
		m_index = 0;
		m_source = 0;
		m_active = false;
	}

	void tick_mcycle()
	{
		if (m_delay && --m_delay == 0) { // 1 M-cycle of preparation.
			m_source = m_register << 8;
			if (m_source >= 0xE000) m_source -= 0x2000; // Loop in WRAM.
			m_index = 0;
			m_active = true;
		}
		if (!m_active) return;
		m_memory.write_oam(m_index, m_bus.read(m_source + m_index));
		if (++m_index == 0xA0) m_active = false;
	}

	void write(uint8_t value)
	{
		m_register = value;
		m_delay = 2;
	}
	
	uint8_t read() const
	{
		return m_register;
	}
	
	bool active() const
	{
		return m_active;
	}

private:

	Bus &m_bus;
	Memory &m_memory;

	uint8_t m_register{0xFF};
	uint8_t m_delay{0};
	uint8_t m_index{0};
	uint16_t m_source{0};
	bool m_active{false};

};
