# GameBoy Emulator

## The Software

This is an emulator of the original GameBoy (DMG) that is using [raylib](https://www.raylib.com/) for window, rendering, inputs and audio.

The software emulates various DMG components such as :
- **CPU Sharp SM83** : Complete instruction set, IRQ processing.
- **PPU** : Rendering through FIFO, background, 8x8/8x16 sprites, OAM, and triple buffering for Frame generation.
- **APU** : Four channels (2 square, wave, noise), sweep, length, volume, and automatic 48kHz sampling.
- **Cartridges** : No MBC, MBC1, MBC2, MBC3 (RTC, MBC30), MBC5, and savable cartridge RAM.
- **Memory** : Adress Bus from 0x0000 to 0xFFFF, WRAM, Echo RAM, OAM, HRAM, ...
- **Boot ROM** : Small code of 256bytes executed upon startup.
- **Other components** : 4MHz Clock, Timer, DMA OAM, Joypad.

Images are generated at native DMG resolution then rendered on the window though a graphic pipeline providing a LDC like rendering.

## Requirements

- A C++20 compiler.
- CMake, which will download raylib and provide compilation target.
- An OpenGL3.3-compatible GPU.

## Compilation

This can be built using CMake through the following commands :

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

## Usage

```bash
./GBE "./path/to/rom.gb" [save.sav]
```

Without the second argument, the used save will be the ROM path but with `.sav` extention.

The controls are given for QWERTY keyboard :

| Action | Key |
|---|---|
| Direction | `W` `A` `S` `D` |
| A | `E` |
| B | `LCtrl` |
| Start | `Enter` |
| Select | `LShift` |
| Volume + / −  | `Up` / `Down` |
| Toggle LCD filter | `P` |
| Shutdown Button | `Escape` |

## Saves

Saves are automatically dumped for compatible cartridges upon shutdown.

Save file is a raw dump of the cartridge RAM. For clock-equiped cartridges, this is followed by a 48bytes following BGB and VBA-M format : 5 current registers, then 5 latched registers, all with 4bytes each, and finaly an 8bytes Unix timestamp.

## Architecture

```
.gitignore
CMakeLists.txt
src/
├── main.cpp               Window, shaders, audio output and joystick input.
└── gameboy/
    ├── gameboy.{h,cpp}    Put together the components.
    ├── clock.{h,cpp}      Clock at 4194304Hz.
    ├── timer.{h,cpp}      DMG Timer.
    ├── joypad.hpp         DMG inputs.
    ├── cpu/               SM83 emulation though ControlUnit, ALU, IDU, registers, opcodes, ...
    ├── memory/            Bus, memory, cartridge, DMA, boot ROM.
    ├── video/             PPU and Frame triple buffering.
    └── audio/             APU and audio samples buffer.
```









