#pragma once

#include <cstdint>



struct Registers
{

	union
	{
		uint16_t AF{0};
		struct
		{
			uint8_t F;
			uint8_t A;
		};
	};

	union
	{
		uint16_t BC{0};
		struct
		{
			uint8_t C;
			uint8_t B;
		};
	};

	union
	{
		uint16_t DE{0};
		struct
		{
			uint8_t E;
			uint8_t D;
		};
	};
	
	union
	{
		uint16_t HL{0};
		struct
		{
			uint8_t L;
			uint8_t H;
		};
	};

	uint16_t PC{0};
	uint16_t SP{0};

	Registers() = default;

	bool z() const 
	{
		return F & 0b1000'0000;
	}

	bool n() const 
	{
		return F & 0b0100'0000;
	}

	bool h() const 
	{
		return F & 0b0010'0000;
	}

	bool c() const 
	{
		return F & 0b0001'0000;
	}

	void z(bool val)
	{
		if (val) F |= 0b1000'0000;
		else F &= 0b0111'1111;
	}

	void n(bool val) 
	{
		if (val) F |= 0b0100'0000;
		else F &= 0b1011'1111;
	}

	void h(bool val) 
	{
		if (val) F |= 0b0010'0000;
		else F &= 0b1101'1111;
	}

	void c(bool val) 
	{
		if (val) F |= 0b0001'0000;
		else F &= 0b1110'1111;
	}

	uint8_t &reg(uint8_t id)
	{
		switch (id) {
		case 0:  return B;
		case 1:  return C;
		case 2:  return D;
		case 3:  return E;
		case 4:  return H;
		case 5:  return L;
		default: return A; // 7
		}
	}

	uint16_t &reg16(uint8_t id)
	{
		switch (id) {
		case 0:  return BC;
		case 1:  return DE;
		case 2:  return HL;
		default: return SP; // 3
		}
	}

};
