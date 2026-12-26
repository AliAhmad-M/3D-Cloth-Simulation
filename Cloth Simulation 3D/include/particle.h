#pragma once
#include <stdint.h>
#include <stdbool.h>

#include "vector3.h"

typedef struct {
    vector3_t prev_position;
    vector3_t curr_position;
    vector3_t acceleration;
    vector3_t normal;

    float u;
    float v;
    float strain;
    float radius;
    float inv_mass;

    bool is_fixed;
    bool is_grabbed;

    uint8_t color_r;
    uint8_t color_g;
    uint8_t color_b;
} particle_t;

void particle_create(particle_t* particle);
void particle_add_acceleration(particle_t* particle, vector3_t acc);
void particle_add_force(particle_t* particle, vector3_t force);
void particle_verlet_step(particle_t* particle, float dt, float drag_per_sec);
bool particle_is_immovable(const particle_t* particle);