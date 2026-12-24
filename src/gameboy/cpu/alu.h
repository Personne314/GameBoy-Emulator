#pragma once

#include "gameboy/cpu/registers.hpp"
#include <cstdint>



class ALU
{
public:
	
	ALU(Registers &registers) : m_registers(registers) {}
	
	uint8_t add(const uint8_t lhs, const uint8_t rhs);
	uint8_t adc(const uint8_t lhs, const uint8_t rhs);
	uint8_t sub(const uint8_t lhs, const uint8_t rhs);
	uint8_t sbc(const uint8_t lhs, const uint8_t rhs);
	uint8_t inc(const uint8_t reg);
	uint8_t dec(const uint8_t reg);

	uint8_t and_(const uint8_t lhs, const uint8_t rhs);
	uint8_t or_(const uint8_t lhs, const uint8_t rhs);
	uint8_t xor_(const uint8_t lhs, const uint8_t rhs);
	uint8_t complement(const uint8_t reg);

	uint8_t rotate_left_circular(const uint8_t reg);
	uint8_t rotate_right_circular(const uint8_t reg);
	uint8_t rotate_left_through_carry(const uint8_t reg);
	uint8_t rotate_right_through_carry(const uint8_t reg);

	uint8_t shift_left_arithmetic(const uint8_t reg);
	uint8_t shift_right_arithmetic(const uint8_t reg);
	uint8_t shift_right_logical(const uint8_t reg);

	void test_bit(const uint8_t reg, const uint8_t bit);
	uint8_t set_bit(const uint8_t reg, const uint8_t bit);
	uint8_t reset_bit(const uint8_t reg, const uint8_t bit);
	uint8_t swap_nibbles(const uint8_t reg);

	void set_carry();
	void complement_carry();

	uint8_t decimal_adjust(uint8_t value);

private:

	Registers &m_registers;

};
