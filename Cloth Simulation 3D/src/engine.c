#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "engine.h"

static int mu_button_map(int glfw_button) {
    switch (glfw_button) {
    case GLFW_MOUSE_BUTTON_LEFT:   return MU_MOUSE_LEFT;
    case GLFW_MOUSE_BUTTON_RIGHT:  return MU_MOUSE_RIGHT;
    case GLFW_MOUSE_BUTTON_MIDDLE: return MU_MOUSE_MIDDLE;
    default: return 0;
    }
}

static bool ui_wants_mouse(const engine_t* engine) {
    if (!engine->show_ui || !engine->mu_ctx) return false;
    return engine->mu_ctx->hover_root != NULL ||
           engine->mu_ctx->next_hover_root != NULL ||
           engine->mu_ctx->focus != 0;
}

static void apply_camera_preset_for_scene(engine_t* engine, scene_preset_t preset, bool instant) {
    switch (preset) {
    case SCENE_SPHERE_DRAPE:
        camera_set_orbit(engine->camera, (vector3_t){ 0.0f, 0.36f, 0.0f }, 0.92f, 0.44f, 2.35f, instant);
        break;
    case SCENE_HANGING_CURTAIN:
        camera_set_orbit(engine->camera, (vector3_t){ 0.0f, 0.68f, 0.0f }, 1.25f, 0.16f, 2.45f, instant);
        break;
    case SCENE_HAMMOCK:
        camera_set_orbit(engine->camera, (vector3_t){ 0.0f, 0.56f, 0.0f }, 0.82f, 0.48f, 2.45f, instant);
        break;
    default:
        break;
    }
}

static void release_grab(engine_t* engine) {
    if (engine->grabbed_id >= 0 && engine->grabbed_id < engine->cloth.num_particles) {
        engine->cloth.particles[engine->grabbed_id].is_grabbed = false;
    } else if (engine->grabbed_id == -2) {
        engine->cloth.sphere.is_grabbed = false;
    }
    engine->grabbed_id = -1;
}

static void switch_scene_preset(engine_t* engine, scene_preset_t preset) {
    release_grab(engine);
    cloth_sim_rebuild(&engine->cloth, engine->target_resolution, preset, true);
    apply_camera_preset_for_scene(engine, preset, false);
}

static void update_hover_and_grab_target(engine_t* engine) {
    if (engine->win_width <= 0 || engine->win_height <= 0) return;

    vector3_t ray_origin, ray_dir;
    camera_screen_to_ray(
        engine->camera,
        (float)engine->mouse_x, (float)engine->mouse_y,
        (float)engine->win_width, (float)engine->win_height,
        &ray_origin, &ray_dir
    );

    if (engine->grabbed_id != -1) {
        float denom = vector3_dot(ray_dir, engine->camera->forward);
        if (fabsf(denom) > 0.0001f) {
            float t = vector3_dot(vector3_sub(engine->grab_plane_pt, ray_origin), engine->camera->forward) / denom;
            if (t > 0.05f) {
                vector3_t hit = vector3_add(ray_origin, vector3_mul(ray_dir, t));
                vector3_t target = vector3_add(hit, engine->grab_offset);

                float min_y = engine->cloth.ground_y +
                    (engine->grabbed_id == -2 ? engine->cloth.sphere.radius : 0.01f);
                if (target.y < min_y) target.y = min_y;

                engine->grab_target_pos = target;
            }
        }
        engine->hovered_id = engine->grabbed_id;
        return;
    }

    if (ui_wants_mouse(engine) || engine->is_orbiting || engine->is_panning) {
        engine->hovered_id = -1;
        return;
    }

    engine->hovered_id = cloth_sim_pick(&engine->cloth, ray_origin, ray_dir, 0.055f, NULL);
}

