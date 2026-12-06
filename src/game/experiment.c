#include "game_structs.h"

#include <math.h>
#include <stdio.h>

#define TRIALS             5
#define FRAMES_PER_TRIAL   1200
#define RESET_INTERVAL     240
#define SHOT_BATCH_SIZE    64
#define SHOT_BATCHES       256
#define CAPTURE_FPS        15
#define DEMO_SECONDS       20

typedef struct {
    f64 slow_ms;
    f64 fast_ms;
    u64 fast_steps;
    u64 limits;
    u64 hash;
    b32 repeatable;
} Timing;

static void advance_frame(World* world, Physics_Mode mode) {
    physics_step_slow(world, mode);
    if(mode == MODE_MULTI) {
        for(i32 i = 0; i < PHYSICS_SUBSTEPS; i++) {
            physics_step_fast(world, i);
        }
    }
}

static void measure_shot(Physics_Mode mode) {
    World shots[SHOT_BATCH_SIZE];
    u64 counts = 0;
    for(i32 batch = 0; batch <= SHOT_BATCHES; batch++) {
        for(i32 i = 0; i < SHOT_BATCH_SIZE; i++) {
            physics_init_shot(&shots[i], SHOT_SPEED);
        }
        u64 start = SDL_GetPerformanceCounter();
        for(i32 i = 0; i < SHOT_BATCH_SIZE; i++) {
            advance_frame(&shots[i], mode);
        }
        if(batch > 0) {
            counts += SDL_GetPerformanceCounter() - start;
        }
    }
    i32 frames = SHOT_BATCHES * SHOT_BATCH_SIZE;
    f64 ms = (f64)counts * 1000.0 / (f64)SDL_GetPerformanceFrequency();
    printf("shot_timing,%d,%d,%.6f,%.9f\n", mode, frames, ms, ms / frames);
}

static Timing measure_arena(Physics_Mode mode) {
    Timing result = {.repeatable = TRUE};
    u64 slow_counts = 0;
    u64 fast_counts = 0;
    World world;
    physics_init_arena(&world);
    for(i32 i = 0; i < RESET_INTERVAL; i++) {
        advance_frame(&world, mode);
    }
    for(i32 trial = 0; trial < TRIALS; trial++) {
        u64 hash = 0;
        for(i32 frame = 0; frame < FRAMES_PER_TRIAL; frame++) {
            if(frame % RESET_INTERVAL == 0) {
                physics_init_arena(&world);
            }
            u64 start = SDL_GetPerformanceCounter();
            physics_step_slow(&world, mode);
            slow_counts += SDL_GetPerformanceCounter() - start;
            if(mode == MODE_MULTI) {
                start = SDL_GetPerformanceCounter();
                for(i32 i = 0; i < PHYSICS_SUBSTEPS; i++) {
                    physics_step_fast(&world, i);
                }
                fast_counts += SDL_GetPerformanceCounter() - start;
                result.fast_steps += PHYSICS_SUBSTEPS;
            }
            if((frame + 1) % RESET_INTERVAL == 0) {
                result.limits += world.stats.ccd_limits;
            }
            hash = (hash ^ physics_hash(&world)) * UINT64_C(1099511628211);
        }
        if(trial == 0) {
            result.hash = hash;
        } else {
            result.repeatable &= hash == result.hash;
        }
    }
    f64 ms_per_count = 1000.0 / (f64)SDL_GetPerformanceFrequency();
    result.slow_ms = (f64)slow_counts * ms_per_count;
    result.fast_ms = (f64)fast_counts * ms_per_count;
    return result;
}

static void measure_stack(Physics_Mode mode) {
    World world;
    physics_init_stack(&world);
    f64 drift = 0.0;
    f64 penetration = 0.0;
    f64 jitter = 0.0;
    for(i32 tick = 0; tick < PHYSICS_HZ * 10; tick++) {
        f64 top_y = world.slow[STACK_COUNT - 1].p.y;
        advance_frame(&world, mode);
        if(tick >= PHYSICS_HZ * 8) {
            jitter = fmax(jitter, fabs(top_y - world.slow[STACK_COUNT - 1].p.y));
        }
        penetration = fmax(penetration, world.slow[0].p.y + 10.0 - WORLD_HEIGHT);
        for(i32 i = 0; i < STACK_COUNT; i++) {
            drift = fmax(drift, fabs(world.slow[i].p.x - 190.0));
            if(i > 0) {
                f64 gap = world.slow[i - 1].p.y - world.slow[i].p.y;
                penetration = fmax(penetration, 20.0 - fabs(gap));
            }
        }
    }
    printf("stack,%d,%.9f,%.9f,%.9f,%.9f\n", mode, drift, penetration, jitter, world.slow[STACK_COUNT - 1].p.y);
}

