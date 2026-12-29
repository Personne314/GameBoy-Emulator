#include "gameboy/clock.h"

#include "gameboy/gameboy.h"

#include <thread>



void Clock::run()
{
	using clock = std::chrono::steady_clock;
	const auto interval = std::chrono::duration_cast<clock::duration>(
		std::chrono::duration<double>(static_cast<double>(STACK_SIZE) / static_cast<double>(MASTER_FREQ))
	);
	m_now = clock::now();

	// TODO : T-Cycle simulation might be useless. 

	while (true) {
		for (uint32_t i = 0; i < STACK_SIZE; ++i) {
			if (m_gameboy->clock_rising() || m_gameboy->clock_falling()) return;
			++m_cycle;
		}
		m_now += interval;
		const auto now = clock::now();
		if (m_now < now) m_now = now;
		else std::this_thread::sleep_until(m_now);
	}
}