static void step_grabbed_object_smoothly(engine_t* engine) {
    if (engine->grabbed_id >= 0 && engine->grabbed_id < engine->cloth.num_particles) {
        particle_t* p = &engine->cloth.particles[engine->grabbed_id];
        vector3_t delta = vector3_sub(engine->grab_target_pos, p->curr_position);
        delta = vector3_clamp_len(delta, 0.14f);
        p->curr_position = vector3_add(p->curr_position, delta);
        p->prev_position = p->curr_position;
    } else if (engine->grabbed_id == -2) {
        particle_t* s = &engine->cloth.sphere;
        vector3_t delta = vector3_sub(engine->grab_target_pos, s->curr_position);
        delta = vector3_clamp_len(delta, s->radius * 0.45f);
        s->curr_position = vector3_add(s->curr_position, delta);
        s->prev_position = s->curr_position;
    }
}

// -----------------------------------------------------------------------------
// GLFW Callbacks
// -----------------------------------------------------------------------------
static void glfw_window_size_callback(GLFWwindow* window, int width, int height) {
    engine_t* engine = (engine_t*)glfwGetWindowUserPointer(window);
    if (!engine || width <= 0 || height <= 0) return;
    engine->win_width  = width;
    engine->win_height = height;
    ui_renderer_resize(engine->ui_renderer, engine->win_width, engine->win_height, engine->fb_width, engine->fb_height);
}

static void glfw_framebuffer_size_callback(GLFWwindow* window, int fb_width, int fb_height) {
    engine_t* engine = (engine_t*)glfwGetWindowUserPointer(window);
    if (!engine || fb_width <= 0 || fb_height <= 0) return;
    engine->fb_width  = fb_width;
    engine->fb_height = fb_height;
    camera_set_aspect(engine->camera, (float)fb_width / (float)fb_height);
    ui_renderer_resize(engine->ui_renderer, engine->win_width, engine->win_height, engine->fb_width, engine->fb_height);
}

static void glfw_cursor_pos_callback(GLFWwindow* window, double x, double y) {
    engine_t* engine = (engine_t*)glfwGetWindowUserPointer(window);
    if (!engine) return;

    engine->prev_mouse_x = engine->mouse_x;
    engine->prev_mouse_y = engine->mouse_y;
    engine->mouse_x      = x;
    engine->mouse_y      = y;

    if (engine->show_ui) {
        mu_input_mousemove(engine->mu_ctx, (int)x, (int)y);
    }

    float dx = (float)(x - engine->prev_mouse_x);
    float dy = (float)(y - engine->prev_mouse_y);

    if (engine->is_orbiting) {
        camera_orbit(engine->camera, dx, dy);
    } else if (engine->is_panning) {
        camera_pan(engine->camera, dx, dy);
    }

    update_hover_and_grab_target(engine);
}

