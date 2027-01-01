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

##








### Un M-cycle

`Clock` appelle `GameBoy::clock_rising()` à chaque cycle d’horloge. Un cycle sur quatre, les composants avancent dans cet ordre :

1. joypad, timer, DMA ;
2. PPU (4 dots) ;
3. APU (cadencé par le compteur du timer) ;
4. CPU ;
5. application du bug OAM.

L’ordre compte : plusieurs comportements supposent que les périphériques avancent avant le CPU.

L’horloge exécute une trame d’un bloc (70 224 cycles), puis dort jusqu’à l’échéance suivante.













### CPU

`ControlUnit` exécute au plus un accès mémoire par M-cycle. Le fetch de l’instruction suivante recouvre le dernier cycle de l’instruction en cours. Une interruption est représentée par une instruction spéciale de 5 M-cycles.

## How to use the emulator without `main.cpp`

Code example :
```cpp
auto gameboy = GameBoy::make(); // Create the DMG emulator. 
gameboy->load("rom.gb");        // Or gameboy->load("rom.gb", "save.sav"); for save other than rom.sav.

std::thread emulation([&] { gameboy->run(); }); // GameBoy::run runs until GameBoy::stop() is called.

gameboy->joypad().a(true);             // Press a button.
gameboy->joypad().b(false);            // Release a button.
const Frame &frame = gameboy->frame(); // 160x144 with shades from 0 (transparent) to 3 (black).

gameboy->stop();  // Stop the emulation.
emulation.join(); // Wait for the emulation thread to be done.
```
For more, like audio handling, please refer to how `main.cpp` is doing.

## Tests

The emulator was tested on Blargg's test ROMs. Test output (`SC = 0x81`) is dumped on `stdout`.
