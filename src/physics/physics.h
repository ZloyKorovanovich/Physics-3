#ifndef PHYSICS_INCLUDED
#define PHYSICS_INCLUDED

#include "physics_structs.h"

void physics_init_shot(World* world, f64 speed);
void physics_init_arena(World* world);
void physics_init_stack(World* world);
void physics_step_slow(World* world, Physics_Mode mode);
void physics_step_fast(World* world, i32 substep);
u64  physics_hash(const World* world);
const char* physics_mode_name(Physics_Mode mode);

#endif
