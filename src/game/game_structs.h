#ifndef GAME_STRUCTS_INCLUDED
#define GAME_STRUCTS_INCLUDED

#include "../physics/physics.h"
#include <SDL3/SDL.h>

#define SCREEN_WIDTH  1200
#define SCREEN_HEIGHT 780

typedef enum {
    VIEW_SHOT,
    VIEW_ARENA
} Game_View;

typedef struct {
    World        shots[MODE_COUNT];
    World        arena;
    Physics_Mode mode;
    Game_View    view;
    b32          paused;
    i32          ticks;
    i32          fast_steps;
} Game;

void game_render(SDL_Renderer* renderer, Game* game, b32 interactive);
void game_key(Game* game, SDL_Keycode key);
void game_reset(Game* game);
void game_step(Game* game);
b32  graphics_init(SDL_Window* window, SDL_Renderer* renderer);
void graphics_event(const SDL_Event* event);
void graphics_shutdown(b32 interactive);
i32  experiment_run(void);
i32  experiment_capture(const char* directory);

#endif
