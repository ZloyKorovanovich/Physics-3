#include "game.h"
#include "game_structs.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

void game_reset(Game* game) {
    for(i32 i = 0; i < MODE_COUNT; i++) {
        physics_init_shot(&game->shots[i], SHOT_SPEED);
    }
    physics_init_arena(&game->arena);
    game->ticks = 0;
    game->fast_steps = 0;
    game->paused = game->view == VIEW_SHOT;
}

void game_step(Game* game) {
    if(game->view == VIEW_SHOT) {
        for(i32 i = 0; i < MODE_COUNT; i++) {
            physics_step_slow(&game->shots[i], (Physics_Mode)i);
        }
        for(i32 i = 0; i < PHYSICS_SUBSTEPS; i++) {
            physics_step_fast(&game->shots[MODE_MULTI], i);
        }
        game->paused = TRUE;
        game->fast_steps += PHYSICS_SUBSTEPS;
    } else {
        physics_step_slow(&game->arena, game->mode);
        if(game->mode == MODE_MULTI) {
            for(i32 i = 0; i < PHYSICS_SUBSTEPS; i++) {
                physics_step_fast(&game->arena, i);
            }
            game->fast_steps += PHYSICS_SUBSTEPS;
        }
    }
    game->ticks++;
}

void game_key(Game* game, SDL_Keycode key) {
    switch(key) {
        case SDLK_TAB:
            game->view = game->view == VIEW_SHOT ? VIEW_ARENA : VIEW_SHOT;
            game_reset(game);
            break;
        case SDLK_1:
        case SDLK_2:
        case SDLK_3:
            game->view = VIEW_ARENA;
            game->mode = (Physics_Mode)(key - SDLK_1);
            game_reset(game);
            break;
        case SDLK_R:
            game_reset(game);
            break;
        case SDLK_SPACE:
            if(game->view == VIEW_SHOT && game->ticks > 0) {
                game_reset(game);
            }
            game->paused = !game->paused;
            break;
        case SDLK_N:
            if(game->paused && (game->view == VIEW_ARENA || game->ticks == 0)) {
                game->fast_steps = 0;
                game_step(game);
            }
            break;
        default:
            break;
    }
}

static i32 game_window(void) {
    if(!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Window* window;
    SDL_Renderer* renderer;
    if(!SDL_CreateWindowAndRenderer("Mechanics Lab", SCREEN_WIDTH, SCREEN_HEIGHT,
                                    SDL_WINDOW_RESIZABLE, &window, &renderer)) {
        fprintf(stderr, "SDL_CreateWindowAndRenderer: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    if(!graphics_init(window, renderer)) {
        fprintf(stderr, "Could not initialize Dear ImGui\n");
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_SetWindowMinimumSize(window, 850, 580);
    b32 vsync = SDL_SetRenderVSync(renderer, 1);
    Game game = {.mode = MODE_MULTI, .view = VIEW_SHOT};
    game_reset(&game);

    f64 accumulator = 0.0;
    u64 last = SDL_GetTicksNS();
    b32 running = TRUE;
    while(running) {
        SDL_Event event;
        game.fast_steps = 0;
        while(SDL_PollEvent(&event)) {
            graphics_event(&event);
            if(event.type == SDL_EVENT_QUIT) {
                running = FALSE;
            }
            if(event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
                if(event.key.key == SDLK_ESCAPE) {
                    running = FALSE;
                } else {
                    game_key(&game, event.key.key);
                }
            }
        }
        u64 now = SDL_GetTicksNS();
        f64 frame_dt = (f64)(now - last) / 1.0e9;
        last = now;
        if(game.paused) {
            accumulator = 0.0;
        } else {
            accumulator += fmin(frame_dt, 0.1);
            while(accumulator >= PHYSICS_DT && !game.paused) {
                game_step(&game);
                accumulator -= PHYSICS_DT;
            }
        }
        game_render(renderer, &game, TRUE);
        SDL_RenderPresent(renderer);
        if(!vsync) {
            SDL_Delay(1);
        }
    }
    graphics_shutdown(TRUE);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

i32 game_run(i32 argc, char** argv) {
    if(argc == 1) {
        return game_window();
    }
    if(argc == 2 && strcmp(argv[1], "--benchmark") == 0) {
        return experiment_run();
    }
    if(argc == 3 && strcmp(argv[1], "--capture") == 0) {
        return experiment_capture(argv[2]);
    }
    fprintf(stderr, "Usage: mechanics [--benchmark | --capture DIRECTORY]\n");
    return 1;
}
