#include "base.h"
#include "game/game.h"

#include <SDL3/SDL_main.h>

i32 main(i32 argc, char** argv) {
    return game_run(argc, argv);
}
