#pragma once
#include <stdbool.h>
#include "particle.h"
#include "constraint.h"

#define CLOTH_MIN_RES 12
#define CLOTH_MAX_RES 56

typedef enum {
    SCENE_SPHERE_DRAPE    = 0,
    SCENE_HANGING_CURTAIN = 1,
    SCENE_HAMMOCK         = 2,
    SCENE_COUNT           = 3
} scene_preset_t;

typedef struct {
    int grid_w;
    int grid_h;
    int num_particles;
    int num_constraints;

    float cloth_width;
    float cloth_height;

    particle_t*   particles;
    constraint_t* constraints;

    // Obstacle sphere
    particle_t sphere;
    bool sphere_enabled;
    bool sphere_dynamic;

    // Solver & environment settings
    scene_preset_t preset;
    float gravity;          // m/s^2 (negative = downward)
    float air_damping;      // drag coefficient (1/s)
    float stiffness;        // [0.1 .. 1.0]
    float bend_stiffness;   // [0.0 .. 1.0]
    int   substeps;         // physics substeps per frame
    int   solver_iters;     // constraint iterations per substep

    float ground_y;
    float ground_friction;
} cloth_sim_t;

bool cloth_sim_init(cloth_sim_t* sim, int resolution, scene_preset_t preset);
void cloth_sim_cleanup(cloth_sim_t* sim);

bool cloth_sim_rebuild(cloth_sim_t* sim, int resolution, scene_preset_t preset, bool apply_preset_defaults);
void cloth_sim_reset(cloth_sim_t* sim);
void cloth_sim_step(cloth_sim_t* sim, float dt);
void cloth_sim_compute_normals_and_strain(cloth_sim_t* sim);

// Interactive raycast picking
// Returns >= 0 for cloth particle index, -2 for sphere obstacle, -1 for miss
int cloth_sim_pick(
    const cloth_sim_t* sim,
    vector3_t ray_origin,
    vector3_t ray_dir,
    float max_pick_radius,
    float* out_hit_dist
);

const char* cloth_preset_name(scene_preset_t preset);
