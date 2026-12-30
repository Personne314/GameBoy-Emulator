#pragma once

#include <atomic>
#include <cstdint>



class Joypad
{
public:

	void reset()
	{
		m_select = 0;
		m_previous = 0x0F;
	}

	void right(bool p)
	{
		set(0, p);
	}

	void left(bool p)
	{
		set(1, p);
	}
	
	void up(bool p)
	{
		set(2, p);
	}
	
	void down(bool p)
	{
		set(3, p);
	}
	
	void a(bool p)
	{
		set(4, p);
	}
	
	void b(bool p)
	{
		set(5, p);
	}
	
	void select(bool p)
	{
		set(6, p);
	}
	
	void start(bool p)
	{
		set(7, p);
	}

	bool button_down() const
	{
		return lines() != 0x0F;
	}

	friend class GameBoy;
	friend class Bus;

protected:

	uint8_t read() const
	{
		return 0xC0 | m_select | lines();
	}

	void write(uint8_t value)
	{
		m_select = value & 0x30;
	}

	bool tick_mcycle()
	{
		const uint8_t current = lines();
		const bool pressed = (m_previous & ~current) != 0;
		m_previous = current;
		return pressed; // Return true in case of interrupt.
	}

private:

	void set(int bit, bool pressed)
	{
		if (pressed) m_pressed.fetch_or(1 << bit);
		else m_pressed.fetch_and(~(1 << bit));
	}

	uint8_t lines() const
	{
		const uint8_t pressed = m_pressed.load();
		uint8_t result = 0x0F;
		if (!(m_select & 0x10)) result &= ~(pressed & 0x0F); // Directions.
		if (!(m_select & 0x20)) result &= ~(pressed >> 4);   // Actions.
		return result & 0x0F;
	}

	std::atomic<uint8_t> m_pressed{0};
	uint8_t m_select{0};
	uint8_t m_previous{0x0F};

};
