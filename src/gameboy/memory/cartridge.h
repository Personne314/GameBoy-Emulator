#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>



class Cartridge
{
public:

	Cartridge() = default;
	Cartridge(const Cartridge&) = delete;
	Cartridge &operator=(const Cartridge&) = delete;
	Cartridge(Cartridge&&) = default;
	Cartridge &operator=(Cartridge&&) = default;
	~Cartridge()
	{
		save();
	}

	void reset()
	{
		m_ram_enabled = false;
		m_rom_bank = 1;
		m_ram_bank = 0;
		m_mode = 0;
		m_latch_previous = 0xFF;
	}

	void save(const std::filesystem::path &sav = "") const;

	uint8_t read(uint16_t address); // Called by the bus for 0000-7FFF and A000-BFFF
	void write(uint16_t address, uint8_t value);

	void set_save_path(const std::filesystem::path &sav)
	{
		m_sav = sav;
	}
	
	bool is_loaded() const
	{
		return !m_rom.empty();
	}

	static Cartridge load(
		const std::filesystem::path &gb,
		const std::filesystem::path &sav = ""
	);

private:

	enum class MBC
	{
		NONE,
		MBC1,
		MBC2,
		MBC3,
		MBC5
	};

	std::size_t rom_offset(uint16_t address) const;
	int32_t ram_bank() const;
	void write_register(uint16_t address, uint8_t value);
	void update_rtc();

	MBC m_mbc{MBC::NONE};
	std::vector<uint8_t> m_rom;
	std::vector<uint8_t> m_ram;
	mutable std::filesystem::path m_sav;

	bool m_battery{false};
	bool m_has_rtc{false};
	bool m_rumble{false};
	bool m_ram_enabled{false};

	uint16_t m_rom_bank{1};
	uint8_t m_ram_bank{0};
	uint8_t m_mode{0}; // MBC1 only.

	// Clock for MBC3 : sec, min, hour, day low, day high
	std::array<uint8_t, 5> m_rtc{};
	std::array<uint8_t, 5> m_latched{};
	uint8_t m_latch_previous{0xFF};
	int64_t m_rtc_time{0}; // Last update time.

};
