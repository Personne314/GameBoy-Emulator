#include "gameboy/cpu/alu.h"
#include <cstdint>



uint8_t ALU::add(const uint8_t lhs, const uint8_t rhs)
{
	const uint16_t result = (uint16_t)lhs + (uint16_t)rhs;
	const uint8_t value = (uint8_t)result;
	m_registers.z(value == 0);
	m_registers.n(false);
	m_registers.h((lhs&0x0F) + (rhs&0x0F) > 0x0F);
	m_registers.c(result > 0xFF);
	return (uint8_t)value;
}

uint8_t ALU::adc(const uint8_t lhs, const uint8_t rhs)
{
	const uint8_t carry = m_registers.c() ? 1 : 0;
	const uint16_t result = (uint16_t)lhs + (uint16_t)rhs + carry;
	const uint8_t value = (uint8_t)result;
	m_registers.z(value == 0);
	m_registers.n(false);
	m_registers.h(((lhs&0x0F) + (rhs&0x0F) + carry) > 0x0F);
	m_registers.c(result > 0xFF);
	return (uint8_t)value;
}

uint8_t ALU::sub(const uint8_t lhs, const uint8_t rhs)
{
	uint8_t result = (uint16_t)lhs - (uint16_t)rhs;
	m_registers.z(result == 0);
	m_registers.n(true);
	m_registers.h((lhs & 0x0F) < (rhs & 0x0F));
	m_registers.c(lhs < rhs);
	return result;
}

uint8_t ALU::sbc(const uint8_t lhs, const uint8_t rhs)
{
	const uint8_t carry = m_registers.c() ? 1 : 0;
	const uint16_t result = (uint16_t)rhs + carry;
	const uint8_t value = (uint8_t)(lhs - rhs - carry);
	m_registers.z(value == 0);
	m_registers.n(true);
	m_registers.h((lhs&0x0F) < (rhs&0x0F) + carry);
    m_registers.c((uint16_t)lhs < result);
	return (uint8_t)value;
}



uint8_t ALU::inc(const uint8_t reg)
{
	const uint16_t result = reg + 1;
	const uint8_t value = (uint8_t)result;
	m_registers.z(value == 0);
	m_registers.n(false);
	m_registers.h((reg&0x0F) == 0x0F);
	return value;
}

uint8_t ALU::dec(const uint8_t reg)
{
	const uint16_t result = reg - 1;
	const uint8_t value = (uint8_t)result;
	m_registers.z(value == 0);
	m_registers.n(true);
	m_registers.h((reg&0x0F) == 0);
	return value;
}



uint8_t ALU::and_(const uint8_t lhs, const uint8_t rhs)
{
	const uint8_t result = lhs & rhs;
	m_registers.z(result == 0);
	m_registers.n(false);
	m_registers.h(true);
	m_registers.c(false);
	return result;
}

uint8_t ALU::or_(const uint8_t lhs, const uint8_t rhs)
{
	const uint8_t result = lhs | rhs;
	m_registers.z(result == 0);
	m_registers.n(false);
	m_registers.h(false);
	m_registers.c(false);
	return result;
}

uint8_t ALU::xor_(const uint8_t lhs, const uint8_t rhs)
{
	const uint8_t result = lhs ^ rhs;
	m_registers.z(result == 0);
	m_registers.n(false);
	m_registers.h(false);
	m_registers.c(false);
	return result;
}

uint8_t ALU::complement(const uint8_t reg)
{
	const uint8_t result = ~reg;
	m_registers.n(true);
	m_registers.h(true);
	return result;
}



uint8_t ALU::rotate_left_circular(const uint8_t reg)
{
	const uint8_t carry = (reg>>7)&0x01;
	const uint8_t result = (reg<<1)&0xFF | carry;
	m_registers.z(result == 0);
	m_registers.n(false);
	m_registers.h(false);
	m_registers.c(carry);
	return result;
}

uint8_t ALU::rotate_right_circular(const uint8_t reg)
{
	const uint8_t carry = reg&0x01;
	const uint8_t result = (reg>>1) | (carry<<7);
	m_registers.z(result == 0);
	m_registers.n(false);
	m_registers.h(false);
	m_registers.c(carry);
	return result;
}

uint8_t ALU::rotate_left_through_carry(const uint8_t reg)
{
	const uint8_t old_carry = m_registers.c();
	const uint8_t carry = (reg>>7)&0x01;
	const uint8_t result = (reg<<1)&0xFF | old_carry;
	m_registers.z(result == 0);
	m_registers.n(false);
	m_registers.h(false);
	m_registers.c(carry);
	return result;
}

uint8_t ALU::rotate_right_through_carry(const uint8_t reg)
{
	const uint8_t old_carry = m_registers.c();
	const uint8_t carry = reg&0x01;
	const uint8_t result = (reg>>1) | (old_carry<<7);
	m_registers.z(result == 0);
	m_registers.n(false);
	m_registers.h(false);
	m_registers.c(carry);
	return result;
}



uint8_t ALU::shift_left_arithmetic(const uint8_t reg)
{
	const uint8_t result = (reg<<1)&0xFF;
	m_registers.z(result == 0);
	m_registers.n(false);
	m_registers.h(false);
	m_registers.c((reg>>7)&0x01);
	return result;
}

uint8_t ALU::shift_right_arithmetic(const uint8_t reg)
{
	const uint8_t result = (reg>>1)|(reg&0x80);
	m_registers.z(result == 0);
	m_registers.n(false);
	m_registers.h(false);
	m_registers.c(reg&0x01);
	return result;
}

uint8_t ALU::shift_right_logical(const uint8_t reg)
{
	const uint8_t result = reg>>1;
	m_registers.z(result == 0);
	m_registers.n(false);
	m_registers.h(false);
	m_registers.c(reg&1);
	return result;
}



void ALU::test_bit(const uint8_t reg, const uint8_t bit)
{
	const uint8_t value = reg & (1<<bit);
	m_registers.z(value == 0);
	m_registers.n(false);
	m_registers.h(true);
}

uint8_t ALU::set_bit(const uint8_t reg, const uint8_t bit)
{
	return reg | (1<<bit);
}

uint8_t ALU::reset_bit(const uint8_t reg, const uint8_t bit)
{
	return reg & ~(1<<bit);
}

uint8_t ALU::swap_nibbles(const uint8_t reg)
{
	const uint8_t l = (reg >> 4) & 0x0F;
	const uint8_t h = (reg << 4) & 0xF0;
	const uint8_t result = l | h;
	m_registers.z(result == 0);
	m_registers.n(false);
	m_registers.h(false);
	m_registers.c(false);
	return result;
}



void ALU::set_carry()
{
	m_registers.n(false);
	m_registers.h(false);
	m_registers.c(true);

}

void ALU::complement_carry()
{
	m_registers.n(false);
	m_registers.h(false);
	m_registers.c(!m_registers.c());
}



uint8_t ALU::decimal_adjust(const uint8_t value)
{
	const bool subtract = m_registers.n();
	const bool half_carry = m_registers.h();
	const bool carry = m_registers.c();

	uint8_t correction = 0;
	const bool adjust_high = carry || (!subtract && value > 0x99);
	const bool adjust_low = half_carry || (!subtract && (value & 0x0F) > 0x09);
	if (adjust_high) correction |= 0x60;
	if (adjust_low) correction |= 0x06;

	const uint8_t result = subtract ? (uint8_t)(value - correction) : (uint8_t)(value + correction);
	m_registers.z(result == 0);
	m_registers.h(false);
	m_registers.c(adjust_high);
	return result;
}
