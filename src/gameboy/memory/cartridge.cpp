#include "gameboy/memory/cartridge.h"
#include "cartridge.h"

#include <chrono>
#include <fstream>
#include <iterator>
#include <stdexcept>



static inline int64_t get_now()
{
	return duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

static inline std::vector<uint8_t> read_file(const std::filesystem::path &path)
{
	std::ifstream file(path, std::ios::binary);
	if (!file) throw std::runtime_error("Unable to open file '" + path.string() + "'");
	return std::vector<uint8_t>{ std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
}



Cartridge Cartridge::load(
	const std::filesystem::path &gb,
	const std::filesystem::path &sav
) {

	// Open the cartridge ROM.
	Cartridge cart;
	cart.m_rom = read_file(gb);
	if (cart.m_rom.size() < 0x150) throw std::runtime_error("ROM size is too small");

	// Extract the cartridge MBC chip type.
	const uint8_t type = cart.m_rom[0x147];
	switch (type) {
	case 0x00: case 0x08: case 0x09:
		cart.m_mbc = MBC::NONE;
		break;
	case 0x01: case 0x02: case 0x03:
		cart.m_mbc = MBC::MBC1;
		break;
	case 0x05: case 0x06:
		cart.m_mbc = MBC::MBC2;
		break;
	case 0x0F: case 0x10: case 0x11: case 0x12: case 0x13:
		cart.m_mbc = MBC::MBC3;
		break;
	case 0x19: case 0x1A: case 0x1B: case 0x1C: case 0x1D: case 0x1E:
		cart.m_mbc = MBC::MBC5;
		break;
	default: throw std::runtime_error("Cartridge type not supported");
	}

	// Extract other cartridge info.
	cart.m_battery = 
		type == 0x03 || type == 0x06 || type == 0x09 || type == 0x0F ||
		type == 0x10 || type == 0x13 || type == 0x1B || type == 0x1E;
	cart.m_has_rtc = type == 0x0F || type == 0x10;
	cart.m_rumble = type >= 0x1C && type <= 0x1E;

	// Prepare cartridge RAM.
	static constexpr size_t ram_sizes[] = {
		0, 0x800, 0x2000, 0x8000, 0x20000, 0x10000
	};
	const uint8_t code = cart.m_rom[0x149];
	if (code > 5) throw std::runtime_error("Invalid RAM size");
	cart.m_ram.assign(cart.m_mbc == MBC::MBC2 ? 512 : ram_sizes[code], 0xFF);
	
	// Prepare cartridge ROM.
	const uint8_t rom_code = cart.m_rom[0x148];
	if (rom_code > 8) throw std::runtime_error("taille de ROM invalide");
	cart.m_rom.resize(((size_t)0x8000) << rom_code, 0xFF);

	// Load the SAV file if existing.
	cart.m_rtc_time = get_now();
	cart.m_sav = sav;
	if (cart.m_battery && std::filesystem::exists(cart.m_sav)) {
		const auto data = read_file(cart.m_sav);
		
		// Restaure cartridge RAM and clock registers if the cartridge has any. 
		for (size_t i = 0; i < cart.m_ram.size() && i < data.size(); ++i) cart.m_ram[i] = data[i];
		const size_t p = cart.m_ram.size();
		if (cart.m_has_rtc && data.size() >= p + 44) {

			// Load the registers.
			for (int32_t i = 0; i < 5; ++i) {
				cart.m_rtc[i] = data[p+i*4];
				cart.m_latched[i] = data[p+20+i*4];
			}

			// Load the last update time.
			const int32_t bytes = data.size() >= p + 48 ? 8 : 4;
			uint64_t t = 0;
			for (int32_t i = 0; i < bytes; ++i) t |= static_cast<uint64_t>(data[p+40+i]) << (8*i);
			cart.m_rtc_time = static_cast<int64_t>(t);
		}
	}

	// The cartridge is initialized.
	return cart;
}

void Cartridge::save(const std::filesystem::path &sav) const
{
	if (!sav.empty()) m_sav = sav;
	if (!m_battery || m_rom.empty() || m_sav.empty()) return;
	std::ofstream file(m_sav, std::ios::binary);
	file.write(reinterpret_cast<const char *>(m_ram.data()), static_cast<std::streamsize>(m_ram.size()));
	if (m_has_rtc) {
		const auto put = [&file](uint64_t value, int32_t bytes) {
			for (int32_t i = 0; i < bytes; ++i) file.put(static_cast<char>(value >> (8*i)));
		};
		for (uint8_t reg : m_rtc) put(reg, 4);
		for (uint8_t reg : m_latched) put(reg, 4);
		put(static_cast<uint64_t>(m_rtc_time), 8);
	}
	if (!file) throw std::runtime_error("Save failed");
}



uint8_t Cartridge::read(uint16_t address)
{
	if (m_rom.empty()) return 0xFF;
	if (address < 0x8000) return m_rom[rom_offset(address)];
	if (m_mbc != MBC::NONE && !m_ram_enabled) return 0xFF;
	if (m_has_rtc && m_ram_bank >= 0x08 && m_ram_bank <= 0x0C) return m_latched[m_ram_bank - 0x08];
	const int32_t bank = ram_bank();
	if (bank < 0 || m_ram.empty()) return 0xFF;
	if (m_mbc == MBC::MBC2) return 0xF0 | (m_ram[address & 0x1FF] & 0x0F);
	return m_ram[(bank * 0x2000 + (address - 0xA000)) % m_ram.size()];
}

void Cartridge::write(uint16_t address, uint8_t value)
{
	if (m_rom.empty()) return;
	if (address < 0x8000) {
		write_register(address, value);
		return;
	}
	if (m_mbc != MBC::NONE && !m_ram_enabled) return;
	if (m_has_rtc && m_ram_bank >= 0x08 && m_ram_bank <= 0x0C) {
		static constexpr uint8_t masks[5] = {0x3F, 0x3F, 0x1F, 0xFF, 0xC1};
		const int32_t i = m_ram_bank - 0x08;
		update_rtc();
		m_rtc[i] = value & masks[i];
		return;
	}
	const int32_t bank = ram_bank();
	if (bank < 0 || m_ram.empty()) return;
	if (m_mbc == MBC::MBC2) {
		m_ram[address & 0x1FF] = value & 0x0F;
		return;
	}
	m_ram[(bank * 0x2000 + (address - 0xA000)) % m_ram.size()] = value;
}



size_t Cartridge::rom_offset(uint16_t address) const
{
	size_t bank = 0;
	if (address >= 0x4000) {
		bank = m_rom_bank;
		if (m_mbc == MBC::MBC1) bank |= m_ram_bank << 5;
	} else if (m_mbc == MBC::MBC1 && m_mode) {
		bank = m_ram_bank << 5;
	}
	return (bank * 0x4000 + (address & 0x3FFF)) % m_rom.size();
}

int32_t Cartridge::ram_bank() const
{
	switch (m_mbc) {
	case MBC::MBC1: return m_mode ? m_ram_bank : 0;
	case MBC::MBC3: return m_ram_bank < 8 ? m_ram_bank : -1;
	case MBC::MBC5: return m_ram_bank;
	default: return 0;
	}
}

void Cartridge::write_register(uint16_t address, uint8_t value)
{
	const bool enable = (value & 0x0F) == 0x0A;
	switch (m_mbc) {
	case MBC::NONE:
		break;
	case MBC::MBC1:
		if (address < 0x2000) m_ram_enabled = enable;
		else if (address < 0x4000) m_rom_bank = (value & 0x1F) ? (value & 0x1F) : 1;
		else if (address < 0x6000) m_ram_bank = value & 0x03;
		else m_mode = value & 0x01;
		break;
	case MBC::MBC2:
		if (address >= 0x4000) break;
		if (address & 0x0100) m_rom_bank = (value & 0x0F) ? (value & 0x0F) : 1;
		else m_ram_enabled = enable;
		break;
	case MBC::MBC3: {
		const bool mbc30 = m_rom.size() > 0x200000 || m_ram.size() > 0x8000;
		if (address < 0x2000) m_ram_enabled = enable;
		else if (address < 0x4000) {
			const uint8_t bank = value & (mbc30 ? 0xFF : 0x7F);
			m_rom_bank = bank ? bank : 1;
		}
		else if (address < 0x6000) m_ram_bank = value & 0x0F;
		else {                                   // 0 puis 1 : fige l'heure
			if (m_latch_previous == 0 && value == 1) {
				update_rtc();
				m_latched = m_rtc;
			}
			m_latch_previous = value;
		}
		break;
	}
	case MBC::MBC5:
		if (address < 0x2000) m_ram_enabled = enable;
		else if (address < 0x3000) m_rom_bank = (m_rom_bank & 0x100) | value;
		else if (address < 0x4000) m_rom_bank = (m_rom_bank & 0x0FF) | ((value & 1) << 8);
		else if (address < 0x6000) m_ram_bank = value & (m_rumble ? 0x07 : 0x0F);
		break;
	}
}

void Cartridge::update_rtc()
{
	const int64_t now = get_now();
	int64_t elapsed = now - m_rtc_time;
	m_rtc_time = now;
	if ((m_rtc[4] & 0x40) || elapsed <= 0) return;
	int64_t days = m_rtc[3] | ((m_rtc[4] & 0x01) << 8);
	const int64_t total = m_rtc[0] + 60 * m_rtc[1] + 3600 * m_rtc[2] + 86400 * days + elapsed;
	m_rtc[0] = total % 60;
	m_rtc[1] = (total / 60) % 60;
	m_rtc[2] = (total / 3600) % 24;
	days = total / 86400;
	if (days > 511) m_rtc[4] |= 0x80;
	m_rtc[3] = days & 0xFF;
	m_rtc[4] = (m_rtc[4] & 0xC0) | ((days >> 8) & 0x01);
}
