#include "gameboy.h"
#include <memory>



std::unique_ptr<GameBoy> GameBoy::make()
{
	return std::unique_ptr<GameBoy>(new GameBoy());
}



GameBoy::GameBoy() :
	m_clock(this),
	m_memory(),
	m_cartridge(),
	m_timer(),
	m_joypad(),
	m_ppu(m_memory),
	m_apu(),
	m_bus(m_memory, m_cartridge, m_timer, m_dma, m_joypad, m_ppu, m_apu),
	m_dma(m_bus, m_memory),
	m_sm83(m_bus)
{}



bool GameBoy::clock_rising()
{
	const bool machine_rise = m_clock.cycle() % 4 == 0;
	const bool machine_fall = m_clock.cycle() % 4 == 2;
	if (machine_rise) { // M-Cycle.
		if (m_sm83.stopped()) {
			if (!m_joypad.button_down()) return false;
			m_sm83.wake();
		}
		if (m_joypad.tick_mcycle()) m_bus.request_interrupt(4);
		if (m_timer.tick_mcycle()) m_bus.request_interrupt(2);
		m_dma.tick_mcycle();
		const uint8_t irq = m_ppu.tick_mcycle();
        if (irq & 0x01) m_bus.request_interrupt(0);
        if (irq & 0x02) m_bus.request_interrupt(1);
		m_apu.tick_mcycle(m_timer.counter());
		m_sm83.tick_mcycle();
	}
	return false;
}

bool GameBoy::load(const std::filesystem::path &gb, std::filesystem::path sav)
{
	if (m_running.load()) return false;
    if (sav.empty()) {
        sav = gb;
        sav.replace_extension(".sav");
    }
    m_cartridge.save();
    m_cartridge = Cartridge::load(gb, sav);
	return true;
}
