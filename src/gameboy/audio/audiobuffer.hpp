#pragma once
#include <array>
#include <atomic>
#include <cstddef>



struct Sample
{
	float left{0};
	float right{0};
};



class AudioBuffer
{
public:

	static constexpr size_t CAPACITY = 4096;     // ~85 ms at 48 kHz.
	static constexpr size_t TARGET = 960;        // 20 ms
	static constexpr size_t MAX_BACKLOG = 2400;  // 50 ms

	void push(Sample sample)
	{
		const std::size_t w = m_write.load(std::memory_order_relaxed);
		m_data[w % CAPACITY].store(sample, std::memory_order_relaxed);
		m_write.store(w + 1, std::memory_order_release);
	}

	void pop(float *out, size_t frames) // pop 2*frames floats (left/right pairs).
	{
		size_t r = m_read.load(std::memory_order_relaxed);
		const size_t w = m_write.load(std::memory_order_acquire);
		if (w - r > MAX_BACKLOG) r = w - TARGET; // Skip if we are too late.
		for (size_t i = 0; i < frames; ++i) {
			if (r != w) m_last = m_data[r++ % CAPACITY].load(std::memory_order_relaxed);
			else { m_last.left *= 0.995f; m_last.right *= 0.995f; } // Attenuation when data is missing.
			out[2*i] = m_last.left;
			out[2*i+1] = m_last.right;
		}
		m_read.store(r, std::memory_order_release);
	}

	void clear()
	{
		m_read.store(m_write.load(std::memory_order_acquire), std::memory_order_release);
		m_last = {};
	}

	size_t size() const
	{
		const size_t r = m_read.load(std::memory_order_acquire);
		return m_write.load(std::memory_order_acquire) - r;
	}

private:

	std::array<std::atomic<Sample>, CAPACITY> m_data{};
	std::atomic<size_t> m_read{0};
	std::atomic<size_t> m_write{0};
	Sample m_last{};

};
