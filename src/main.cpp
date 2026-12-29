#include "gameboy/gameboy.h"
#include <memory>



int main()
{
	std::unique_ptr<GameBoy> gameboy = GameBoy::make();
	return 0;
}
