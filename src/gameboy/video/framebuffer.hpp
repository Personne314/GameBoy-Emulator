#pragma once
#include <array>
#include <atomic>
#include <cstdint>



static inline constexpr int32_t WIDTH = 160;
static inline constexpr int32_t HEIGHT = 144;
typedef std::array<uint8_t, WIDTH * HEIGHT> Frame;



class FrameBuffers
{
public:

	void publish(const Frame &frame)
	{
		m_buffers[m_back] = frame;
		m_back = m_middle.exchange(m_back | 0x04, std::memory_order_acq_rel) & 0x03;
	}

	const Frame &acquire() const
	{
		if (m_middle.load(std::memory_order_relaxed) & 0x04) {
			m_front = m_middle.exchange(m_front, std::memory_order_acq_rel) & 0x03;
		}
		return m_buffers[m_front];
	}

private:

	std::array<Frame, 3> m_buffers{};
	mutable std::atomic<uint8_t> m_middle{1};
	uint8_t m_back{0};
	mutable uint8_t m_front{2};
};
