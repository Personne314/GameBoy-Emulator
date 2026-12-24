#pragma once

#include "clock.h"
#include "gameboy/cpu/alu.h"
#include "gameboy/cpu/idu.h"
#include "gameboy/cpu/registers.hpp"
#include "gameboy/memory/memory.h"



class GameBoy
{
public:

	GameBoy();

	friend class Clock;

private:

	bool clock_falling();
	bool clock_rising();

	Clock m_clock;
	Registers m_registers;
	ALU m_alu;
	IDU m_idu;
	
	Memory m_memory;

};
