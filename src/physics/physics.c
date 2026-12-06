#include "physics.h"

#include <float.h>
#include <math.h>
#include <string.h>

#define SOLVER_PASSES  16
#define CCD_LIMIT      48
#define SWEEP_EPSILON  1.0e-9
#define REST_SPEED     40.0

typedef struct {
    Body* a;
    Body* b;
    Vec2  normal;
    f64   depth;
    f64   time;
} Contact;

/* === scenes === */

static Body body_make(f64 x, f64 y, f64 w, f64 h, f64 mass, f64 bounce) {
    Body body = {{x, y}, {0.0, 0.0}, {w / 2.0, h / 2.0}, 0.0, bounce};
    if(mass > 0.0) {
        body.inv_mass = 1.0 / mass;
    }
    return body;
}

void physics_init_shot(World* world, f64 speed) {
    *world = (World){0};
    world->statics[world->static_count++] = body_make(WALL_X + WALL_WIDTH / 2.0, 70.0, WALL_WIDTH, 124.0, 0.0, RESTITUTION);
    world->fast[world->fast_count++] = body_make(SHOT_X, 70.0, SHOT_WIDTH, SHOT_WIDTH, 1.0, RESTITUTION);
    world->fast[0].v.x = speed;
}

static void arena_bounds(World* world) {
    world->statics[world->static_count++] = body_make(WORLD_WIDTH / 2.0, WORLD_HEIGHT + 35.0, WORLD_WIDTH + 140.0, 70.0, 0.0, RESTITUTION);
    world->statics[world->static_count++] = body_make(-35.0, WORLD_HEIGHT / 2.0, 70.0, WORLD_HEIGHT + 100.0, 0.0, RESTITUTION);
    world->statics[world->static_count++] = body_make(WORLD_WIDTH + 35.0, WORLD_HEIGHT / 2.0, 70.0, WORLD_HEIGHT + 100.0, 0.0, RESTITUTION);
}

void physics_init_stack(World* world) {
    *world = (World){0};
    arena_bounds(world);
    world->gravity = GRAVITY;
    for(i32 i = 0; i < STACK_COUNT; i++) {
        f64 gap = i == STACK_COUNT - 1 ? 18.0 : 0.0;
        world->slow[world->slow_count++] = body_make(190.0, WORLD_HEIGHT - 10.0 - 20.0 * i - gap, 20.0, 20.0, 1.0, 0.15);
    }
}

void physics_init_arena(World* world) {
    physics_init_stack(world);
    for(i32 i = 0; i < 5; i++) {
        world->statics[world->static_count++] = body_make(322.0 + 140.0 * i, 390.0 - 64.0 * (i % 3), 40.0, 40.0, 0.0, RESTITUTION);
    }
    for(i32 i = 0; i < 10; i++) {
        f64 size = 16.0 + 4.0 * (i % 3);
        Body body = body_make(300.0 + 64.0 * i, 105.0 + 47.0 * (i % 4), size, size, size * size / 400.0, 0.25);
        body.v.x = 23.0 * ((i % 5) - 2);
        world->slow[world->slow_count++] = body;
    }
    for(i32 i = 0; i < FAST_CAPACITY; i++) {
        Body shot = body_make(510.0 + 125.0 * i, 90.0 + 112.0 * i, SHOT_WIDTH, SHOT_WIDTH, 0.4, RESTITUTION);
        shot.v.x = (i == 1 ? -0.75 : 1.0 - 0.22 * i) * SHOT_SPEED;
        world->fast[world->fast_count++] = shot;
    }
}

/* === contact geometry === */

static b32 overlap(Body* a, Body* b, Contact* contact) {
    f64 x = a->p.x - b->p.x;
    f64 y = a->p.y - b->p.y;
    f64 dx = a->half.x + b->half.x - fabs(x);
    f64 dy = a->half.y + b->half.y - fabs(y);
    if(dx <= 0.0 || dy <= 0.0) {
        return FALSE;
    }
    *contact = (Contact){.a = a, .b = b};
    if(dx < dy) {
        contact->normal.x = x < 0.0 ? -1.0 : 1.0;
        contact->depth = dx;
    } else {
        contact->normal.y = y < 0.0 ? -1.0 : 1.0;
        contact->depth = dy;
    }
    return TRUE;
}

