#pragma once

#include "gameboy/cpu/alu.h"
#include "gameboy/cpu/idu.hpp"
#include "gameboy/cpu/opcodes.hpp"
#include "gameboy/cpu/registers.hpp"
#include "gameboy/memory/bus.h"
#include <cstdint>



struct Instruction
{
	enum class State : uint8_t
	{
		NONE,      // No instruction is fetched.
		FETCHING,  // The instruction is being fetched.
		FETCHED,   // The instruction has been fetched.
		EXECUTING, // The instruction is being executed.
	};

	Opcode opcode{0};         // Instruction opcode.
	OpcodeCB cb_opcode{0};    // CB instruction opcode.
	uint8_t cycle{0};         // Current cycle in instruction execution.
	uint8_t data{0};          // 8bit data to keep between cycles. 
	uint16_t address{0};      // Address or 16bit data to keep between cycles.
	State state{State::NONE}; // Current state of the instruction execution.
	bool irq{false};          // True if an interruption hans been raised. 
};



class ControlUnit
{
public:

	ControlUnit(Registers &registers, ALU &alu, IDU &idu, Bus &bus) : 
		m_registers(registers), m_alu(alu), m_idu(idu), m_bus(bus)
	{}

	void reset()
	{
		m_current = {};
		m_next = {};
		m_ime = false;
		m_ei_pending = false;
		m_halted = false;
		m_halt_bug = false;
		m_stopped = false;
	}
	
	bool tick_mcycle();
	
	bool m_stopped{false};

private:

	bool execute();
	bool execute_irq();
	bool execute_cb();
	bool execute_main();

	void fetch_instruction();
	uint8_t fetch_byte();

	Registers &m_registers;
	ALU &m_alu;
	IDU &m_idu;
	Bus &m_bus;

	Instruction m_current;
	Instruction m_next;

	bool m_ime{false};
	bool m_ei_pending{false};
	bool m_halted{false};
	bool m_halt_bug{false};

};
