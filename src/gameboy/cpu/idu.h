#pragma once

#include <cstdint>



class IDU
{
public:

	IDU() = default;

	uint16_t inc(uint16_t value);
	uint16_t dec(uint16_t value);

};
