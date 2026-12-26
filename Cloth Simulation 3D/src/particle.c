#include <math.h>
#include "particle.h"

void particle_create(particle_t* particle) {
    particle->prev_position = (vector3_t){ 0.0f, 0.0f, 0.0f };
    particle->curr_position = (vector3_t){ 0.0f, 0.0f, 0.0f };
    particle->acceleration  = (vector3_t){ 0.0f, 0.0f, 0.0f };
    particle->normal        = (vector3_t){ 0.0f, 1.0f, 0.0f };

    particle->u        = 0.0f;
    particle->v        = 0.0f;
    particle->strain   = 0.0f;
    particle->radius   = 0.012f;
    particle->inv_mass = 1.0f;

    particle->is_fixed   = false;
    particle->is_grabbed = false;

    particle->color_r = 235;
    particle->color_g = 238;
    particle->color_b = 245;
}

bool particle_is_immovable(const particle_t* particle) {
    return particle->is_fixed || particle->is_grabbed || particle->inv_mass <= 0.0f;
}

void particle_add_acceleration(particle_t* particle, vector3_t acc) {
    if (particle_is_immovable(particle)) return;
    particle->acceleration = vector3_add(particle->acceleration, acc);
}

void particle_add_force(particle_t* particle, vector3_t force) {
    if (particle_is_immovable(particle)) return;
    particle->acceleration = vector3_add(
        particle->acceleration,
        vector3_mul(force, particle->inv_mass)
    );
}

void particle_verlet_step(particle_t* particle, float dt, float drag_per_sec) {
    if (particle_is_immovable(particle)) {
        particle->prev_position = particle->curr_position;
        particle->acceleration  = (vector3_t){ 0.0f, 0.0f, 0.0f };
        return;
    }

    float damping = expf(-drag_per_sec * dt);
    vector3_t velocity = vector3_sub(particle->curr_position, particle->prev_position);
    // Clamp extreme instantaneous displacement for unconditional numerical safety
    velocity = vector3_clamp_len(velocity, 0.25f);

    vector3_t acc_step = vector3_mul(particle->acceleration, dt * dt);
    vector3_t next_pos = vector3_add(
        vector3_add(particle->curr_position, vector3_mul(velocity, damping)),
        acc_step
    );

    particle->prev_position = particle->curr_position;
    particle->curr_position = next_pos;
    particle->acceleration  = (vector3_t){ 0.0f, 0.0f, 0.0f };
}