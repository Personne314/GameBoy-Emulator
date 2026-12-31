#include "gameboy/audio/apu.h"

#include "gameboy/clock.h"



constexpr int32_t NR50 = 0x14;
constexpr int32_t NR51 = 0x15;
constexpr int32_t NR52 = 0x16;

// Bitmask to force registers unused bits to 1.
constexpr uint8_t READ_MASK[0x17] = {
	0x80, 0x3F, 0x00, 0xFF, 0xBF,
	0xFF, 0x3F, 0x00, 0xFF, 0xBF,
	0x7F, 0xFF, 0x9F, 0xFF, 0xBF,
	0xFF, 0xFF, 0x00, 0x00, 0xBF,
	0x00, 0x00, 0x70
};

// Shape of the square wave.
constexpr uint8_t SQUARE_SHAPE[4] = {
	0b00000001,
	0b10000001,
	0b10000111,
	0b01111110
};



APU::APU()
{
	reg(0, 1) = 0x80;
	reg(0, 2) = 0xF3;
	m_regs[NR50] = 0x77;
	m_regs[NR51] = 0xF3;
}



void APU::tick_mcycle(uint16_t timer_counter)
{
	// The sequencer follow the timer 12th bit descending front (512Hz).
	const bool b12 = timer_counter & 0x1000;
	if (m_previous_b12 && !b12 && m_power) clock_sequencer();
	m_previous_b12 = b12;

	// Advance the channels waves, then sample the sound when needed.
	for (int32_t c = 0; c < 4; ++c) tick_channel(c);
	sample();
}

uint8_t APU::read(uint16_t address) const
{
	// Wave RAM and address filter for unused addresses.
	if (address >= 0xFF30 && address <= 0xFF3F) {
		if (!m_channels[2].enabled) return m_wave[address - 0xFF30];
		return m_wave_just_read ? m_wave[m_channels[2].position / 2] : 0xFF;
	}
	if (address < 0xFF10 || address > 0xFF26) return 0xFF;

	// Regular register reading using their masks.
	const int32_t i = address - 0xFF10;
	if (i != NR52) return m_regs[i] | READ_MASK[i];

	// Build the value of NR52.
	uint8_t status = 0x70 | (m_power ? 0x80 : 0);
	for (int32_t c = 0; c < 4; ++c) if (m_channels[c].enabled) status |= 1 << c;
	return status;
}

void APU::write(uint16_t address, uint8_t value)
{
	// Wave RAM and address filter for unused addresses.
	if (address >= 0xFF30 && address <= 0xFF3F) {
		if (!m_channels[2].enabled) m_wave[address - 0xFF30] = value;
		else if (m_wave_just_read) m_wave[m_channels[2].position / 2] = value;
		return;
	}
	if (address < 0xFF10 || address > 0xFF26) return;
	const int32_t i = address - 0xFF10;

	// NR52 bit 8 is used to activate/deactivate the APU. 
	if (i == NR52) {
		const bool power = value & 0x80;
		// Upon shutdown, clear register and deactivate the channels.
		if (m_power && !power) {
			for (int32_t r = 0; r < NR52; ++r) m_regs[r] = 0;
			for (Channel &ch : m_channels) ch.enabled = false;
		// Upon activation, reset the sequencer step.
		} else if (!m_power && power) {
			m_step = 0;
			m_wave_sample = 0;
		}
		m_power = power;
		return;
	}

	// Get channel and register.
	const int32_t c = i / 5;
	const int32_t index = i % 5;

	// When shut down everything is ignored except length (NRX1).
	if (!m_power) {
		if (i < NR50 && index == 1) {
			m_channels[c].length = max_length(c) - (c == 2 ? value : value & 0x3F);
		}
		return;
	}

	// Store general registers and NRX4 that can start a note.
	if (i >= NR50) { 
		m_regs[i] = value;
		return;
	}
	if (index == 4) {
		write_control(c, value);
		return;
	}

	// Get previous sweep direction and store register value.	
	const bool was_negate = reg(0,0) & 0x08;
	m_regs[i] = value;

	// Write a length.
	if (index == 1) m_channels[c].length = max_length(c) - (c == 2 ? value : value & 0x3F);

	// Shutdown the DAC and cut the channel. 
	if ((index == 2 || (c == 2 && index == 0)) && !dac_enabled(c)) m_channels[c].enabled = false;

	// Toggle the sweep direction.
	if (i == 0 && was_negate && !(value & 0x08) && m_sweep_negated) m_channels[0].enabled = false;

}