static void glfw_mouse_button_callback(GLFWwindow* window, int button, int action, int mods) {
    engine_t* engine = (engine_t*)glfwGetWindowUserPointer(window);
    if (!engine) return;

    double x, y;
    glfwGetCursorPos(window, &x, &y);
    engine->mouse_x = x;
    engine->mouse_y = y;

    int mu_btn = mu_button_map(button);
    if (engine->show_ui && mu_btn) {
        if (action == GLFW_PRESS)   mu_input_mousedown(engine->mu_ctx, (int)x, (int)y, mu_btn);
        if (action == GLFW_RELEASE) mu_input_mouseup(engine->mu_ctx, (int)x, (int)y, mu_btn);
    }

    if (action == GLFW_RELEASE) {
        if (button == GLFW_MOUSE_BUTTON_LEFT) {
            release_grab(engine);
            engine->is_orbiting = false;
            engine->is_panning  = false;
        } else if (button == GLFW_MOUSE_BUTTON_RIGHT) {
            engine->is_orbiting = false;
            engine->is_panning  = false;
        } else if (button == GLFW_MOUSE_BUTTON_MIDDLE) {
            engine->is_panning  = false;
        }
        return;
    }

    if (action != GLFW_PRESS || ui_wants_mouse(engine)) {
        return;
    }

    bool shift = (mods & GLFW_MOD_SHIFT) != 0;
    bool ctrl  = (mods & GLFW_MOD_CONTROL) != 0;
    bool alt   = (mods & GLFW_MOD_ALT) != 0;

    if (button == GLFW_MOUSE_BUTTON_RIGHT) {
        if (shift) engine->is_panning = true;
        else       engine->is_orbiting = true;
        return;
    }

    if (button == GLFW_MOUSE_BUTTON_MIDDLE) {
        engine->is_panning = true;
        return;
    }

    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        if (alt) {
            engine->is_orbiting = true;
            return;
        }

        vector3_t ray_origin, ray_dir;
        camera_screen_to_ray(
            engine->camera,
            (float)x, (float)y,
            (float)engine->win_width, (float)engine->win_height,
            &ray_origin, &ray_dir
        );

        float hit_dist = 0.0f;
        int hit_id = cloth_sim_pick(&engine->cloth, ray_origin, ray_dir, 0.055f, &hit_dist);

        // Pin / Unpin mode (Ctrl+Click or Pin tool)
        if (ctrl || engine->active_tool == TOOL_PIN) {
            if (hit_id >= 0 && hit_id < engine->cloth.num_particles) {
                particle_t* p = &engine->cloth.particles[hit_id];
                p->is_fixed = !p->is_fixed;
                p->prev_position = p->curr_position;
            }
            return;
        }

        // Grab & Drag mode
        if (hit_id != -1) {
            vector3_t obj_pos = (hit_id == -2)
                ? engine->cloth.sphere.curr_position
                : engine->cloth.particles[hit_id].curr_position;

            engine->grabbed_id      = hit_id;
            engine->grab_plane_pt   = obj_pos;
            engine->grab_target_pos = obj_pos;

            float denom = vector3_dot(ray_dir, engine->camera->forward);
            if (fabsf(denom) > 0.0001f) {
                float t = vector3_dot(vector3_sub(obj_pos, ray_origin), engine->camera->forward) / denom;
                vector3_t plane_hit = vector3_add(ray_origin, vector3_mul(ray_dir, t));
                engine->grab_offset = vector3_sub(obj_pos, plane_hit);
            } else {
                engine->grab_offset = (vector3_t){ 0.0f, 0.0f, 0.0f };
            }

            if (hit_id == -2) {
                engine->cloth.sphere.is_grabbed = true;
            } else {
                engine->cloth.particles[hit_id].is_grabbed = true;
            }
        } else {
            engine->is_orbiting = true;
        }
    }
}

static void glfw_scroll_callback(GLFWwindow* window, double xoffset, double yoffset) {
    (void)xoffset;
    engine_t* engine = (engine_t*)glfwGetWindowUserPointer(window);
    if (!engine) return;

    if (ui_wants_mouse(engine)) {
        mu_input_scroll(engine->mu_ctx, 0, (int)(-yoffset * 28.0));
    } else {
        camera_zoom(engine->camera, (float)yoffset);
    }
}

static void glfw_key_callback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    (void)scancode;
    (void)mods;
    engine_t* engine = (engine_t*)glfwGetWindowUserPointer(window);
    if (!engine || action != GLFW_PRESS) return;

    switch (key) {
    case GLFW_KEY_ESCAPE:
        engine->is_running = false;
        break;
    case GLFW_KEY_SPACE:
        engine->is_paused = !engine->is_paused;
        break;
    case GLFW_KEY_S:
        engine->is_paused = true;
        engine->step_once = true;
        break;
    case GLFW_KEY_R:
        release_grab(engine);
        cloth_sim_reset(&engine->cloth);
        break;
    case GLFW_KEY_C:
        apply_camera_preset_for_scene(engine, engine->cloth.preset, false);
        break;
    case GLFW_KEY_1:
        switch_scene_preset(engine, SCENE_SPHERE_DRAPE);
        break;
    case GLFW_KEY_2:
        switch_scene_preset(engine, SCENE_HANGING_CURTAIN);
        break;
    case GLFW_KEY_3:
        switch_scene_preset(engine, SCENE_HAMMOCK);
        break;
    case GLFW_KEY_V:
        engine->render_mode = (render_mode_t)(((int)engine->render_mode + 1) % 3);
        break;
    case GLFW_KEY_M:
        engine->renderer->heatmap_enabled = !engine->renderer->heatmap_enabled;
        break;
    case GLFW_KEY_P: {
        int pid = (engine->grabbed_id >= 0) ? engine->grabbed_id : engine->hovered_id;
        if (pid >= 0 && pid < engine->cloth.num_particles) {
            particle_t* p = &engine->cloth.particles[pid];
            p->is_fixed = !p->is_fixed;
            p->prev_position = p->curr_position;
        }
        break;
    }
    case GLFW_KEY_H:
        engine->show_ui = !engine->show_ui;
        break;
    default:
        break;
    }
}

