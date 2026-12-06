#ifndef PHYSICS_STRUCTS_INCLUDED
#define PHYSICS_STRUCTS_INCLUDED

#include "../base.h"

#define PHYSICS_HZ       60
#define PHYSICS_FAST_HZ  240
#define PHYSICS_SUBSTEPS (PHYSICS_FAST_HZ / PHYSICS_HZ)
#define PHYSICS_DT       (1.0 / PHYSICS_HZ)
#define PHYSICS_FAST_DT  (1.0 / PHYSICS_FAST_HZ)

#define WORLD_WIDTH      1000
#define WORLD_HEIGHT     410
#define WALL_X           430.0
#define WALL_WIDTH       10.0
#define SHOT_X           414.0
#define SHOT_WIDTH       12.0
#define SHOT_SPEED       2000.0
#define RESTITUTION      0.8
#define GRAVITY          680.0
#define STATIC_CAPACITY  8
#define SLOW_CAPACITY    16
#define FAST_CAPACITY    3
#define STACK_COUNT      6

typedef struct {
    f64 x;
    f64 y;
} Vec2;

typedef struct {
    Vec2 p;
    Vec2 v;
    Vec2 half;
    f64  inv_mass;
    f64  bounce;
} Body;

typedef enum {
    MODE_DISCRETE,
    MODE_CCD,
    MODE_MULTI,
    MODE_COUNT
} Physics_Mode;

typedef struct {
    u64 hits;
    u64 ccd_limits;
    f64 first_hit;
} Physics_Stats;

typedef struct {
    Body          statics[STATIC_CAPACITY];
    Body          slow[SLOW_CAPACITY];
    Body          fast[FAST_CAPACITY];
    i32           static_count;
    i32           slow_count;
    i32           fast_count;
    f64           gravity;
    f64           time;
    Physics_Stats stats;
} World;

#endif