i32 experiment_run(void) {
    printf("shot,mode,speed_px_s,x_px,vx_px_s,hits,hit_ms\n");
    const f64 speeds[] = {SHOT_SPEED, 9600.0, 0.0};
    for(i32 speed = 0; speed < 3; speed++) {
        for(i32 mode = 0; mode < MODE_COUNT; mode++) {
            World world;
            physics_init_shot(&world, speeds[speed]);
            advance_frame(&world, (Physics_Mode)mode);
            printf("shot,%d,%.0f,%.9f,%.9f,%llu,%.9f\n", mode, speeds[speed],
                   world.fast[0].p.x, world.fast[0].v.x, (unsigned long long)world.stats.hits,
                   world.stats.first_hit * 1000.0);
        }
    }
    World corridor;
    physics_init_shot(&corridor, SHOT_SPEED);
    corridor.statics[1] = corridor.statics[0];
    corridor.statics[1].p.x = 405.0;
    corridor.static_count++;
    corridor.fast[0].p.x = 420.0;
    advance_frame(&corridor, MODE_CCD);
    printf("corridor,mode,x_px,vx_px_s,hits,hit_ms\n");
    printf("corridor,%d,%.9f,%.9f,%llu,%.9f\n", MODE_CCD, corridor.fast[0].p.x,
           corridor.fast[0].v.x, (unsigned long long)corridor.stats.hits, corridor.stats.first_hit * 1000.0);

    printf("shot_timing,mode,frames,simulation_ms,ms_frame\n");
    for(i32 mode = 0; mode < MODE_COUNT; mode++) {
        measure_shot((Physics_Mode)mode);
    }
    printf("stack,mode,max_x_drift_px,peak_penetration_px,late_top_step_px,final_top_y_px\n");
    for(i32 mode = 0; mode < MODE_COUNT; mode++) {
        measure_stack((Physics_Mode)mode);
    }
    printf("arena,mode,frames,simulation_ms,ms_frame,main_step_ms,fast_step_ms,fast_steps_frame,ccd_limits,repeatable,path_hash\n");
    for(i32 mode = 0; mode < MODE_COUNT; mode++) {
        Timing result = measure_arena((Physics_Mode)mode);
        i32 frames = TRIALS * FRAMES_PER_TRIAL;
        f64 total = result.slow_ms + result.fast_ms;
        f64 fast_step_ms = result.fast_steps ? result.fast_ms / (f64)result.fast_steps : 0.0;
        printf("arena,%d,%d,%.6f,%.9f,%.9f,%.9f,%.2f,%llu,%d,%016llx\n",
               mode, frames, total, total / frames, result.slow_ms / frames, fast_step_ms,
               (f64)result.fast_steps / frames, (unsigned long long)result.limits, result.repeatable,
               (unsigned long long)result.hash);
    }
    return 0;
}

static b32 save_frame(SDL_Renderer* renderer, const char* directory, const char* name) {
    char path[2048];
    i32 length = snprintf(path, sizeof(path), "%s/%s.bmp", directory, name);
    if(length < 0 || (size_t)length >= sizeof(path)) {
        fprintf(stderr, "Capture path is too long\n");
        return FALSE;
    }
    SDL_Surface* frame = SDL_RenderReadPixels(renderer, NULL);
    if(frame == NULL) {
        fprintf(stderr, "SDL_RenderReadPixels: %s\n", SDL_GetError());
        return FALSE;
    }
    b32 saved = SDL_SaveBMP(frame, path);
    SDL_DestroySurface(frame);
    if(!saved) {
        fprintf(stderr, "%s: %s\n", path, SDL_GetError());
    }
    return saved;
}

i32 experiment_capture(const char* directory) {
    if(!SDL_Init(0)) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Surface* surface = SDL_CreateSurface(SCREEN_WIDTH, SCREEN_HEIGHT, SDL_PIXELFORMAT_XRGB8888);
    SDL_Renderer* renderer = surface ? SDL_CreateSoftwareRenderer(surface) : NULL;
    if(renderer == NULL || !graphics_init(NULL, renderer)) {
        fprintf(stderr, "Capture renderer: %s\n", SDL_GetError());
        SDL_DestroyRenderer(renderer);
        SDL_DestroySurface(surface);
        SDL_Quit();
        return 1;
    }

    Game game = {.view = VIEW_SHOT};
    game_reset(&game);
    b32 saved = TRUE;
    const char* stills[] = {"arena_discrete", "arena_ccd", "arena_multi"};
    for(i32 frame = 0; frame < CAPTURE_FPS * DEMO_SECONDS && saved; frame++) {
        i32 second = frame / CAPTURE_FPS;
        if(frame == 2 * CAPTURE_FPS) {
            game_step(&game);
        }
        if(second >= 5) {
            i32 mode = (second - 5) / 5;
            if(frame == (5 + 5 * mode) * CAPTURE_FPS) {
                game.view = VIEW_ARENA;
                game.mode = (Physics_Mode)mode;
                game_reset(&game);
            }
            game.fast_steps = 0;
            for(i32 i = 0; i < PHYSICS_HZ / CAPTURE_FPS; i++) {
                game_step(&game);
            }
        }
        game_render(renderer, &game, FALSE);
        if(frame == 0) {
            saved = save_frame(renderer, directory, "shot_start");
        }
        if(frame == 2 * CAPTURE_FPS) {
            saved = save_frame(renderer, directory, "shot_result");
        }
        if(second >= 5 && (frame - 9) % (5 * CAPTURE_FPS) == 0) {
            saved = save_frame(renderer, directory, stills[(second - 5) / 5]);
        }
        if(saved) {
            char name[32];
            snprintf(name, sizeof(name), "frame_%03d", frame);
            saved = save_frame(renderer, directory, name);
        }
        SDL_RenderPresent(renderer);
    }
    graphics_shutdown(FALSE);
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(surface);
    SDL_Quit();
    return saved ? 0 : 1;
}
