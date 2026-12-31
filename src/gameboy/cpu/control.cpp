#include "gameboy/cpu/control.h"
#include "gameboy/cpu/opcodes.hpp"
#include <cstdint>
#include <utility>

using enum Instruction::State;



// This defines the CONDITIONs : 0 NZ, 1 Z, 2 NC, 3 C
#define CONDITION(cc) (((((cc) & 2) ? m_registers.c() : m_registers.z())) == (((cc) & 1) != 0))



bool ControlUnit::tick_mcycle()
{
	if (m_current.state == NONE && m_next.state == FETCHED) {
		std::swap(m_current, m_next);
		m_current.state = EXECUTING;
		m_next = Instruction();
	}
	bool can_fetch = true;
	if (m_current.state == EXECUTING) {
		can_fetch = execute();
		if (can_fetch) m_current = Instruction();
	}
	if ((m_next.state != FETCHED) && can_fetch) fetch_instruction();
	return false;
}



bool ControlUnit::execute()
{
	if (m_current.irq) return execute_irq();
	if (m_current.opcode == Opcode::PREFIX_CB) return execute_cb();
	return execute_main();
}



bool ControlUnit::execute_irq()
{
	switch (m_current.cycle++) {
	case 0:
		m_ime = false; 
		return false;
	case 1: 
		m_registers.SP = m_idu.dec(m_registers.SP);
		return false;
	case 2:
		m_bus.write(m_registers.SP, m_registers.PC >> 8);
		m_registers.SP = m_idu.dec(m_registers.SP);
		return false;
	case 3: {
		const uint8_t pending = m_bus.pending_interrupts();
		const uint8_t low = m_registers.PC & 0xFF;
		m_registers.PC = 0;
		for (uint8_t bit = 0; bit < 5; ++bit) {
			if (pending & (1 << bit)) {
				m_bus.acknowledge_interrupt(bit);
				m_registers.PC = 0x40 + bit * 8;
				break;
			}
		}
		m_bus.write(m_registers.SP, low);
		return false;
	}
	default: return true;
	}
}

bool ControlUnit::execute_cb()
{
	static constexpr uint8_t (ALU::*shifts[8])(uint8_t) = 
	{
		&ALU::rotate_left_circular,
		&ALU::rotate_right_circular,
		&ALU::rotate_left_through_carry,
		&ALU::rotate_right_through_carry,
		&ALU::shift_left_arithmetic,
		&ALU::shift_right_arithmetic,
		&ALU::swap_nibbles,
		&ALU::shift_right_logical,
	};
	const uint8_t op = (uint8_t)m_current.cb_opcode;

	const uint8_t group = op >> 6;   // Operation group (shift, bit, res, set).
	const uint8_t n = (op >> 3) & 7; // Shift type or bit number.
	const uint8_t reg = op & 7;      // Target register id. 
	const bool mem = reg == 6;       // 6 == HL means an address so we target the memory. 

	// If target is HL, the first cycle is loading the value at address in HL.
	if (mem && m_current.cycle == 0) {
		m_current.data = m_bus.read(m_registers.HL);
		++m_current.cycle;
		return false;
	}

	// If target is HL, last cycle is writing so we cannot prefetch and delay the return true.
	if (mem && m_current.cycle == 2) return true;

	// Get the operation parameter and performs it.
	uint8_t value = mem ? m_current.data : m_registers.reg(reg);
	switch (group) {
	case 0: value = (m_alu.*shifts[n])(value); break;
	case 1: m_alu.test_bit(value, n); return true;
	case 2: value = m_alu.reset_bit(value, n); break;
	case 3: value = m_alu.set_bit(value, n); break;
	}

	// Store the result.
	if (!mem) {
		m_registers.reg(reg) = value;
		return true;
	} else {
		m_bus.write(m_registers.HL, value);
		++m_current.cycle;
		return false;
	}
}