static b32 sweep_axis(f64 p, f64 v, f64 half, f64* enter, f64* leave) {
    if(fabs(v) < SWEEP_EPSILON) {
        if(fabs(p) >= half) {
            return FALSE;
        }
        *enter = -DBL_MAX;
        *leave = DBL_MAX;
        return TRUE;
    }
    f64 first = (-half - p) / v;
    f64 last  = ( half - p) / v;
    *enter = fmin(first, last);
    *leave = fmax(first, last);
    return TRUE;
}

static void sweep(Body* a, Body* b, Contact* first) {
    f64 vx = a->v.x - b->v.x;
    f64 vy = a->v.y - b->v.y;
    f64 ex, ey, lx, ly;
    if(!sweep_axis(a->p.x - b->p.x, vx, a->half.x + b->half.x, &ex, &lx) ||
       !sweep_axis(a->p.y - b->p.y, vy, a->half.y + b->half.y, &ey, &ly)) {
        return;
    }
    f64 enter = fmax(ex, ey);
    f64 leave = fmin(lx, ly);
    if(enter < -SWEEP_EPSILON || enter >= leave || enter > first->time ||
       (first->a != NULL && enter >= first->time)) {
        return;
    }
    *first = (Contact){.a = a, .b = b, .time = fmax(enter, 0.0)};
    if(ex >= ey) {
        first->normal.x = vx > 0.0 ? -1.0 : 1.0;
    } else {
        first->normal.y = vy > 0.0 ? -1.0 : 1.0;
    }
}

/* === collision response === */

static void resolve(World* world, const Contact* contact, b32 hold_b, f64 time) {
    Body* a = contact->a;
    Body* b = contact->b;
    Vec2 n  = contact->normal;
    f64 sum = a->inv_mass + b->inv_mass;
    f64 pos_mass = hold_b ? a->inv_mass : sum;
    f64 pa = contact->depth * a->inv_mass / pos_mass;
    f64 pb = hold_b ? 0.0 : contact->depth * b->inv_mass / pos_mass;
    a->p.x += n.x * pa;
    a->p.y += n.y * pa;
    b->p.x -= n.x * pb;
    b->p.y -= n.y * pb;

    f64 vn = (a->v.x - b->v.x) * n.x + (a->v.y - b->v.y) * n.y;
    if(vn >= 0.0) {
        return;
    }
    f64 e = vn < -REST_SPEED ? fmin(a->bounce, b->bounce) : 0.0;
    f64 j = -(1.0 + e) * vn / sum;
    a->v.x += j * n.x * a->inv_mass;
    a->v.y += j * n.y * a->inv_mass;
    b->v.x -= j * n.x * b->inv_mass;
    b->v.y -= j * n.y * b->inv_mass;
    if(vn < -REST_SPEED) {
        if(world->stats.hits == 0) {
            world->stats.first_hit = time;
        }
        world->stats.hits++;
    }
}

static b32 resolve_overlap(World* world, Body* a, Body* b, b32 hold_b, f64 time) {
    Contact contact;
    if(!overlap(a, b, &contact)) {
        return FALSE;
    }
    resolve(world, &contact, hold_b, time);
    return TRUE;
}

static void solve_discrete(World* world, b32 slow, b32 fast, f64 time) {
    for(i32 pass = 0; pass < SOLVER_PASSES; pass++) {
        b32 touched = FALSE;
        if(slow) {
            for(i32 i = 0; i < world->slow_count; i++) {
                Body* body = &world->slow[i];
                for(i32 j = 0; j < world->static_count; j++) {
                    touched |= resolve_overlap(world, body, &world->statics[j], FALSE, time);
                }
                for(i32 j = 0; j < i; j++) {
                    touched |= resolve_overlap(world, body, &world->slow[j], FALSE, time);
                }
            }
        }
        if(fast) {
            for(i32 i = 0; i < world->fast_count; i++) {
                Body* body = &world->fast[i];
                for(i32 j = 0; j < world->static_count; j++) {
                    touched |= resolve_overlap(world, body, &world->statics[j], FALSE, time);
                }
                for(i32 j = 0; j < world->slow_count; j++) {
                    touched |= resolve_overlap(world, body, &world->slow[j], !slow, time);
                }
                for(i32 j = 0; j < i; j++) {
                    touched |= resolve_overlap(world, body, &world->fast[j], FALSE, time);
                }
            }
        }
        if(!touched) {
            break;
        }
    }
}

