#pragma once
#include <stdbool.h>
#include "vector3.h"

typedef struct {
    vector3_t position;
    vector3_t target;
    vector3_t world_up;

    // Basis vectors (updated every frame)
    vector3_t forward;
    vector3_t right;
    vector3_t up;

    // Spherical orbit coordinates (current & smooth goal)
    float yaw;
    float pitch;
    float distance;

    vector3_t target_goal;
    float yaw_goal;
    float pitch_goal;
    float distance_goal;

    float fov_rad;
    float aspect;
    float near_clip;
    float far_clip;

    float view_matrix[16];
    float proj_matrix[16];
    float view_proj_matrix[16];
} camera_t;

void camera_init(camera_t* cam, vector3_t target, float yaw, float pitch, float distance, float aspect);
void camera_set_orbit(camera_t* cam, vector3_t target, float yaw, float pitch, float distance, bool instant);
void camera_orbit(camera_t* cam, float delta_x_px, float delta_y_px);
void camera_pan(camera_t* cam, float delta_x_px, float delta_y_px);
void camera_zoom(camera_t* cam, float scroll_steps);
void camera_set_aspect(camera_t* cam, float aspect);
void camera_update(camera_t* cam, float dt);
void camera_update_matrix(camera_t* cam);

void camera_screen_to_ray(
    const camera_t* cam,
    float screen_x, float screen_y,
    float screen_w, float screen_h,
    vector3_t* out_origin,
    vector3_t* out_dir
);