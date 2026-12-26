#pragma once

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <stdbool.h>

#include "microui.h"
#include "cloth.h"
#include "renderer.h"
#include "camera.h"
#include "ui.h"

typedef enum {
    TOOL_GRAB = 0,
    TOOL_PIN  = 1
} interact_tool_t;

typedef struct {
    GLFWwindow* window;
    int win_width;
    int win_height;
    int fb_width;
    int fb_height;

    renderer_t*    renderer;
    camera_t*      camera;
    cloth_sim_t    cloth;
    mu_Context*    mu_ctx;
    ui_renderer_t* ui_renderer;

    // Simulation & UI controls
    render_mode_t   render_mode;
    interact_tool_t active_tool;
    int             target_resolution;

    bool is_running;
    bool is_paused;
    bool step_once;
    bool show_ui;
    bool show_help_hud;

    // 3D viewport mouse interaction state
    double    mouse_x;
    double    mouse_y;
    double    prev_mouse_x;
    double    prev_mouse_y;
    bool      is_orbiting;
    bool      is_panning;
    int       hovered_id;   // >= 0: cloth particle, -2: sphere, -1: none
    int       grabbed_id;   // >= 0: cloth particle, -2: sphere, -1: none
    vector3_t grab_plane_pt;
    vector3_t grab_offset;
    vector3_t grab_target_pos;

    // Telemetry
    float fps_display;
    float frame_ms_display;
} engine_t;

bool engine_init(engine_t* engine, int width, int height, const char* title);
void engine_run(engine_t* engine);
void engine_cleanup(engine_t* engine);