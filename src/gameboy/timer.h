#pragma once

#include <cstdint>



class Timer
{
public:

    Timer() = default;

	void reset()
	{
		m_counter = 0;
		m_tima = 0;
		m_tma = 0;
		m_tac = 0;
		m_previous = false;
		m_state = State::RUNNING;
	}

    bool tick_mcycle();

    uint8_t read(uint16_t address) const; // FF04-FF07
    void write(uint16_t address, uint8_t value);

	uint16_t counter() const
	{
		return m_counter;
	}

private:

    enum class State : uint8_t
    {
        RUNNING,
        OVERFLOW, // TIMA == 00, reloading on the next M-cycle.
        RELOADING // TMA has just been copied.
    };

    bool signal() const;
    void update_edge();

    uint16_t m_counter{0xABCC};
    uint8_t m_tima{0};
    uint8_t m_tma{0};
    uint8_t m_tac{0};
    bool m_previous{false};
    State m_state{State::RUNNING};

};