// -----------------------------------------------------------------------------
// Studio UI Panels
// -----------------------------------------------------------------------------
static void build_studio_ui(engine_t* engine) {
    if (!engine->show_ui) return;
    mu_Context* ctx = engine->mu_ctx;

    int panel_h = engine->win_height - 32;
    if (panel_h > 620) panel_h = 620;
    if (panel_h < 260) panel_h = 260;

    if (mu_begin_window_ex(ctx, "Cloth Simulation Studio", mu_rect(16, 16, 292, panel_h), MU_OPT_NOCLOSE)) {
        char buf[96];

        // Telemetry summary
        snprintf(buf, sizeof(buf), "FPS: %.0f  (%.2f ms)", engine->fps_display, engine->frame_ms_display);
        mu_layout_row(ctx, 1, (int[]){ -1 }, 18);
        mu_label(ctx, buf);

        snprintf(
            buf, sizeof(buf), "Mesh: %dx%d (%d pts, %d links)",
            engine->cloth.grid_w, engine->cloth.grid_h,
            engine->cloth.num_particles, engine->cloth.num_constraints
        );
        mu_label(ctx, buf);

        // Simulation transport buttons
        mu_layout_row(ctx, 3, (int[]){ 100, 74, -1 }, 26);
        if (ui_choice_button(ctx, engine->is_paused ? "Resume" : "Pause", engine->is_paused)) {
            engine->is_paused = !engine->is_paused;
        }
        if (mu_button(ctx, "Step")) {
            engine->is_paused = true;
            engine->step_once = true;
        }
        if (mu_button(ctx, "Reset")) {
            release_grab(engine);
            cloth_sim_reset(&engine->cloth);
        }

        // Left-mouse interaction tool
        if (mu_header_ex(ctx, "Left-Click Tool", MU_OPT_EXPANDED)) {
            mu_layout_row(ctx, 2, (int[]){ 130, -1 }, 24);
            if (ui_choice_button(ctx, "Grab", engine->active_tool == TOOL_GRAB)) engine->active_tool = TOOL_GRAB;
            if (ui_choice_button(ctx, "Pin",  engine->active_tool == TOOL_PIN))  engine->active_tool = TOOL_PIN;
        }

        // Scene presets
        if (mu_header_ex(ctx, "Scene Presets", MU_OPT_EXPANDED)) {
            mu_layout_row(ctx, 3, (int[]){ 90, 82, -1 }, 25);
            if (ui_choice_button(ctx, "Sphere",  engine->cloth.preset == SCENE_SPHERE_DRAPE)) {
                switch_scene_preset(engine, SCENE_SPHERE_DRAPE);
            }
            if (ui_choice_button(ctx, "Curtain", engine->cloth.preset == SCENE_HANGING_CURTAIN)) {
                switch_scene_preset(engine, SCENE_HANGING_CURTAIN);
            }
            if (ui_choice_button(ctx, "Hammock", engine->cloth.preset == SCENE_HAMMOCK)) {
                switch_scene_preset(engine, SCENE_HAMMOCK);
            }
        }

        // Cloth mesh & solver settings
        if (mu_header_ex(ctx, "Cloth & Solver", MU_OPT_EXPANDED)) {
            float res_f = (float)engine->target_resolution;
            mu_layout_row(ctx, 2, (int[]){ 96, -1 }, 20);
            mu_label(ctx, "Resolution:");
            if (mu_slider_ex(ctx, &res_f, (float)CLOTH_MIN_RES, (float)CLOTH_MAX_RES, 2.0f, "%.0f", MU_OPT_ALIGNCENTER) & MU_RES_CHANGE) {
                int new_res = ((int)(res_f + 0.5f) / 2) * 2;
                if (new_res != engine->target_resolution) {
                    engine->target_resolution = new_res;
                    release_grab(engine);
                    cloth_sim_rebuild(&engine->cloth, engine->target_resolution, engine->cloth.preset, false);
                }
            }

            mu_label(ctx, "Stiffness:");
            mu_slider(ctx, &engine->cloth.stiffness, 0.20f, 1.00f);

            mu_label(ctx, "Fold Resist:");
            mu_slider(ctx, &engine->cloth.bend_stiffness, 0.00f, 1.00f);

            float sub_f  = (float)engine->cloth.substeps;
            float iter_f = (float)engine->cloth.solver_iters;
            mu_label(ctx, "Substeps:");
            if (mu_slider_ex(ctx, &sub_f, 1.0f, 8.0f, 1.0f, "%.0f", MU_OPT_ALIGNCENTER) & MU_RES_CHANGE) {
                engine->cloth.substeps = (int)(sub_f + 0.5f);
            }
            mu_label(ctx, "Iterations:");
            if (mu_slider_ex(ctx, &iter_f, 2.0f, 14.0f, 1.0f, "%.0f", MU_OPT_ALIGNCENTER) & MU_RES_CHANGE) {
                engine->cloth.solver_iters = (int)(iter_f + 0.5f);
            }

            mu_label(ctx, "Gravity:");
            mu_slider(ctx, &engine->cloth.gravity, -12.0f, 0.0f);

            mu_label(ctx, "Air Drag:");
            mu_slider(ctx, &engine->cloth.air_damping, 0.05f, 2.50f);
        }

        // Visuals (Plain light gray, grid overlay, wireframe, stress heatmap)
        if (mu_header_ex(ctx, "Display", MU_OPT_EXPANDED)) {
            mu_layout_row(ctx, 3, (int[]){ 84, 84, -1 }, 24);
            if (ui_choice_button(ctx, "Cloth", engine->render_mode == RENDER_MODE_CLOTH))     engine->render_mode = RENDER_MODE_CLOTH;
            if (ui_choice_button(ctx, "Grid",  engine->render_mode == RENDER_MODE_HYBRID))    engine->render_mode = RENDER_MODE_HYBRID;
            if (ui_choice_button(ctx, "Wire",  engine->render_mode == RENDER_MODE_WIREFRAME)) engine->render_mode = RENDER_MODE_WIREFRAME;

            int heat_chk = engine->renderer->heatmap_enabled ? 1 : 0;
            int pin_chk  = engine->renderer->show_pins ? 1 : 0;
            mu_layout_row(ctx, 2, (int[]){ 134, -1 }, 22);
            if (mu_checkbox(ctx, "Stress Heatmap", &heat_chk) & MU_RES_CHANGE) {
                engine->renderer->heatmap_enabled = (heat_chk != 0);
            }
            if (mu_checkbox(ctx, "Pin Anchors", &pin_chk) & MU_RES_CHANGE) {
                engine->renderer->show_pins = (pin_chk != 0);
            }

            mu_layout_row(ctx, 1, (int[]){ -1 }, 24);
            if (mu_button(ctx, "Reset Camera")) {
                apply_camera_preset_for_scene(engine, engine->cloth.preset, false);
            }
        }

        // Obstacle Sphere Panel
        if (mu_header_ex(ctx, "Sphere Obstacle", MU_OPT_EXPANDED)) {
            int sp_en  = engine->cloth.sphere_enabled ? 1 : 0;
            int sp_dyn = engine->cloth.sphere_dynamic ? 1 : 0;

            mu_layout_row(ctx, 2, (int[]){ 130, -1 }, 20);
            if (mu_checkbox(ctx, "Show Sphere", &sp_en) & MU_RES_CHANGE) {
                engine->cloth.sphere_enabled = (sp_en != 0);
            }
            if (mu_checkbox(ctx, "Dynamic Ball", &sp_dyn) & MU_RES_CHANGE) {
                engine->cloth.sphere_dynamic = (sp_dyn != 0);
                engine->cloth.sphere.prev_position = engine->cloth.sphere.curr_position;
            }

            if (engine->cloth.sphere_enabled) {
                mu_layout_row(ctx, 2, (int[]){ 96, -1 }, 20);
                mu_label(ctx, "Radius:");
                mu_slider(ctx, &engine->cloth.sphere.radius, 0.08f, 0.48f);

                if (!engine->cloth.sphere_dynamic) {
                    mu_label(ctx, "Height (Y):");
                    if (mu_slider(ctx, &engine->cloth.sphere.curr_position.y, 0.05f, 1.40f) & MU_RES_CHANGE) {
                        engine->cloth.sphere.prev_position.y = engine->cloth.sphere.curr_position.y;
                    }
                }
            }
        }

        mu_end_window(ctx);
    }

    // Compact Controls Guide in Top-Right corner
    if (engine->show_help_hud && engine->win_width >= 660) {
        int hud_w = 248;
        int hud_x = engine->win_width - hud_w - 16;
        mu_Container* hud_cnt = mu_get_container(ctx, "Quick Controls");
        if (hud_cnt) {
            hud_cnt->rect.x = hud_x;
            hud_cnt->rect.y = 16;
        }
        if (mu_begin_window_ex(
                ctx, "Quick Controls",
                mu_rect(hud_x, 16, hud_w, 156),
                MU_OPT_NORESIZE | MU_OPT_NOSCROLL | MU_OPT_NOCLOSE)) {
            mu_layout_row(ctx, 1, (int[]){ -1 }, 16);
            mu_label(ctx, "LMB Drag: Grab Cloth / Sphere");
            mu_label(ctx, "Ctrl + LMB / P: Pin or Unpin");
            mu_label(ctx, "RMB / Wheel: Orbit & Zoom");
            mu_label(ctx, "MMB / Shift+RMB: Pan Camera");
            mu_label(ctx, "Space / S / R: Pause / Step / Reset");
            mu_label(ctx, "1-3: Presets | V: View | M: Heatmap");
            mu_end_window(ctx);
        }
    }
}