static void advance(Body* bodies, i32 count, f64 dt) {
    for(i32 i = 0; i < count; i++) {
        bodies[i].p.x += bodies[i].v.x * dt;
        bodies[i].p.y += bodies[i].v.y * dt;
    }
}

static void solve_ccd(World* world) {
    f64 remaining = PHYSICS_DT;
    solve_discrete(world, TRUE, TRUE, world->time);
    for(i32 iteration = 0; remaining > SWEEP_EPSILON; iteration++) {
        if(iteration == CCD_LIMIT) {
            world->stats.ccd_limits++;
            break;
        }
        Contact first = {.time = remaining};
        for(i32 i = 0; i < world->fast_count; i++) {
            Body* body = &world->fast[i];
            for(i32 j = 0; j < world->static_count; j++) {
                sweep(body, &world->statics[j], &first);
            }
            for(i32 j = 0; j < world->slow_count; j++) {
                sweep(body, &world->slow[j], &first);
            }
            for(i32 j = 0; j < i; j++) {
                sweep(body, &world->fast[j], &first);
            }
        }
        advance(world->slow, world->slow_count, first.time);
        advance(world->fast, world->fast_count, first.time);
        remaining -= first.time;
        if(first.a != NULL) {
            resolve(world, &first, FALSE, world->time + PHYSICS_DT - remaining);
        }
    }
    solve_discrete(world, TRUE, TRUE, world->time + PHYSICS_DT);
}

/* === fixed rate update === */

void physics_step_slow(World* world, Physics_Mode mode) {
    for(i32 i = 0; i < world->slow_count; i++) {
        world->slow[i].v.y += world->gravity * PHYSICS_DT;
    }
    if(mode != MODE_MULTI) {
        for(i32 i = 0; i < world->fast_count; i++) {
            world->fast[i].v.y += world->gravity * PHYSICS_DT;
        }
    }
    if(mode == MODE_CCD) {
        solve_ccd(world);
    } else {
        b32 fast = mode == MODE_DISCRETE;
        advance(world->slow, world->slow_count, PHYSICS_DT);
        if(fast) {
            advance(world->fast, world->fast_count, PHYSICS_DT);
        }
        solve_discrete(world, TRUE, fast, world->time + PHYSICS_DT);
    }
    world->time += PHYSICS_DT;
}

void physics_step_fast(World* world, i32 substep) {
    for(i32 i = 0; i < world->fast_count; i++) {
        world->fast[i].v.y += world->gravity * PHYSICS_FAST_DT;
    }
    advance(world->fast, world->fast_count, PHYSICS_FAST_DT);
    solve_discrete(world, FALSE, TRUE, world->time - PHYSICS_DT + (substep + 1) * PHYSICS_FAST_DT);
}

static u64 hash_number(u64 hash, f64 value) {
    u64 bits;
    memcpy(&bits, &value, sizeof(bits));
    return (hash ^ bits) * UINT64_C(1099511628211);
}

u64 physics_hash(const World* world) {
    u64 hash = UINT64_C(14695981039346656037);
    const Body* groups[] = {world->slow, world->fast};
    const i32 counts[] = {world->slow_count, world->fast_count};
    for(i32 group = 0; group < 2; group++) {
        for(i32 i = 0; i < counts[group]; i++) {
            const Body* body = &groups[group][i];
            hash = hash_number(hash, body->p.x);
            hash = hash_number(hash, body->p.y);
            hash = hash_number(hash, body->v.x);
            hash = hash_number(hash, body->v.y);
        }
    }
    return hash;
}

const char* physics_mode_name(Physics_Mode mode) {
    const char* names[] = {"Discrete 60 Hz", "CCD 60 Hz", "Multi rate 60 / 240 Hz"};
    return names[mode];
}
