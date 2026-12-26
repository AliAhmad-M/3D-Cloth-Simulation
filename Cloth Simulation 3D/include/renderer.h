#pragma once
#include <glad/glad.h>
#include <stdint.h>
#include <stdbool.h>

#include "vector3.h"
#include "camera.h"
#include "cloth.h"

#define SHADOW_MAP_SIZE 2048
#define LINE_BATCH_MAX_VERTS 32768

typedef enum {
    RENDER_MODE_CLOTH     = 0,
    RENDER_MODE_HYBRID    = 1,
    RENDER_MODE_WIREFRAME = 2
} render_mode_t;

typedef struct {
    float x, y, z;
    float nx, ny, nz;
    float strain;
} cloth_vertex_t;

typedef struct {
    float x, y, z;
    float r, g, b, a;
} line_vertex_t;

typedef struct {
    // Sky background gradient pass
    GLuint sky_program;
    GLuint empty_vao;
    GLint  u_sky_cam_fwd_loc;
    GLint  u_sky_cam_right_loc;
    GLint  u_sky_cam_up_loc;
    GLint  u_sky_aspect_loc;
    GLint  u_sky_light_dir_loc;

    // Directional shadow map pass (2048x2048 depth FBO)
    GLuint shadow_fbo;
    GLuint shadow_depth_tex;
    GLuint shadow_program;
    GLint  u_shadow_light_vp_loc;
    GLint  u_shadow_offset_loc;
    GLint  u_shadow_scale_loc;
    bool   shadow_fbo_ready;

    // Studio ground plane + anti-aliased grid + PCF shadow shader
    GLuint ground_program;
    GLuint ground_vao, ground_vbo;
    GLint  u_ground_vp_loc;
    GLint  u_ground_light_vp_loc;
    GLint  u_ground_light_dir_loc;
    GLint  u_ground_shadow_map_loc;
    GLint  u_ground_shadows_on_loc;
    GLint  u_ground_y_loc;

    // Lit sphere shader (high-res smooth mesh + PCF shadows)
    GLuint sphere_shader_program;
    GLint  u_sphere_vp_loc;
    GLint  u_sphere_light_vp_loc;
    GLint  u_sphere_offset_loc;
    GLint  u_sphere_scale_loc;
    GLint  u_sphere_color_loc;
    GLint  u_sphere_light_dir_loc;
    GLint  u_sphere_cam_pos_loc;
    GLint  u_sphere_shadow_map_loc;
    GLint  u_sphere_shadows_on_loc;
    GLint  u_sphere_unlit_loc;

    GLuint sphere_vao, sphere_vbo, sphere_ebo;
    int    sphere_index_count;

    // Batched indexed cloth mesh shader (plain light gray or stress heatmap)
    GLuint cloth_program;
    GLint  u_cloth_vp_loc;
    GLint  u_cloth_light_vp_loc;
    GLint  u_cloth_light_dir_loc;
    GLint  u_cloth_cam_pos_loc;
    GLint  u_cloth_heatmap_loc;
    GLint  u_cloth_shadow_map_loc;
    GLint  u_cloth_shadows_on_loc;

    GLuint cloth_vao, cloth_vbo, cloth_ebo;
    cloth_vertex_t* cloth_cpu_verts;
    unsigned int*   cloth_cpu_indices;
    int             cloth_active_index_count;

    // Batched line shader
    GLuint line_shader_program;
    GLint  u_line_view_proj_loc;
    GLuint line_vao, line_vbo;
    line_vertex_t line_cpu_verts[LINE_BATCH_MAX_VERTS];
    int           line_vert_count;

    // Lighting & visual toggles
    vector3_t light_dir;
    float     light_vp_matrix[16];
    bool      heatmap_enabled;
    bool      show_pins;
} renderer_t;

bool renderer_init(renderer_t* r);
void renderer_cleanup(renderer_t* r);

void renderer_upload_cloth_mesh(renderer_t* r, const cloth_sim_t* sim);

void renderer_render_scene(
    renderer_t* r,
    const cloth_sim_t* sim,
    const camera_t* cam,
    render_mode_t mode,
    int hovered_id,
    int grabbed_id,
    int fb_width,
    int fb_height
);