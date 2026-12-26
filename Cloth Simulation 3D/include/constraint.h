#pragma once
#include <stdbool.h>
#include "particle.h"

typedef enum {
    CONSTRAINT_STRUCTURAL = 0,
    CONSTRAINT_SHEAR      = 1,
    CONSTRAINT_BENDING    = 2
} constraint_type_t;

typedef struct {
    particle_t* a;
    particle_t* b;

    float initial_dist;
    float stiffness;
    constraint_type_t type;
    bool is_active;
} constraint_t;

constraint_t cloth_constraint_add(particle_t* a, particle_t* b, constraint_type_t type, float stiffness);
void cloth_constraint_resolve(constraint_t* c, float global_stiffness);
float cloth_constraint_strain(const constraint_t* c);