int32_t APU::frequency(int32_t c) const
{
	return reg(c, 3) | ((reg(c, 4) & 0x07) << 8);
}

int32_t APU::period(int32_t c) const
{
	if (c < 2) return (2048 - frequency(c)) * 4;
	if (c == 2) return (2048 - frequency(c)) * 2;
	const int32_t divisor = reg(3, 3) & 0x07;
	return (divisor ? divisor * 16 : 8) << (reg(3, 3) >> 4);
}

bool APU::dac_enabled(int32_t c) const
{
	return c == 2 ? (reg(2, 0) & 0x80) : (reg(c, 2) & 0xF8);
}

int32_t APU::digital(int32_t c) const
{
	const Channel &ch = m_channels[c];
	if (!ch.enabled) return 0; // No sound produced.

	// Get the sound value produced by the channel at the current time.
	if (c < 2) return ((SQUARE_SHAPE[reg(c, 1) >> 6] >> (7 - ch.position)) & 1) * ch.volume;
	if (c == 2) {
		const int32_t code = (reg(2, 2) >> 5) & 0x03;
		return code ? m_wave_sample >> (code - 1) : 0;
	}
	return (~m_lfsr & 1) * ch.volume;
}



void APU::tick_channel(int32_t c)
{
	if (c == 2) m_wave_just_read = false;
	Channel &ch = m_channels[c];
	if (!ch.enabled) return;
	if (c == 3 && (reg(3, 3) >> 4) >= 14) return; // This cut the clock from the generator.

	ch.timer -= 4; // Advance of 4 T-Cycle.
	while (ch.timer <= 0) {
		ch.timer += period(c); // Number of T-Cycle before next change.
		
		// Advance to the next position in the square channels.
		if (c < 2) ch.position = (ch.position + 1) & 7;
		
		// Advance to the next position in the wave channel.
		else if (c == 2) {
			ch.position = (ch.position + 1) & 31;
			const uint8_t byte = m_wave[ch.position / 2];
			m_wave_sample = (ch.position & 1) ? (byte & 0x0F) : (byte >> 4);
			m_wave_just_read = (ch.timer == period(c));
			
		// Advance to the next position in the noise channel.
		} else {
			const int32_t bit = (m_lfsr ^ (m_lfsr >> 1)) & 1;
			m_lfsr = (m_lfsr >> 1) | (bit << 14);
			if (reg(3, 3) & 0x08) m_lfsr = (m_lfsr & ~(1 << 6)) | (bit << 6);
		}
	}
}

void APU::clock_sequencer()
{
	// Length counter at 256Hz.
	if ((m_step & 1) == 0) for (int32_t c = 0; c < 4; ++c) clock_length(c);

	// Frequency sweep at 128Hz.
	if (m_step == 2 || m_step == 6) clock_sweep();

	// Volume envelope at 64Hz. 
	if (m_step == 7) {
		clock_envelope(0);
		clock_envelope(1);
		clock_envelope(3);
	}

	// Next step.
	m_step = (m_step + 1) & 7;
}

void APU::clock_length(int32_t c)
{
	// Deactivates a channel if a sound is done.
	Channel &ch = m_channels[c];
	if ((reg(c, 4) & 0x40) && ch.length > 0 && --ch.length == 0) ch.enabled = false;
}

void APU::clock_envelope(int32_t c)
{
	Channel &ch = m_channels[c];
	const int32_t envelope_period = reg(c, 2) & 0x07; // Envelope period betwen 0 and 7 from NRX2 lower 3bits.
	if (envelope_period == 0 || --ch.envelope_timer > 0) return;
	ch.envelope_timer = envelope_period;

	// NRX2 bit 3 indicates the direction of the volue variation. Volume is between 0 and 15.
	if (reg(c, 2) & 0x08) { 
		if (ch.volume < 15) ++ch.volume; 
	} else {
		if (ch.volume > 0) --ch.volume;
	}
}

int32_t APU::sweep_target()
{
	const int32_t delta = m_sweep_shadow >> (reg(0, 0) & 0x07); // Sweep shift is on the 3 lower bits.
	int32_t target = m_sweep_shadow + delta;
	if (reg(0, 0) & 0x08) { // NR10 bit 3 indicates the sweep direction.
		target = m_sweep_shadow - delta;
		m_sweep_negated = true;
	}
	if (target > 2047) m_channels[0].enabled = false; // If the sweep reach the max frequency, stop the cannal.
	return target;
}