bool ControlUnit::execute_main()
{
	static constexpr uint8_t (ALU::*ops[8])(uint8_t, uint8_t) = {
		&ALU::add,
		&ALU::adc,
		&ALU::sub,
		&ALU::sbc,
		&ALU::and_,
		&ALU::xor_,
		&ALU::or_,
		&ALU::sub,
	};
	const uint8_t op = (uint8_t)m_current.opcode;
	const uint8_t x = op >> 6;        // Bits 7-6, 1 is LD, 2 the ALU and 0,3 other operators.
	const uint8_t y = (op >> 3) & 7;  // Bits 5-3, either destination, operation or condition depending of the case.
	const uint8_t z = op & 7;         // Bits 2-0, source register or subgroup depending of the case.
	const uint8_t rr = (op >> 4) & 3; // Bits 5-4, pair BC, DE, HL, SP (or AF for PUSH/POP) for some instructions.

	const uint8_t cycle = m_current.cycle++; // Current cycle. 
	uint8_t &data = m_current.data;
	uint16_t &addr = m_current.address;
	uint8_t &a = m_registers.A;

	// HALT and STOP.
	if (m_current.opcode == Opcode::HALT) {
		if (!m_bus.pending_interrupts()) m_halted = true;
		else if (m_ime) --m_registers.PC; // EI ; HALT
		else m_halt_bug = true;
		return true;
	}
	if (m_current.opcode == Opcode::STOP) {
		const bool pending = m_bus.pending_interrupts();
		if (!pending) ++m_registers.PC; // STOP is 2bytes.
		if (m_bus.button_down()) {
			if (!pending) m_halted = true;
		} else {
			m_bus.write(0xFF04, 0); // DIV is set to 0.
			m_stopped = true;
		}
		return true;
	}

	// 40-7F. LD r, r' operations.
	if (x == 1) {
		// 0: read from memory, 1: write in register.
		if (z == 6) { // LD r, (HL)
			if (cycle == 0) {
				data = m_bus.read(m_registers.HL);
				return false;
			}
			m_registers.reg(y) = data;

		// 0: write in memory from register.
		} else if (y == 6) { // LD (HL), r
			if (cycle == 0) { 
				m_bus.write(m_registers.HL, m_registers.reg(z)); 
				return false;
			}

		// 0: register to register, no memory usage. 
		} else {
			m_registers.reg(y) = m_registers.reg(z);
		}
		return true;
	}

	// 80-BF, C6 CE D6 DE E6 EE F6 FE. ALU A, r / (HL) / n operations.
	if (x == 2 || (x == 3 && z == 6)) {
		// Parameter fetching. (x == 3 || z == 6) are ALU operations with immediate value.
		if ((x == 3 || z == 6) && cycle == 0) {
			data = x == 3 ? fetch_byte() : m_bus.read(m_registers.HL);
			return false;
		}

		// Retrive the parameter and performs the operation.
		const uint8_t v = (x == 3 || z == 6) ? data : m_registers.reg(z);
		const uint8_t result = (m_alu.*ops[y])(a, v);
		if (y != 7) a = result; // CP dont keep the result and only update flags
		return true;
	}

	// C7 CF D7 DF E7 EF F7 FF. RST instructions.
	if (x == 3 && z == 7) {
		switch (cycle) {
		case 0: // Decrement SP.
			m_registers.SP = m_idu.dec(m_registers.SP); 
			return false;
		case 1: // Push the high part of PC and decrement SP.
			m_bus.write(m_registers.SP, m_registers.PC >> 8);
			m_registers.SP = m_idu.dec(m_registers.SP); 
			return false;
		case 2: // Push the low part of PC and set the new PC.
			m_bus.write(m_registers.SP, m_registers.PC & 0xFF);
			m_registers.PC = y * 8;
			return false;
		default:
			return true;
		}
	}

	// 00 to 3F instructions. Its diverse so there is no especially good way to group it. 
	if (x == 0) {
		switch (z) {
		case 1:
			// ADD HL, rr
			if (op & 0x08) {

				// Add the low bits.
				const bool zf = m_registers.z(); // Keep a copy of z.
				if (cycle == 0) {
					m_registers.L = m_alu.add(m_registers.L, m_registers.reg16(rr) & 0xFF);
					m_registers.z(zf); // Restaure z.
					return false;
				}

				// Add the high bits.
				m_registers.H = m_alu.adc(m_registers.H, m_registers.reg16(rr) >> 8);
				m_registers.z(zf); // Restaure z.
				return true;
			}

			// LD rr, nn
			switch (cycle) {                         
			case 0: // Fetch the low bits.
				addr = fetch_byte(); 
				return false;
			case 1: // Fetch the high bits.
				addr |= fetch_byte() << 8;
				return false;
			default: // Store the retrived value.
				m_registers.reg16(rr) = addr;
				return true;
			}

		// LD (rr), A et LD A, (rr)
		case 2: { 
			const bool load = op & 0x08; // Detect if we are writing or reading the memory.
			if (cycle == 0) {
				const uint16_t p = rr < 2 ? m_registers.reg16(rr) : m_registers.HL; // Get the target address.
				if (load) data = m_bus.read(p);
				else m_bus.write(p, a);
				if (rr == 2) m_registers.HL = m_idu.inc(p); // HL+
				if (rr == 3) m_registers.HL = m_idu.dec(p); // HL-
				return false;
			}
			if (load) a = data;
			return true;
		}

		// INC rr, DEC rr
		case 3:                                     
			if (cycle == 0) {
				uint16_t &r = m_registers.reg16(rr);
				r = (op & 0x08) ? m_idu.dec(r) : m_idu.inc(r);
				return false;
			}
			return true;

		case 4: // INC r, INC (HL)
		case 5: // DEC r, DEC (HL)
			// For registers there is no memory access. 
			if (y != 6) {
				m_registers.reg(y) = z == 4 ? m_alu.inc(m_registers.reg(y)) : m_alu.dec(m_registers.reg(y));
				return true;
			}
			switch (cycle) {
			case 0: // Read the value at the address.
				data = m_bus.read(m_registers.HL);
				return false;
			case 1: // Write the computed result at the address. 
				m_bus.write(m_registers.HL, z == 4 ? m_alu.inc(data) : m_alu.dec(data));
				return false;
			default:
				return true;
			}

		// LD r, n et LD (HL), n
		case 6:
			if (cycle == 0) { // Fetch the parameter.
				data = fetch_byte();
				return false;
			}
			if (y != 6) { // For registers, just store the value in. 
				m_registers.reg(y) = data;
				return true;
			}
			if (cycle == 1) { // Else store the value at the address in HL.
				m_bus.write(m_registers.HL, data);
				return false;
			}
			return true;

		// Rotations and last ALU operations.
		case 7:
			switch (y) {
			case 0: // RLCA
				a = m_alu.rotate_left_circular(a);
				m_registers.z(false);
				break;
			case 1: // RRCA
				a = m_alu.rotate_right_circular(a);
				m_registers.z(false);
				break;
			case 2: // RLA
				a = m_alu.rotate_left_through_carry(a);
				m_registers.z(false);
				break;
			case 3: // RRA
				a = m_alu.rotate_right_through_carry(a);
				m_registers.z(false);
				break;
			case 4: // DAA
				a = m_alu.decimal_adjust(a);
				break;
			case 5: // CPL
				a = m_alu.complement(a);
				break;
			case 6: // SCF
				m_alu.set_carry();
				break;
			default: // CCF
				m_alu.complement_carry();  
				break;
			}
			return true;
		}
	}

	// Remaining opcodes. 
	// 00 08 18 20 28 30 38 C0–C5 C8–CA CC–CD D0–D2 D4–D5 D8–DA DC E0–E2 E5 E8–EA F0–F3 F5 F8–FB
	switch (m_current.opcode) {
	// No operation.
	case Opcode::NOP:
		return true;

	// LD nn, SP
	case Opcode::LD_MEM_A16_SP:
		switch (cycle) {
		case 0: // Fetch address low bits.
			addr = fetch_byte(); 
			return false;
		case 1: // Fetch address high bits.
			addr |= fetch_byte() << 8; 
			return false;
		case 2: // Write SP low bits.
			m_bus.write(addr, m_registers.SP & 0xFF);
			addr = m_idu.inc(addr);
			return false;
		case 3: // Write SP high bits.
			m_bus.write(addr, m_registers.SP >> 8);
			return false;
		default:
			return true;
		}

	// Relative jump instructions.
	case Opcode::JR_R8:
	case Opcode::JR_NZ_R8:
	case Opcode::JR_Z_R8:
	case Opcode::JR_NC_R8:
	case Opcode::JR_C_R8:
		// Fetch the relative offset.
		if (cycle == 0) {
			data = fetch_byte();
			return false;
		}
		// If condition is met, add the offset to PC.
		if (cycle == 1 && (op == 0x18 || CONDITION(y & 3))) {
			m_registers.PC += static_cast<int8_t>(data);
			return false;
		}
		return true;

	// Jump instructions.
	case Opcode::JP_A16:
	case Opcode::JP_NZ_A16:
	case Opcode::JP_Z_A16:
	case Opcode::JP_NC_A16:
	case Opcode::JP_C_A16:
		// Fetch the low bits of the destination address.
		if (cycle == 0) {
			addr = fetch_byte();
			return false;
		}
		// Fetch the high bits of the destination address.
		if (cycle == 1) {
			addr |= fetch_byte() << 8;
			return false;
		}
		// If condition is met, jump to the destination offset.
		if (cycle == 2 && (op == 0xC3 || CONDITION(y & 3))) {
			m_registers.PC = addr;
			return false;
		}
		return true;

	// JP HL
	case Opcode::JP_HL:
		m_registers.PC = m_registers.HL;
		return true;

	// Call instructions.
	case Opcode::CALL_A16:
	case Opcode::CALL_NZ_A16:
	case Opcode::CALL_Z_A16:
	case Opcode::CALL_NC_A16:
	case Opcode::CALL_C_A16:
		switch (cycle) {
		case 0: // Fetch low bits of the jump address.
			addr = fetch_byte();
			return false;
		case 1: // Fetch high bits of the jump address.
			addr |= fetch_byte() << 8;
			return false;
		case 2: // If condition is not met stop here. Else decrement SP. 
			if (op != 0xCD && !CONDITION(y & 3)) return true;
			m_registers.SP = m_idu.dec(m_registers.SP); 
			return false;
		case 3: // Push the high bits of the return address and decrement SP.
			m_bus.write(m_registers.SP, m_registers.PC >> 8);
			m_registers.SP = m_idu.dec(m_registers.SP);
			return false;
		case 4: // Push the low bits of the return address and update PC.
			m_bus.write(m_registers.SP, m_registers.PC & 0xFF);
			m_registers.PC = addr;
			return false;
		default:
			return true;
		}

	// Return instructions.
	case Opcode::RET_NZ:
	case Opcode::RET_Z:
	case Opcode::RET_NC:
	case Opcode::RET_C:
	case Opcode::RET:
	case Opcode::RETI: {
		const bool cond = op != 0xC9 && op != 0xD9;
		if (cond && cycle == 0) return false;        // test de la condition
		if (cond && cycle == 1 && !CONDITION(y & 3)) return true;
		switch (cond ? cycle - 1 : cycle) {
		case 0: // Read low bits of the return address from the stack.
			addr = m_bus.read(m_registers.SP);
			m_registers.SP = m_idu.inc(m_registers.SP);
			return false;
		case 1: // Read high bits of the return address from the stack.
			addr |= m_bus.read(m_registers.SP) << 8;
			++m_registers.SP;
			return false;
		case 2: // Restaure PC.
			m_registers.PC = addr;
			if (op == 0xD9) m_ime = true; // RETI also restet IME flag.
			return false;
		default: return true;
		}
	}

	// Push instructions.
	case Opcode::PUSH_BC:
	case Opcode::PUSH_DE:
	case Opcode::PUSH_HL:
	case Opcode::PUSH_AF:
		switch (cycle) {
		case 0: // Decrement SP.
			m_registers.SP = m_idu.dec(m_registers.SP);
			return false;
		case 1: // Push the high bits on the stack and decrement SP.
			m_bus.write(m_registers.SP, rr == 3 ? a : m_registers.reg(rr * 2));
			m_registers.SP = m_idu.dec(m_registers.SP); 
			return false;
		case 2: // Push the low bits on the stack.
			m_bus.write(m_registers.SP, rr == 3 ? m_registers.F : m_registers.reg(rr * 2 + 1));
			return false;
		default: return true;
		}

	// Pop instructions.
	case Opcode::POP_BC:
	case Opcode::POP_DE:
	case Opcode::POP_HL:
	case Opcode::POP_AF:
		switch (cycle) {
		case 0: // Pop the low bits from the stack and increment SP.
			addr = m_bus.read(m_registers.SP);
			m_registers.SP = m_idu.inc(m_registers.SP);
			return false;
		case 1: // Pop the high bits from the stack and increment SP.
			addr |= m_bus.read(m_registers.SP) << 8;
			++m_registers.SP;
			return false;
		default: // Store back the retrived value.
			if (rr == 3) {
				a = addr >> 8; 
				m_registers.F = addr & 0xF0; 
			}
			else m_registers.reg16(rr) = addr;
			return true;
		}

	// Load high. Used to quickly access to high memory (FF00-FFFF). 
	case Opcode::LDH_MEM_A8_A:
	case Opcode::LDH_A_MEM_A8:
	case Opcode::LDH_MEM_C_A:
	case Opcode::LDH_A_MEM_C: {
		const bool load = op & 0x10; // Check for read or write operations.
		const bool imm = !(op & 0x02); // Check for immediate value. Else C is used.
		
		// Fetch the immediate value if there is one.
		if (imm && cycle == 0) { 
			data = fetch_byte(); 
			return false; 
		}

		// Read or write to the right offset.
		if (cycle == (imm ? 1 : 0)) {
			const uint16_t p = 0xFF00 | (imm ? data : m_registers.C);
			if (load) data = m_bus.read(p);
			else m_bus.write(p, a);
			return false;
		}
		if (load) a = data;
		return true;
	}

	// Load between A and a 16bit address.
	case Opcode::LD_MEM_A16_A: 
	case Opcode::LD_A_MEM_A16: {
		const bool load = op & 0x10;
		switch (cycle) {
		case 0:  // Fetch the address low bits.
			addr = fetch_byte(); 
			return false;
		case 1: // Fetch the address high bits.
			addr |= fetch_byte() << 8;
			return false;
		case 2: // Transfer the data.
			if (load) data = m_bus.read(addr);
			else m_bus.write(addr, a);
			return false;
		default: // Store the retrived value in A if there is one.
			if (load) a = data;
			return true;
		}
	}

	// Add 8bits value to SP. ADD store the result in SP, LD in HL.
	case Opcode::ADD_SP_R8:
	case Opcode::LD_HL_SP_R8: {
		const bool to_sp = m_current.opcode == Opcode::ADD_SP_R8;
		if (cycle == 0) { // Fetch the value to add.
			data = fetch_byte();
			return false;
		}
		if (cycle == 1) { // Add the low bits.
			addr = m_alu.add(m_registers.SP & 0xFF, data);
			m_registers.z(false);
			return false;
		}
		if (cycle == 2) { // Add the high bits.
			const uint8_t adj = (data & 0x80) ? 0xFF : 0x00;
			const uint8_t high = (m_registers.SP >> 8) + adj + (m_registers.c() ? 1 : 0);
			addr |= high << 8;
			if (to_sp) return false;
			m_registers.HL = addr;
			return true;
		}
		m_registers.SP = addr;
		return true;
	}

	// Copy HL in SP.
	case Opcode::LD_SP_HL:
		if (cycle == 0) {
			m_registers.SP = m_registers.HL;
			return false;
		}
		return true;

	// Deactivate interrupts and cancel EI if it has just been executed.
	case Opcode::DI:
		m_ime = false;
		m_ei_pending = false;
		return true;

	// Activate interrupts
	case Opcode::EI:
		m_ei_pending = true;
		return true;

	// Catch non existing instructions. This block the CPU.
	default:
		return false;
	}

}



