#pragma once

#include <atomic>
#include <cstdint>
#include <chrono>

#define MASTER_FREQ 4194304           // Hz (2^22) ; T-cycle
#define MACHINE_FREQ (MASTER_FREQ>>2) // Hz (2^20) ; M-cycle
#define STACK_SIZE 17556*4            // T-Cycle per image.



class GameBoy;
class Clock
{
public:

	Clock() = default;
	Clock(GameBoy *gameboy) : 
		m_gameboy(gameboy)
	{}

	void run();
	void stop()
	{
		m_stop.store(true);
	}

	uint64_t cycle() const noexcept
	{
		return m_cycle;
	}

private:

	GameBoy *m_gameboy{nullptr};
	std::atomic<bool> m_stop{false};

	std::chrono::time_point<std::chrono::steady_clock> m_now{std::chrono::steady_clock::now()};
	uint64_t m_cycle{0};

};
