#pragma once

#include "audio/apu.h"
#include "clock.h"
#include "cpu/sm83.hpp"
#include "gameboy/joypad.hpp"
#include "gameboy/memory/bus.h"
#include "gameboy/memory/dma.hpp"
#include "gameboy/memory/memory.h"
#include "gameboy/timer.h"
#include "gameboy/video/framebuffer.hpp"
#include "gameboy/video/ppu.h"
#include "memory/cartridge.h"
#include <memory>



class GameBoy
{
public:

	GameBoy(const GameBoy&) = delete;
	GameBoy &operator=(const GameBoy&) = delete;
	GameBoy(GameBoy&&) = delete;
	GameBoy &operator=(GameBoy&&) = delete;

	static std::unique_ptr<GameBoy> make();

	Joypad &joypad()
	{
		return m_joypad;
	}

	const Frame &frame() const
	{
		return m_ppu.frame();
	}

	friend class Clock;

private:

	GameBoy();

	bool clock_rising();
	bool clock_falling();

	Clock m_clock;
	Memory m_memory;
	Cartridge m_cartridge;
	Timer m_timer;
	Joypad m_joypad;
	Bus m_bus;
	DMA m_dma;
	SharpSM83 m_sm83;
	PPU m_ppu;
	APU m_apu;

};
