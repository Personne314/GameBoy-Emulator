#pragma once

#include <array>
#include <cstdint>

#include "gameboy/audio/audiobuffer.hpp"



class APU
{
public:

	APU();

	void reset()
	{
		m_regs.fill(0);
		m_wave.fill(0);
		m_channels = {};
		m_power = false;
		m_previous_b12 = false;
		m_wave_just_read = false;
		m_step = 0;
		m_sweep_shadow = m_sweep_timer = 0;
		m_sweep_enabled = m_sweep_negated = false;
		m_lfsr = 0x7FFF;
		m_wave_sample = 0;
		m_phase = m_count = 0;
		m_sum = {};
		m_capacitor = {};
	}

	void set_sample_rate(int32_t rate)
	{
		m_rate = rate;
	}

	AudioBuffer &output()
	{
		return m_output;
	}
	
	friend class Bus;
	friend class GameBoy;

protected:

	void tick_mcycle(uint16_t timer_counter);
	uint8_t read(uint16_t address) const;
	void write(uint16_t address, uint8_t value);

private:

	struct Channel
	{
		bool enabled{false};       // True if the channel is currently playing. 
		int32_t length{0};         // Number of steps before automatic stop (256Hz).
		int32_t timer{0};          // Cycles before the next wave step.
		int32_t position{0};       // Position in the wave (0–7 for square, 0–31 for wave channel).
		int32_t volume{0};         // Volume of the channel (0-15).
		int32_t envelope_timer{0}; // Step before the next volume change.
	};

	uint8_t &reg(int32_t channel, int32_t index)
	{
		return m_regs[channel*5 + index];
	}

	uint8_t reg(int32_t channel, int32_t index) const
	{
		return m_regs[channel*5 + index];
	}

	int32_t frequency(int32_t channel) const;
	int32_t period(int32_t channel) const;
	bool dac_enabled(int32_t channel) const;
	int32_t digital(int32_t channel) const;
	void tick_channel(int32_t channel);
	void clock_sequencer();
	void clock_length(int32_t channel);
	void clock_envelope(int32_t channel);
	void clock_sweep();
	int32_t sweep_target();
	void trigger(int32_t channel);
	void write_control(int32_t channel, uint8_t value);
	void sample();

	static int32_t max_length(int32_t channel)
	{
		return channel == 2 ? 256 : 64;
	}

	AudioBuffer m_output{};
	std::array<uint8_t, 23> m_regs{};    // FF10-FF26 ; List of the APU registers.
	std::array<uint8_t, 16> m_wave{};    // FF30-FF3F ; Wave shape for the wave channel (32*4bits samples).
	std::array<Channel, 4> m_channels{}; // APU channels. 0,1:square, 2:wave, 3:noise.

	bool m_power{true};         // True if the APU is on (NR52 bit 7).
	bool m_previous_b12{false}; // Last value of timer bit 12 to detect descending front.
	int32_t m_step{0};          // Next step (0-7).

	// The sweep is used to change the height of a note (channel id 0) during playing.
	int32_t m_sweep_shadow{0};   // Work copy of the sweep frequency.
	int32_t m_sweep_timer{0};    // Steps before the next sweep,
	bool m_sweep_enabled{false}; // True if the note has a sweep.
	bool m_sweep_negated{false}; // True if sweep has been computed in descent since the start of the note. 

	uint16_t m_lfsr{0x7FFF};      // Noise generator.
	uint8_t m_wave_sample{0};     // Current wave channel output value.
	bool m_wave_just_read{false}; // True if wave channel just read one byte.

	int32_t m_rate{48000}; // Targeted sample per seconds. 
	int32_t m_phase{0};    // Detect when we have to produce a sample.
	int32_t m_count{0};    // Numper of added values.
	Sample m_sum{};        // Total sum of values since last sample.
	Sample m_capacitor{};  // Filter to center the sound on 0.

};
