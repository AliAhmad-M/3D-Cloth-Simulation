#pragma once
#include <glad/glad.h>
#include <stdint.h>
#include <stdbool.h>
#include "microui.h"

#define UI_MAX_VERTS 16384
#define UI_MAX_INDICES (UI_MAX_VERTS * 6 / 4)

typedef struct {
    float   x, y, u, v;
    uint8_t r, g, b, a;
} ui_vertex_t;

typedef struct {
    GLuint shader_program;
    GLint  u_proj_loc;
    GLint  u_tex_loc;

    GLuint vao, vbo, ebo;
    GLuint atlas_texture;

    ui_vertex_t  vbuf[UI_MAX_VERTS];
    unsigned int ibuf[UI_MAX_INDICES];
    int          vcount;
    int          icount;

    int screen_width;
    int screen_height;
    int fb_width;
    int fb_height;
} ui_renderer_t;

void ui_renderer_init(ui_renderer_t* r, int screen_width, int screen_height, int fb_width, int fb_height);
void ui_renderer_cleanup(ui_renderer_t* r);
void ui_renderer_resize(ui_renderer_t* r, int screen_width, int screen_height, int fb_width, int fb_height);
void ui_renderer_draw(ui_renderer_t* r, mu_Context* ctx);

// Proportional font metrics & custom studio theme for MicroUI
void ui_apply_studio_theme(mu_Context* ctx);
int  ui_choice_button(mu_Context* ctx, const char* label, bool active);