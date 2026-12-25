#include "gameboy/timer.h"



bool Timer::tick_mcycle()
{
	bool interrupt = false;
	if (m_state == State::RELOADING) {
		m_state = State::RUNNING;
	} else if (m_state == State::OVERFLOW) {
		m_tima = m_tma;
		m_state = State::RELOADING;
		interrupt = true;
	}
	m_counter += 4;
	update_edge();
	return interrupt;
}



uint8_t Timer::read(uint16_t address) const
{
	switch (address) {
	case 0xFF04: return m_counter >> 8; // DIV
	case 0xFF05: return m_tima;         // TIMA
	case 0xFF06: return m_tma;          // TMA
	case 0xFF07: return m_tac | 0xF8;   // TAC
	default: return 0xFF;
	}
}

void Timer::write(uint16_t address, uint8_t value)
{
	switch (address) {
	case 0xFF04: // DIV : Ignore the value and reset the counter. 
		m_counter = 0;
		update_edge();
		break;
	case 0xFF05: // TIMA : RELOADING ignore the value, else if OVERFLOW the cancel reloading and the interrupt. 
		if (m_state == State::RELOADING) break;
		m_tima = value;
		m_state = State::RUNNING;
		break;
	case 0xFF06: // TMA : In RELOADING, also store the value in TIMA.
		m_tma = value;
		if (m_state == State::RELOADING) m_tima = value;
		break;
	case 0xFF07: // Only keep the 3 low bits that are useful.
		m_tac = value & 0x07;
		update_edge();
		break;
	}
}



bool Timer::signal() const
{
	static constexpr uint8_t bits[4] = {
		9, // 512 M-Cycle.
		3, // 4 M-Cycle.
		5, // 16 M-Cycle.
		7  // 64 M-Cycle.
	};

	// Bit 2 enables the timer. 0-1 select the frequency.
	return (m_tac & 0x04) && (m_counter & (1 << bits[m_tac & 0x03]));
}

void Timer::update_edge()
{
	const bool current = signal();
	if (m_previous && !current) { // Detect descending front of the signal to increment the counter.
		if (++m_tima == 0) m_state = State::OVERFLOW;
	}
	m_previous = current;
}
