#include <stdio.h>
#include <math.h>

#include "constraint.h"

constraint_t cloth_constraint_add(particle_t* a, particle_t* b, constraint_type_t type, float stiffness) {
    if (!a || !b) {
        fprintf(stderr, "Failed to add constraint, particle is NULL\n");
        return (constraint_t){ NULL, NULL, -1.0f, 0.0f, type, false };
    }

    float initial_dist = vector3_dist(a->curr_position, b->curr_position);
    return (constraint_t){ a, b, initial_dist, stiffness, type, true };
}

void cloth_constraint_resolve(constraint_t* c, float global_stiffness) {
    if (!c->is_active) return;

    bool fix_a = particle_is_immovable(c->a);
    bool fix_b = particle_is_immovable(c->b);
    if (fix_a && fix_b) return;

    vector3_t delta = vector3_sub(c->b->curr_position, c->a->curr_position);
    float curr_dist = vector3_len(delta);
    if (curr_dist < 0.00001f) return;

    float k = c->stiffness * global_stiffness;
    if (k > 1.0f) k = 1.0f;
    if (k < 0.01f) k = 0.01f;

    float diff = ((curr_dist - c->initial_dist) / curr_dist) * k;
    vector3_t correction = vector3_mul(delta, diff);

    if (fix_a) {
        c->b->curr_position = vector3_sub(c->b->curr_position, correction);
    } else if (fix_b) {
        c->a->curr_position = vector3_add(c->a->curr_position, correction);
    } else {
        vector3_t half_corr = vector3_mul(correction, 0.5f);
        c->a->curr_position = vector3_add(c->a->curr_position, half_corr);
        c->b->curr_position = vector3_sub(c->b->curr_position, half_corr);
    }
}

float cloth_constraint_strain(const constraint_t* c) {
    if (!c->is_active || c->initial_dist <= 0.00001f) return 0.0f;
    float curr_dist = vector3_dist(c->a->curr_position, c->b->curr_position);
    float ratio = (curr_dist - c->initial_dist) / c->initial_dist;
    return ratio > 0.0f ? ratio : 0.0f;
}