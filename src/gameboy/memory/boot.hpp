#pragma once

#include <array>
#include <cstddef>
#include <cstdint>



typedef std::array<uint8_t, 256> BootROM;

constexpr BootROM make_boot_rom()
{
	constexpr uint8_t code[] = {
		0x31, 0xFE, 0xFF,             // LD SP, $FFFE                    ; Initialize the stack pointer.
		0x3E, 0x80, 0xE0, 0x26,       // LD A, $80 | LDH [$26], A        ; Activate the APU.
		0x3E, 0x77, 0xE0, 0x24,       // LD A, $77 | LDH [$24], A        ; Set the APU volume.
		0x3E, 0xF3, 0xE0, 0x25,       // LD A, $F3 | LDH [$25], A        ; Default APU channel routing.
		0x3E, 0xFC, 0xE0, 0x47,       // LD A, $FC | LDH [$47], A        ; Setup the background palette.
		0x3E, 0x91, 0xE0, 0x40,       // LD A, $91 | LDH [$40], A        ; Activate the LCD screen.
		0x01, 0xB0, 0x01, 0xC5, 0xF1, // LD BC, $01B0 | PUSH BC | POP AF ; Initialize AF.
		0x01, 0x13, 0x00,             // LD BC, $0013                    ; Initialize BC
		0x11, 0xD8, 0x00,             // LD DE, $00D8                    ; Initialize DE
		0x21, 0x4D, 0x01,             // LD HL, $014D                    ; Initialize HL
	};
	BootROM rom{}; // Filled with NOP.
	for (std::size_t i = 0; i < sizeof(code); ++i) rom[i] = code[i];
	rom[0xFE] = 0xE0;
	rom[0xFF] = 0x50; // LDH [$50], A ; Desactivate the Boot ROM.
	return rom;
}
