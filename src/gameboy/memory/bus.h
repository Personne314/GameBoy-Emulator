#pragma once

#include <cstdint>

#include "boot.hpp"
#include "gameboy/audio/apu.h"
#include "gameboy/joypad.hpp"
#include "gameboy/memory/memory.h"
#include "gameboy/memory/cartridge.h"
#include "gameboy/timer.h"
#include "gameboy/video/ppu.h"



/*
Memory Map
0000–7FFF    Cartridge ROM
8000–9FFF    VRAM
A000–BFFF    Cartridge RAM
C000–DFFF    WRAM
E000–FDFF    Echo RAM
FE00–FE9F    OAM
FEA0–FEFF    Unusable
FF00–FF7F    IO Registers
FF80–FFFE    HRAM
FFFF         Interrupt Enable
*/



class DMA;
class Bus
{
public:

	Bus(
		Memory &memory,
		Cartridge &cartridge,
		Timer &timer,
		DMA &dma,
		Joypad &joypad,
		PPU &ppu,
		APU &apu
	) :
		m_memory(memory),
		m_cartridge(cartridge),
		m_timer(timer),
		m_dma(dma),
		m_joypad(joypad),
		m_ppu(ppu),
		m_apu(apu)
	{}

	void reset()
	{
		m_boot_rom_active = true;
	}

	uint8_t read(uint16_t address);
	void write(uint16_t address, uint8_t value);

	uint8_t pending_interrupts() const;
	void acknowledge_interrupt(uint8_t bit);
	void request_interrupt(uint8_t bit);

	bool button_down() const
	{
		return m_joypad.button_down();
	}

	void touch_oam(uint16_t address, bool write);

private:
	
	BootROM m_boot_rom{make_boot_rom()};
	bool m_boot_rom_active{true};

	Memory &m_memory;
	Cartridge &m_cartridge;
	Timer &m_timer;
	DMA &m_dma;
	Joypad &m_joypad;
	PPU &m_ppu;
	APU &m_apu;

};
