#pragma once
#include <stdbool.h>

typedef struct {
    float x;
    float y;
    float z;
} vector3_t;

vector3_t vector3_add(vector3_t a, vector3_t b);
vector3_t vector3_sub(vector3_t a, vector3_t b);
vector3_t vector3_mul(vector3_t a, float s);
vector3_t vector3_div(vector3_t a, float s);
vector3_t vector3_neg(vector3_t a);
vector3_t vector3_norm(vector3_t a);
vector3_t vector3_cross(vector3_t a, vector3_t b);
vector3_t vector3_lerp(vector3_t a, vector3_t b, float t);
vector3_t vector3_clamp_len(vector3_t a, float max_len);

float vector3_dist_sq(vector3_t a, vector3_t b);
float vector3_dist(vector3_t a, vector3_t b);
float vector3_len_sq(vector3_t a);
float vector3_len(vector3_t a);
float vector3_dot(vector3_t a, vector3_t b);

bool vector3_equals(vector3_t a, vector3_t b, float epsilon);
bool vector3_is_zero(vector3_t a);

// Column-major 4x4 matrix utilities (OpenGL convention)
void mat4_identity(float* out);
void mat4_perspective(float* out, float fov_rad, float aspect, float near_val, float far_val);
void mat4_ortho(float* out, float left, float right, float bottom, float top, float near_val, float far_val);
void mat4_look_at(float* out, vector3_t eye, vector3_t center, vector3_t up);
void mat4_multiply(float* out, const float* a, const float* b);