void ControlUnit::fetch_instruction()
{
	// CB second byte.
	if (m_next.state == FETCHING) {
		m_next.cb_opcode = (OpcodeCB)fetch_byte();
		m_next.state = FETCHED;
		return;
	}

	// Refuses to continue while there is one interrupt pending.
	if (m_halted) {
		if (!m_bus.pending_interrupts()) return;
		m_halted = false;
	}

	// Decides wether to fetch or take an interrupt
	const bool take_irq = m_ime && m_bus.pending_interrupts();
	if (m_ei_pending) { // IF EI has just been called, fetch one instruction before taking the interrupt.
		m_ime = true;
		m_ei_pending = false;
	}
	if (take_irq) { // Take the interruption by creating a fake instruction with the irq flag.
		m_next.irq = true;
		m_next.state = FETCHED;
		return;
	}

	// Read the next opcode. m_halt_bug prevents PC to be incremented.
	// This is a material bug that occurs on HALT when IME == 0 and an interrupt is pending.
	m_next.opcode = (Opcode)m_bus.read(m_registers.PC);
	if (m_halt_bug) m_halt_bug = false;
	else m_registers.PC = m_idu.inc(m_registers.PC);
	m_next.state = m_next.opcode == Opcode::PREFIX_CB ? FETCHING : FETCHED;

}

uint8_t ControlUnit::fetch_byte()
{
	const uint8_t byte = m_bus.read(m_registers.PC);
	m_registers.PC = m_idu.inc(m_registers.PC);
	return byte;
}
