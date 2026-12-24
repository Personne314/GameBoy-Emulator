#include "gameboy.h"

#include "gameboy/cpu/registers.hpp"



GameBoy::GameBoy() :
	m_clock(this),
	m_registers(),
	m_alu(m_registers),
	m_idu()
{}



bool GameBoy::clock_rising()
{
	const bool machine_rise = m_clock.cycle() % 4 == 0;
	const bool machine_fall = m_clock.cycle() % 4 == 2;
	if (machine_rise) {
		
	}
	return false;
}

bool GameBoy::clock_falling()
{
	return false;
}
