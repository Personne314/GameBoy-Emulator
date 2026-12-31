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
		m_idu(bus),
		m_control(m_registers, m_alu, m_idu, bus)
	{}

	void reset()
	{
		m_registers = Registers();
		m_control.reset();
	}

	bool tick_mcycle() 
	{
		return m_control.tick_mcycle();
	}

	bool stopped() const
	{
		return m_control.m_stopped;
	}
	void wake()
	{
		m_control.m_stopped = false;
	}

private:

	Registers m_registers;
	ALU m_alu;
	IDU m_idu;
	ControlUnit m_control;

};
