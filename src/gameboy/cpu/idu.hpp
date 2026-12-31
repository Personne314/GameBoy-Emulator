#pragma once

#include "gameboy/memory/bus.h"
#include <cstdint>



class IDU
{
public:

	IDU(Bus &bus) : m_bus(bus) {}

	uint16_t inc(uint16_t value)
	{
		m_bus.touch_oam(value, true); 
		return value + 1;
	}

	uint16_t dec(uint16_t value)
	{
		m_bus.touch_oam(value, true); 
		return value - 1;
	}

private:

	Bus &m_bus;

};
