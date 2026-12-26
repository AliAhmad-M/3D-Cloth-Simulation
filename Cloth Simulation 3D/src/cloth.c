#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "cloth.h"

static int clampi(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

const char* cloth_preset_name(scene_preset_t preset) {
    switch (preset) {
    case SCENE_SPHERE_DRAPE:    return "Sphere Drape";
    case SCENE_HANGING_CURTAIN: return "Hanging Curtain";
    case SCENE_HAMMOCK:         return "4-Corner Hammock";
    default:                    return "Custom";
    }
}

static int max_constraints_for_grid(int w, int h) {
    int structural = (w - 1) * h + w * (h - 1);
    int shear      = 2 * (w - 1) * (h - 1);
    int bending    = (w > 2 ? (w - 2) * h : 0) + (h > 2 ? w * (h - 2) : 0);
    return structural + shear + bending;
}

static void apply_preset_parameters(cloth_sim_t* sim, scene_preset_t preset) {
    sim->preset          = preset;
    sim->gravity         = -5.2f;
    sim->air_damping     = 0.75f;
    sim->stiffness       = 0.95f;
    sim->bend_stiffness  = 0.38f;
    sim->substeps        = 4;
    sim->solver_iters    = 6;
    sim->ground_y        = 0.0f;
    sim->ground_friction = 0.35f;

    switch (preset) {
    case SCENE_SPHERE_DRAPE:
        sim->cloth_width    = 1.28f;
        sim->cloth_height   = 1.28f;
        sim->sphere_enabled = true;
        sim->sphere_dynamic = false;
        break;

    case SCENE_HANGING_CURTAIN:
        sim->cloth_width    = 1.36f;
        sim->cloth_height   = 1.22f;
        sim->sphere_enabled = false;
        sim->sphere_dynamic = false;
        sim->bend_stiffness = 0.28f;
        break;

    case SCENE_HAMMOCK:
        sim->cloth_width    = 1.36f;
        sim->cloth_height   = 1.36f;
        sim->sphere_enabled = true;
        sim->sphere_dynamic = true;
        sim->stiffness      = 1.0f;
        break;

    default:
        break;
    }
}

static void populate_scene_geometry(cloth_sim_t* sim) {
    int w = sim->grid_w;
    int h = sim->grid_h;
    float dx = sim->cloth_width  / (float)(w - 1);
    float dz = sim->cloth_height / (float)(h - 1);

    // Total cloth mass = 1.0 kg -> resolution-independent particle mass
    float inv_particle_mass = (float)(w * h);
    float particle_radius   = (dx < dz ? dx : dz) * 0.34f;
    if (particle_radius < 0.006f) particle_radius = 0.006f;
    if (particle_radius > 0.018f) particle_radius = 0.018f;

    for (int z = 0; z < h; ++z) {
        for (int x = 0; x < w; ++x) {
            int idx = z * w + x;
            particle_t* p = &sim->particles[idx];
            particle_create(p);

            p->u        = (float)x / (float)(w - 1);
            p->v        = (float)z / (float)(h - 1);
            p->radius   = particle_radius;
            p->inv_mass = inv_particle_mass;

            vector3_t pos = { 0.0f, 0.0f, 0.0f };

            if (sim->preset == SCENE_SPHERE_DRAPE) {
                float sx = -sim->cloth_width  * 0.5f + x * dx;
                float sz = -sim->cloth_height * 0.5f + z * dz;
                float wave = 0.006f * sinf(p->u * 6.283f + 0.5f) * cosf(p->v * 6.283f);
                pos = (vector3_t){ sx + 0.015f, 0.88f + wave, sz - 0.01f };
            } else if (sim->preset == SCENE_HANGING_CURTAIN) {
                float sx = -sim->cloth_width * 0.5f + x * dx;
                float sy = 1.30f - z * dz;
                float pleat = 0.025f * sinf(p->u * 3.14159f * 4.0f);
                pos = (vector3_t){ sx, sy, pleat };

                if (z == 0) {
                    int hooks = 4;
                    for (int hk = 0; hk <= hooks; ++hk) {
                        int pin_x = (hk * (w - 1) + hooks / 2) / hooks;
                        if (x == pin_x) {
                            p->is_fixed = true;
                        }
                    }
                }
            } else if (sim->preset == SCENE_HAMMOCK) {
                float sx = -sim->cloth_width  * 0.5f + x * dx;
                float sz = -sim->cloth_height * 0.5f + z * dz;
                pos = (vector3_t){ sx, 0.72f, sz };

                bool left_corner  = (x <= 1);
                bool right_corner = (x >= w - 2);
                bool top_corner   = (z <= 1);
                bool bot_corner   = (z >= h - 2);
                if ((left_corner || right_corner) && (top_corner || bot_corner)) {
                    p->is_fixed = true;
                }
            }

            p->curr_position = pos;
            p->prev_position = pos;
        }
    }

    // Configure obstacle sphere
    particle_create(&sim->sphere);
    sim->sphere.color_r = 46;
    sim->sphere.color_g = 168;
    sim->sphere.color_b = 235;

    if (sim->preset == SCENE_HAMMOCK) {
        sim->sphere.radius        = 0.21f;
        sim->sphere.curr_position = (vector3_t){ 0.0f, 1.12f, 0.0f };
        sim->sphere.prev_position = sim->sphere.curr_position;
        sim->sphere.is_fixed      = !sim->sphere_dynamic;
        sim->sphere.inv_mass      = 1.0f / 1.15f;
    } else {
        sim->sphere.radius        = 0.26f;
        sim->sphere.curr_position = (vector3_t){ 0.0f, 0.34f, 0.0f };
        sim->sphere.prev_position = sim->sphere.curr_position;
        sim->sphere.is_fixed      = !sim->sphere_dynamic;
        sim->sphere.inv_mass      = 1.0f / 1.30f;
    }

    int c_count = 0;

    // 1. Structural constraints
    for (int z = 0; z < h; ++z) {
        for (int x = 0; x < w; ++x) {
            int idx = z * w + x;
            if (x < w - 1) {
                sim->constraints[c_count++] = cloth_constraint_add(
                    &sim->particles[idx], &sim->particles[idx + 1],
                    CONSTRAINT_STRUCTURAL, 1.0f
                );
            }
            if (z < h - 1) {
                sim->constraints[c_count++] = cloth_constraint_add(
                    &sim->particles[idx], &sim->particles[idx + w],
                    CONSTRAINT_STRUCTURAL, 1.0f
                );
            }
        }
    }

    // 2. Shear constraints
    for (int z = 0; z < h - 1; ++z) {
        for (int x = 0; x < w - 1; ++x) {
            int idx = z * w + x;
            sim->constraints[c_count++] = cloth_constraint_add(
                &sim->particles[idx], &sim->particles[idx + w + 1],
                CONSTRAINT_SHEAR, 0.85f
            );
            sim->constraints[c_count++] = cloth_constraint_add(
                &sim->particles[idx + 1], &sim->particles[idx + w],
                CONSTRAINT_SHEAR, 0.85f
            );
        }
    }

    // 3. Bending constraints (2-hop neighbors)
    for (int z = 0; z < h; ++z) {
        for (int x = 0; x < w; ++x) {
            int idx = z * w + x;
            if (x < w - 2) {
                sim->constraints[c_count++] = cloth_constraint_add(
                    &sim->particles[idx], &sim->particles[idx + 2],
                    CONSTRAINT_BENDING, sim->bend_stiffness
                );
            }
            if (z < h - 2) {
                sim->constraints[c_count++] = cloth_constraint_add(
                    &sim->particles[idx], &sim->particles[idx + 2 * w],
                    CONSTRAINT_BENDING, sim->bend_stiffness
                );
            }
        }
    }

    sim->num_constraints = c_count;
    cloth_sim_compute_normals_and_strain(sim);
}

bool cloth_sim_init(cloth_sim_t* sim, int resolution, scene_preset_t preset) {
    memset(sim, 0, sizeof(*sim));
    return cloth_sim_rebuild(sim, resolution, preset, true);
}

void cloth_sim_cleanup(cloth_sim_t* sim) {
    if (!sim) return;
    free(sim->particles);
    free(sim->constraints);
    sim->particles       = NULL;
    sim->constraints     = NULL;
    sim->num_particles   = 0;
    sim->num_constraints = 0;
}

bool cloth_sim_rebuild(cloth_sim_t* sim, int resolution, scene_preset_t preset, bool apply_preset_defaults) {
    resolution = clampi(resolution, CLOTH_MIN_RES, CLOTH_MAX_RES);

    if (apply_preset_defaults) {
        apply_preset_parameters(sim, preset);
    } else {
        sim->preset = preset;
    }

    int w = resolution;
    int h = resolution;
    int num_p = w * h;
    int max_c = max_constraints_for_grid(w, h);

    particle_t* new_p   = (particle_t*)malloc(sizeof(particle_t) * num_p);
    constraint_t* new_c = (constraint_t*)malloc(sizeof(constraint_t) * max_c);
    if (!new_p || !new_c) {
        free(new_p);
        free(new_c);
        return false;
    }

    free(sim->particles);
    free(sim->constraints);

    sim->grid_w        = w;
    sim->grid_h        = h;
    sim->num_particles = num_p;
    sim->particles     = new_p;
    sim->constraints   = new_c;

    populate_scene_geometry(sim);
    return true;
}

void cloth_sim_reset(cloth_sim_t* sim) {
    if (!sim || !sim->particles) return;
    populate_scene_geometry(sim);
}

void cloth_sim_step(cloth_sim_t* sim, float dt) {
    if (!sim || !sim->particles || dt <= 0.0f) return;

    int substeps = clampi(sim->substeps, 1, 12);
    int iters    = clampi(sim->solver_iters, 1, 20);
    float sub_dt = dt / (float)substeps;

    sim->sphere.is_fixed = !sim->sphere_dynamic;
    vector3_t grav_vec   = { 0.0f, sim->gravity, 0.0f };

    for (int sub = 0; sub < substeps; ++sub) {
        // 1. Accumulate gravity
        for (int i = 0; i < sim->num_particles; ++i) {
            particle_add_acceleration(&sim->particles[i], grav_vec);
        }
        if (sim->sphere_enabled && sim->sphere_dynamic) {
            particle_add_acceleration(&sim->sphere, grav_vec);
        }

        // 2. Verlet position integration
        for (int i = 0; i < sim->num_particles; ++i) {
            particle_verlet_step(&sim->particles[i], sub_dt, sim->air_damping);
        }
        if (sim->sphere_enabled && sim->sphere_dynamic) {
            particle_verlet_step(&sim->sphere, sub_dt, 0.35f);
        }

        // Sync bending constraint stiffness to live UI slider
        for (int i = 0; i < sim->num_constraints; ++i) {
            if (sim->constraints[i].type == CONSTRAINT_BENDING) {
                sim->constraints[i].stiffness = sim->bend_stiffness;
            }
        }

        // 3. Iterative constraint & collision projection
        for (int iter = 0; iter < iters; ++iter) {
            for (int i = 0; i < sim->num_constraints; ++i) {
                cloth_constraint_resolve(&sim->constraints[i], sim->stiffness);
            }

            // Sphere-cloth collision
            if (sim->sphere_enabled) {
                bool sphere_immovable = particle_is_immovable(&sim->sphere);
                float w_s = sphere_immovable ? 0.0f : sim->sphere.inv_mass;

                for (int i = 0; i < sim->num_particles; ++i) {
                    particle_t* p = &sim->particles[i];
                    bool p_immovable = particle_is_immovable(p);
                    if (p_immovable && sphere_immovable) continue;

                    vector3_t delta = vector3_sub(p->curr_position, sim->sphere.curr_position);
                    float dist_sq   = vector3_dot(delta, delta);
                    float min_dist  = p->radius + sim->sphere.radius;

                    if (dist_sq < min_dist * min_dist && dist_sq > 0.0000001f) {
                        float dist    = sqrtf(dist_sq);
                        float overlap = min_dist - dist;
                        vector3_t n   = vector3_mul(delta, 1.0f / dist);

                        float w_p   = p_immovable ? 0.0f : p->inv_mass;
                        float w_sum = w_p + w_s;
                        if (w_sum <= 0.0f) continue;

                        if (!p_immovable) {
                            p->curr_position = vector3_add(p->curr_position, vector3_mul(n, overlap * (w_p / w_sum)));
                            vector3_t vel = vector3_sub(p->curr_position, p->prev_position);
                            vector3_t tang = vector3_sub(vel, vector3_mul(n, vector3_dot(vel, n)));
                            p->prev_position = vector3_add(p->prev_position, vector3_mul(tang, 0.08f));
                        }
                        if (!sphere_immovable) {
                            sim->sphere.curr_position = vector3_sub(
                                sim->sphere.curr_position,
                                vector3_mul(n, overlap * (w_s / w_sum))
                            );
                        }
                    }
                }

                // Ground collision for dynamic sphere
                if (!sphere_immovable) {
                    float min_y = sim->ground_y + sim->sphere.radius;
                    if (sim->sphere.curr_position.y < min_y) {
                        sim->sphere.curr_position.y = min_y;
                        vector3_t vel = vector3_sub(sim->sphere.curr_position, sim->sphere.prev_position);
                        sim->sphere.prev_position.x += vel.x * 0.04f;
                        sim->sphere.prev_position.z += vel.z * 0.04f;
                        if (vel.y < 0.0f) {
                            sim->sphere.prev_position.y = sim->sphere.curr_position.y + vel.y * 0.25f;
                        }
                    }
                }
            }

            // Ground plane collision for cloth particles (always active)
            float fric = sim->ground_friction * 0.15f;
            for (int i = 0; i < sim->num_particles; ++i) {
                particle_t* p = &sim->particles[i];
                if (particle_is_immovable(p)) continue;

                float floor_h = sim->ground_y + p->radius * 0.65f;
                if (p->curr_position.y < floor_h) {
                    p->curr_position.y = floor_h;
                    vector3_t vel = vector3_sub(p->curr_position, p->prev_position);
                    p->prev_position.x += vel.x * fric;
                    p->prev_position.z += vel.z * fric;
                    if (vel.y < 0.0f) {
                        p->prev_position.y = p->curr_position.y;
                    }
                }
            }
        }
    }

    cloth_sim_compute_normals_and_strain(sim);
}

void cloth_sim_compute_normals_and_strain(cloth_sim_t* sim) {
    if (!sim || !sim->particles) return;

    for (int i = 0; i < sim->num_particles; ++i) {
        sim->particles[i].normal = (vector3_t){ 0.0f, 0.0f, 0.0f };
        sim->particles[i].strain = 0.0f;
    }

    int w = sim->grid_w;
    int h = sim->grid_h;

    for (int z = 0; z < h - 1; ++z) {
        for (int x = 0; x < w - 1; ++x) {
            particle_t* p00 = &sim->particles[z * w + x];
            particle_t* p10 = &sim->particles[z * w + x + 1];
            particle_t* p11 = &sim->particles[(z + 1) * w + x + 1];
            particle_t* p01 = &sim->particles[(z + 1) * w + x];

            // Triangle A: (p00, p01, p11)
            vector3_t e1 = vector3_sub(p01->curr_position, p00->curr_position);
            vector3_t e2 = vector3_sub(p11->curr_position, p00->curr_position);
            vector3_t fn = vector3_cross(e1, e2);
            p00->normal = vector3_add(p00->normal, fn);
            p01->normal = vector3_add(p01->normal, fn);
            p11->normal = vector3_add(p11->normal, fn);

            // Triangle B: (p00, p11, p10)
            e1 = vector3_sub(p11->curr_position, p00->curr_position);
            e2 = vector3_sub(p10->curr_position, p00->curr_position);
            fn = vector3_cross(e1, e2);
            p00->normal = vector3_add(p00->normal, fn);
            p11->normal = vector3_add(p11->normal, fn);
            p10->normal = vector3_add(p10->normal, fn);
        }
    }

    for (int i = 0; i < sim->num_particles; ++i) {
        vector3_t n = vector3_norm(sim->particles[i].normal);
        if (vector3_is_zero(n)) n = (vector3_t){ 0.0f, 1.0f, 0.0f };
        sim->particles[i].normal = n;
    }

    for (int i = 0; i < sim->num_constraints; ++i) {
        const constraint_t* c = &sim->constraints[i];
        if (!c->is_active || c->type == CONSTRAINT_BENDING) continue;
        float s = cloth_constraint_strain(c);
        if (s > c->a->strain) c->a->strain = s;
        if (s > c->b->strain) c->b->strain = s;
    }
}

int cloth_sim_pick(
    const cloth_sim_t* sim,
    vector3_t ray_origin,
    vector3_t ray_dir,
    float max_pick_radius,
    float* out_hit_dist) {

    int best_id      = -1;
    float best_score = 1e30f;
    float best_t     = 1e30f;

    for (int i = 0; i < sim->num_particles; ++i) {
        vector3_t to_p = vector3_sub(sim->particles[i].curr_position, ray_origin);
        float t = vector3_dot(to_p, ray_dir);
        if (t <= 0.05f) continue;

        vector3_t closest = vector3_add(ray_origin, vector3_mul(ray_dir, t));
        float perp_sq = vector3_dist_sq(closest, sim->particles[i].curr_position);
        if (perp_sq <= max_pick_radius * max_pick_radius) {
            float score = sqrtf(perp_sq) + t * 0.015f;
            if (score < best_score) {
                best_score = score;
                best_t     = t;
                best_id    = i;
            }
        }
    }

    if (sim->sphere_enabled) {
        vector3_t oc = vector3_sub(ray_origin, sim->sphere.curr_position);
        float b = vector3_dot(oc, ray_dir);
        float c = vector3_dot(oc, oc) - sim->sphere.radius * sim->sphere.radius;
        float disc = b * b - c;
        if (disc >= 0.0f) {
            float t_sphere = -b - sqrtf(disc);
            if (t_sphere > 0.05f && (best_id == -1 || t_sphere < best_t - 0.03f)) {
                best_id = -2;
                best_t  = t_sphere;
            }
        }
    }

    if (out_hit_dist && best_id != -1) {
        *out_hit_dist = best_t;
    }
    return best_id;
}
