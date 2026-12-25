#pragma once

#include "clock.h"
#include "cpu/sm83.hpp"
#include "gameboy/memory/bus.h"
#include "gameboy/memory/dma.hpp"
#include "gameboy/memory/memory.h"
#include "gameboy/timer.h"
#include "memory/cartridge.h"



class GameBoy
{
public:

	GameBoy();

	friend class Clock;

private:

	bool clock_falling();
	bool clock_rising();

	Clock m_clock;
	Memory m_memory;
	Cartridge m_cartridge;
	Timer m_timer;
	Bus m_bus;
	DMA m_dma;
	SharpSM83 m_sm83;

};