void APU::clock_sweep()
{
	if (--m_sweep_timer > 0) return;

	// Detect the next update of the sweep.
	const int32_t sweep_period = (reg(0, 0) >> 4) & 0x07;
	m_sweep_timer = sweep_period ? sweep_period : 8;
	if (!m_sweep_enabled || sweep_period == 0) return;

	// Update the sweep.
	const int32_t target = sweep_target();
	if (target <= 2047 && (reg(0, 0) & 0x07)) {
		m_sweep_shadow = target;
		reg(0, 3) = target & 0xFF;
		reg(0, 4) = (reg(0, 4) & ~0x07) | (target >> 8);
		sweep_target(); // Overflow test to deactivate the channel if needed.
	}
}

void APU::trigger(int32_t c)
{
	Channel &ch = m_channels[c];
	if (c == 2 && ch.enabled && ch.timer == 2) {
		const int byte = ((ch.position + 1) & 31) / 2;
		if (byte < 4) m_wave[0] = m_wave[byte];
		else for (int i = 0; i < 4; ++i) m_wave[i] = m_wave[(byte & ~3) + i];
	}

	// Setup the channel to start a sound after writing NRX4 bit 4.
	ch.enabled = dac_enabled(c);
	ch.timer = period(c) + (c == 2 ? 6 : 0);
	ch.volume = reg(c, 2) >> 4;
	ch.envelope_timer = (reg(c, 2) & 0x07) ? (reg(c, 2) & 0x07) : 8;

	if (c == 2) ch.position = 0; // For waves, reset the position.
	if (c == 3) m_lfsr = 0x7FFF; // For noise, reset the initial value.
	if (c == 0) { // For square channel 0, rest also the sweep.
		const int32_t sweep_period = (reg(0, 0) >> 4) & 0x07;
		const int32_t shift = reg(0, 0) & 0x07;
		m_sweep_shadow = frequency(0);
		m_sweep_timer = sweep_period ? sweep_period : 8;
		m_sweep_enabled = sweep_period || shift;
		m_sweep_negated = false;
		if (shift) sweep_target();
	}
}

void APU::write_control(int32_t c, uint8_t value)
{
	// Get the current channel state then write NRX4.
	Channel &ch = m_channels[c];
	const bool was_enabled = reg(c, 4) & 0x40;
	const bool length_enabled = value & 0x40;
	const bool first_half = m_step & 1;
	reg(c, 4) = value;

	// Additionnal decrementation of the counter in a specific material case.
	if (first_half && !was_enabled && length_enabled && ch.length > 0) {
		if (--ch.length == 0 && !(value & 0x80)) ch.enabled = false;
	}

	// Trigger the channel activation.
	if (value & 0x80) {
		if (ch.length == 0) {
			ch.length = max_length(c);
			if (first_half && length_enabled) --ch.length;
		}
		trigger(c);
	}
}


void APU::sample()
{

	// Get the raw audio produced by the APU and sum it.
	if (m_power) {
		for (int32_t c = 0; c < 4; ++c) {
			if (!dac_enabled(c)) continue;
			const float analog = 1.0f - digital(c) / 7.5f;
			if (m_regs[NR51] & (0x10 << c)) m_sum.left += analog;
			if (m_regs[NR51] & (0x01 << c)) m_sum.right += analog;
		}
	}
	++m_count;

	// Phase accumulator to generate samples at m_rate.
	// In average this pass m_rate/MACHINE_FREQ * MACHINE_FREQ = m_rate times per second.
	m_phase += m_rate;
	if (m_phase < MACHINE_FREQ) return;
	m_phase -= MACHINE_FREQ;

	// Average on the period.
	const float left = m_sum.left / m_count / 4 * (((m_regs[NR50] >> 4) & 7) + 1) / 8;
	const float right = m_sum.right / m_count / 4 * ((m_regs[NR50] & 7) + 1) / 8;

	// High pass filter.
	const Sample out{ left - m_capacitor.left, right - m_capacitor.right };
	m_capacitor = { left - out.left * 0.996f, right - out.right * 0.996f };
	m_output.push(out); // Sample production.

	// Reset.
	m_sum = {};
	m_count = 0;
}
