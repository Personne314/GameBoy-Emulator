#include "gameboy.h"



GameBoy::GameBoy() :
	m_clock(this),
	m_memory(),
	m_cartridge(),
	m_bus(m_memory, m_cartridge),
	m_sm83(m_bus)
{}



bool GameBoy::clock_rising()
{
	const bool machine_rise = m_clock.cycle() % 4 == 0;
	const bool machine_fall = m_clock.cycle() % 4 == 2;
	if (machine_rise) { // M-Cycle.
		m_sm83.tick_mcycle();
	}
	return false;
}

bool GameBoy::clock_falling()
{
	return false;
}
