#pragma once

#include "gameboy/cpu/alu.h"
#include "gameboy/cpu/control.h"
#include "gameboy/cpu/idu.hpp"
#include "gameboy/cpu/registers.hpp"



class SharpSM83
{
public:

	SharpSM83(Bus &bus) :
		m_registers(),
		m_alu(m_registers),
		m_idu(),
		m_control(m_registers, m_alu, m_idu, bus)
	{
		m_registers.AF = 0x01B0;
		m_registers.BC = 0x0013;
		m_registers.DE = 0x00D8;
		m_registers.HL = 0x014D;
		m_registers.SP = 0xFFFE;
		m_registers.PC = 0x0100;
	}

	bool tick_mcycle() 
	{
		return m_control.tick_mcycle();
	}

private:

	Registers m_registers;
	ALU m_alu;
	IDU m_idu;
	ControlUnit m_control;

};
