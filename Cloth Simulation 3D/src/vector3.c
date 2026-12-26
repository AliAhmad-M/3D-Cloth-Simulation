#include <math.h>
#include <string.h>

#include "vector3.h"

static const float EPSILON = 0.000001f;

vector3_t vector3_add(vector3_t a, vector3_t b) {
    return (vector3_t){ a.x + b.x, a.y + b.y, a.z + b.z };
}

vector3_t vector3_sub(vector3_t a, vector3_t b) {
    return (vector3_t){ a.x - b.x, a.y - b.y, a.z - b.z };
}

vector3_t vector3_mul(vector3_t a, float s) {
    return (vector3_t){ a.x * s, a.y * s, a.z * s };
}

vector3_t vector3_div(vector3_t a, float s) {
    if (fabsf(s) < EPSILON) return (vector3_t){ 0.0f, 0.0f, 0.0f };
    float inv = 1.0f / s;
    return (vector3_t){ a.x * inv, a.y * inv, a.z * inv };
}

vector3_t vector3_neg(vector3_t a) {
    return (vector3_t){ -a.x, -a.y, -a.z };
}

vector3_t vector3_norm(vector3_t a) {
    float len_sq = vector3_len_sq(a);
    if (len_sq < EPSILON * EPSILON) {
        return (vector3_t){ 0.0f, 0.0f, 0.0f };
    }
    return vector3_mul(a, 1.0f / sqrtf(len_sq));
}

vector3_t vector3_cross(vector3_t a, vector3_t b) {
    return (vector3_t){
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    };
}

vector3_t vector3_lerp(vector3_t a, vector3_t b, float t) {
    return (vector3_t){
        a.x + (b.x - a.x) * t,
        a.y + (b.y - a.y) * t,
        a.z + (b.z - a.z) * t
    };
}

vector3_t vector3_clamp_len(vector3_t a, float max_len) {
    float len_sq = vector3_len_sq(a);
    if (len_sq > max_len * max_len && len_sq > EPSILON * EPSILON) {
        return vector3_mul(a, max_len / sqrtf(len_sq));
    }
    return a;
}

float vector3_dot(vector3_t a, vector3_t b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

float vector3_len_sq(vector3_t a) {
    return vector3_dot(a, a);
}

float vector3_len(vector3_t a) {
    return sqrtf(vector3_len_sq(a));
}

float vector3_dist_sq(vector3_t a, vector3_t b) {
    return vector3_len_sq(vector3_sub(a, b));
}

float vector3_dist(vector3_t a, vector3_t b) {
    return sqrtf(vector3_dist_sq(a, b));
}

bool vector3_equals(vector3_t a, vector3_t b, float epsilon) {
    return fabsf(a.x - b.x) <= epsilon &&
           fabsf(a.y - b.y) <= epsilon &&
           fabsf(a.z - b.z) <= epsilon;
}

bool vector3_is_zero(vector3_t a) {
    return vector3_len_sq(a) < (EPSILON * EPSILON);
}

void mat4_identity(float* out) {
    memset(out, 0, 16 * sizeof(float));
    out[0] = 1.0f;
    out[5] = 1.0f;
    out[10] = 1.0f;
    out[15] = 1.0f;
}

void mat4_perspective(float* out, float fov_rad, float aspect, float near_val, float far_val) {
    float tan_half_fov = tanf(fov_rad * 0.5f);
    if (aspect < 0.01f) aspect = 0.01f;
    memset(out, 0, 16 * sizeof(float));
    out[0]  = 1.0f / (aspect * tan_half_fov);
    out[5]  = 1.0f / tan_half_fov;
    out[10] = -(far_val + near_val) / (far_val - near_val);
    out[11] = -1.0f;
    out[14] = -(2.0f * far_val * near_val) / (far_val - near_val);
}

void mat4_ortho(float* out, float left, float right, float bottom, float top, float near_val, float far_val) {
    memset(out, 0, 16 * sizeof(float));
    out[0]  =  2.0f / (right - left);
    out[5]  =  2.0f / (top - bottom);
    out[10] = -2.0f / (far_val - near_val);
    out[12] = -(right + left) / (right - left);
    out[13] = -(top + bottom) / (top - bottom);
    out[14] = -(far_val + near_val) / (far_val - near_val);
    out[15] =  1.0f;
}

void mat4_look_at(float* out, vector3_t eye, vector3_t center, vector3_t up) {
    vector3_t f = vector3_norm(vector3_sub(center, eye));
    vector3_t s = vector3_norm(vector3_cross(f, up));
    if (vector3_is_zero(s)) {
        s = (vector3_t){ 1.0f, 0.0f, 0.0f };
    }
    vector3_t u = vector3_cross(s, f);

    out[0] = s.x;   out[4] = s.y;   out[8]  = s.z;   out[12] = -vector3_dot(s, eye);
    out[1] = u.x;   out[5] = u.y;   out[9]  = u.z;   out[13] = -vector3_dot(u, eye);
    out[2] = -f.x;  out[6] = -f.y;  out[10] = -f.z;  out[14] =  vector3_dot(f, eye);
    out[3] = 0.0f;  out[7] = 0.0f;  out[11] = 0.0f;  out[15] =  1.0f;
}

void mat4_multiply(float* out, const float* a, const float* b) {
    float tmp[16];
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k) {
                sum += a[k * 4 + r] * b[c * 4 + k];
            }
            tmp[c * 4 + r] = sum;
        }
    }
    memcpy(out, tmp, sizeof(tmp));
}