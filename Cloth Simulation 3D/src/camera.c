#include <math.h>
#include "camera.h"

static const float CAM_PI = 3.14159265359f;
static const float PITCH_MIN = -1.48f; // ~ -85 deg
static const float PITCH_MAX =  1.48f; // ~ +85 deg
static const float DIST_MIN  =  0.45f;
static const float DIST_MAX  = 12.0f;

static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

void camera_init(camera_t* cam, vector3_t target, float yaw, float pitch, float distance, float aspect) {
    cam->world_up  = (vector3_t){ 0.0f, 1.0f, 0.0f };
    cam->fov_rad   = 45.0f * (CAM_PI / 180.0f);
    cam->aspect    = aspect > 0.01f ? aspect : 1.0f;
    cam->near_clip = 0.05f;
    cam->far_clip  = 60.0f;

    camera_set_orbit(cam, target, yaw, pitch, distance, true);
}

void camera_set_orbit(camera_t* cam, vector3_t target, float yaw, float pitch, float distance, bool instant) {
    pitch    = clampf(pitch, PITCH_MIN, PITCH_MAX);
    distance = clampf(distance, DIST_MIN, DIST_MAX);

    cam->target_goal   = target;
    cam->yaw_goal      = yaw;
    cam->pitch_goal    = pitch;
    cam->distance_goal = distance;

    if (instant) {
        cam->target   = target;
        cam->yaw      = yaw;
        cam->pitch    = pitch;
        cam->distance = distance;
    }

    camera_update_matrix(cam);
}

void camera_orbit(camera_t* cam, float delta_x_px, float delta_y_px) {
    const float sensitivity = 0.0065f;
    cam->yaw_goal   += delta_x_px * sensitivity;
    cam->pitch_goal  = clampf(cam->pitch_goal + delta_y_px * sensitivity, PITCH_MIN, PITCH_MAX);
}

void camera_pan(camera_t* cam, float delta_x_px, float delta_y_px) {
    float scale = cam->distance_goal * 0.0014f;
    vector3_t offset = vector3_add(
        vector3_mul(cam->right, -delta_x_px * scale),
        vector3_mul(cam->up,     delta_y_px * scale)
    );
    cam->target_goal = vector3_add(cam->target_goal, offset);
    cam->target_goal.y = clampf(cam->target_goal.y, -1.5f, 3.5f);
}

void camera_zoom(camera_t* cam, float scroll_steps) {
    float factor = powf(0.88f, scroll_steps);
    cam->distance_goal = clampf(cam->distance_goal * factor, DIST_MIN, DIST_MAX);
}

void camera_set_aspect(camera_t* cam, float aspect) {
    if (aspect > 0.01f) {
        cam->aspect = aspect;
    }
}

void camera_update(camera_t* cam, float dt) {
    // Exponential smoothing for responsive yet silky-smooth camera motion
    float alpha = 1.0f - expf(-18.0f * (dt > 0.1f ? 0.1f : dt));
    cam->yaw      += (cam->yaw_goal      - cam->yaw)      * alpha;
    cam->pitch    += (cam->pitch_goal    - cam->pitch)    * alpha;
    cam->distance += (cam->distance_goal - cam->distance) * alpha;
    cam->target    = vector3_lerp(cam->target, cam->target_goal, alpha);

    camera_update_matrix(cam);
}

void camera_update_matrix(camera_t* cam) {
    float cos_pitch = cosf(cam->pitch);
    vector3_t offset = {
        cam->distance * cos_pitch * cosf(cam->yaw),
        cam->distance * sinf(cam->pitch),
        cam->distance * cos_pitch * sinf(cam->yaw)
    };
    cam->position = vector3_add(cam->target, offset);

    cam->forward = vector3_norm(vector3_sub(cam->target, cam->position));
    cam->right   = vector3_norm(vector3_cross(cam->forward, cam->world_up));
    if (vector3_is_zero(cam->right)) {
        cam->right = (vector3_t){ 1.0f, 0.0f, 0.0f };
    }
    cam->up = vector3_cross(cam->right, cam->forward);

    mat4_perspective(cam->proj_matrix, cam->fov_rad, cam->aspect, cam->near_clip, cam->far_clip);
    mat4_look_at(cam->view_matrix, cam->position, cam->target, cam->world_up);
    mat4_multiply(cam->view_proj_matrix, cam->proj_matrix, cam->view_matrix);
}

void camera_screen_to_ray(
    const camera_t* cam,
    float screen_x, float screen_y,
    float screen_w, float screen_h,
    vector3_t* out_origin,
    vector3_t* out_dir) {

    if (screen_w < 1.0f) screen_w = 1.0f;
    if (screen_h < 1.0f) screen_h = 1.0f;

    float ndc_x = (2.0f * screen_x / screen_w) - 1.0f;
    float ndc_y = 1.0f - (2.0f * screen_y / screen_h);
    float tan_half = tanf(cam->fov_rad * 0.5f);

    vector3_t dir = cam->forward;
    dir = vector3_add(dir, vector3_mul(cam->right, ndc_x * cam->aspect * tan_half));
    dir = vector3_add(dir, vector3_mul(cam->up,    ndc_y * tan_half));

    *out_origin = cam->position;
    *out_dir    = vector3_norm(dir);
}