// -----------------------------------------------------------------------------
// Engine Lifecycle
// -----------------------------------------------------------------------------
bool engine_init(engine_t* engine, int width, int height, const char* title) {
    memset(engine, 0, sizeof(*engine));

    if (!glfwInit()) {
        fprintf(stderr, "Failed to initialize GLFW\n");
        return false;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);

    engine->window = glfwCreateWindow(width, height, title, NULL, NULL);
    if (!engine->window) {
        fprintf(stderr, "Failed to create GLFW window\n");
        glfwTerminate();
        return false;
    }

    glfwMakeContextCurrent(engine->window);
    glfwSwapInterval(1);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        fprintf(stderr, "Failed to initialize GLAD\n");
        engine_cleanup(engine);
        return false;
    }

    glfwGetWindowSize(engine->window, &engine->win_width, &engine->win_height);
    glfwGetFramebufferSize(engine->window, &engine->fb_width, &engine->fb_height);

    glfwSetWindowUserPointer(engine->window, engine);
    glfwSetWindowSizeCallback(engine->window, glfw_window_size_callback);
    glfwSetFramebufferSizeCallback(engine->window, glfw_framebuffer_size_callback);
    glfwSetCursorPosCallback(engine->window, glfw_cursor_pos_callback);
    glfwSetMouseButtonCallback(engine->window, glfw_mouse_button_callback);
    glfwSetScrollCallback(engine->window, glfw_scroll_callback);
    glfwSetKeyCallback(engine->window, glfw_key_callback);

    engine->camera      = (camera_t*)malloc(sizeof(camera_t));
    engine->renderer    = (renderer_t*)malloc(sizeof(renderer_t));
    engine->mu_ctx      = (mu_Context*)malloc(sizeof(mu_Context));
    engine->ui_renderer = (ui_renderer_t*)malloc(sizeof(ui_renderer_t));

    if (!engine->camera || !engine->renderer || !engine->mu_ctx || !engine->ui_renderer) {
        engine_cleanup(engine);
        return false;
    }

    if (!renderer_init(engine->renderer)) {
        engine_cleanup(engine);
        return false;
    }

    mu_init(engine->mu_ctx);
    ui_apply_studio_theme(engine->mu_ctx);
    ui_renderer_init(engine->ui_renderer, engine->win_width, engine->win_height, engine->fb_width, engine->fb_height);

    float aspect = (engine->fb_height > 0) ? ((float)engine->fb_width / (float)engine->fb_height) : 1.77f;
    camera_init(engine->camera, (vector3_t){ 0.0f, 0.36f, 0.0f }, 0.92f, 0.44f, 2.35f, aspect);

    engine->target_resolution = 32;
    if (!cloth_sim_init(&engine->cloth, engine->target_resolution, SCENE_SPHERE_DRAPE)) {
        engine_cleanup(engine);
        return false;
    }

    engine->render_mode      = RENDER_MODE_CLOTH;
    engine->active_tool      = TOOL_GRAB;
    engine->hovered_id       = -1;
    engine->grabbed_id       = -1;
    engine->show_ui          = true;
    engine->show_help_hud    = true;
    engine->fps_display      = 60.0f;
    engine->frame_ms_display = 16.67f;
    engine->is_running       = true;

    return true;
}

