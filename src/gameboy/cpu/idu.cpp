#include "gameboy/cpu/idu.h"



uint16_t IDU::inc(uint16_t value)
{
	return value + 1;
}

uint16_t IDU::dec(uint16_t value)
{
	return value - 1;
}
