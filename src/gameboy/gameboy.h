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
#include <atomic>
#include <memory>



template <class T, class ...Args>
static void rebuild(T &object, Args &&...args)
{
    std::destroy_at(&object);
    std::construct_at(&object, std::forward<Args>(args)...);
}



class GameBoy
{
public:

	GameBoy(const GameBoy&) = delete;
	GameBoy &operator=(const GameBoy&) = delete;
	GameBoy(GameBoy&&) = delete;
	GameBoy &operator=(GameBoy&&) = delete;

	static std::unique_ptr<GameBoy> make();

	bool run()
	{
		if (!m_cartridge.is_loaded()) return false;
		m_running.store(true);
		m_memory.reset();
		m_cartridge.reset();
		m_timer.reset();
		m_joypad.reset();
		m_dma.reset();
		m_ppu.reset();
		m_apu.reset();
		m_bus.reset();
		m_sm83.reset();
		m_clock.run();
		m_running.store(false);
		return true;
	}

	void stop()
	{
		m_clock.stop();
	}

	void set_sample_rate(int32_t rate)
	{
		m_apu.set_sample_rate(rate);
	}

	bool load(const std::filesystem::path &gb, std::filesystem::path sav = "");

	Joypad &joypad()
	{
		return m_joypad;
	}

	const Frame &frame() const
	{
		return m_ppu.frame();
	}

	AudioBuffer &audio()
	{
		return m_apu.output();
	}

	friend class Clock;

private:

	GameBoy();

	bool clock_rising();

	std::atomic<bool> m_running{false};

	Clock m_clock;
	Memory m_memory;
	Cartridge m_cartridge;
	Timer m_timer;
	Joypad m_joypad;
	PPU m_ppu;
	APU m_apu;
	Bus m_bus;
	DMA m_dma;
	SharpSM83 m_sm83;

};