void engine_run(engine_t* engine) {
    const float fixed_dt = 1.0f / 60.0f;
    double previous_time = glfwGetTime();
    double accumulator   = 0.0;

    double fps_timer     = 0.0;
    int    fps_frames    = 0;

    while (!glfwWindowShouldClose(engine->window) && engine->is_running) {
        double current_time = glfwGetTime();
        double frame_time   = current_time - previous_time;
        previous_time       = current_time;

        if (frame_time > 0.1) frame_time = 0.1;

        fps_timer += frame_time;
        fps_frames++;
        if (fps_timer >= 0.35) {
            engine->fps_display      = (float)fps_frames / (float)fps_timer;
            engine->frame_ms_display = 1000.0f / (engine->fps_display > 0.1f ? engine->fps_display : 60.0f);
            fps_timer  = 0.0;
            fps_frames = 0;
        }

        camera_update(engine->camera, (float)frame_time);
        update_hover_and_grab_target(engine);

        // UI pass
        mu_begin(engine->mu_ctx);
        build_studio_ui(engine);
        mu_end(engine->mu_ctx);

        // Physics update
        if (!engine->is_paused) {
            accumulator += frame_time;
            while (accumulator >= fixed_dt) {
                step_grabbed_object_smoothly(engine);
                cloth_sim_step(&engine->cloth, fixed_dt);
                accumulator -= fixed_dt;
            }
        } else {
            step_grabbed_object_smoothly(engine);
            if (engine->step_once) {
                cloth_sim_step(&engine->cloth, fixed_dt);
                engine->step_once = false;
            } else if (engine->grabbed_id >= 0) {
                cloth_sim_compute_normals_and_strain(&engine->cloth);
            }
            accumulator = 0.0;
        }

        // Render when window is not minimized
        if (engine->fb_width > 0 && engine->fb_height > 0) {
            renderer_render_scene(
                engine->renderer,
                &engine->cloth,
                engine->camera,
                engine->render_mode,
                engine->hovered_id,
                engine->grabbed_id,
                engine->fb_width,
                engine->fb_height
            );

            if (engine->show_ui) {
                ui_renderer_draw(engine->ui_renderer, engine->mu_ctx);
            }
        }

        glfwSwapBuffers(engine->window);
        glfwPollEvents();
    }
}

void engine_cleanup(engine_t* engine) {
    if (!engine) return;

    cloth_sim_cleanup(&engine->cloth);

    if (engine->renderer) {
        renderer_cleanup(engine->renderer);
        free(engine->renderer);
        engine->renderer = NULL;
    }

    if (engine->ui_renderer) {
        ui_renderer_cleanup(engine->ui_renderer);
        free(engine->ui_renderer);
        engine->ui_renderer = NULL;
    }

    free(engine->camera);
    engine->camera = NULL;

    free(engine->mu_ctx);
    engine->mu_ctx = NULL;

    if (engine->window) {
        glfwDestroyWindow(engine->window);
        engine->window = NULL;
    }
    glfwTerminate();
}