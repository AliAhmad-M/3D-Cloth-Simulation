#include <string.h>
#include <stdint.h>
#include <stdio.h>

#include "atlas.inl"
#include "ui.h"

static const char* UI_VS_SRC =
"#version 330 core\n"
"layout(location = 0) in vec2 aPos;\n"
"layout(location = 1) in vec2 aUV;\n"
"layout(location = 2) in vec4 aColor;\n"
"uniform mat4 uProj;\n"
"out vec2 vUV;\n"
"out vec4 vColor;\n"
"void main() {\n"
"    vUV = aUV;\n"
"    vColor = aColor;\n"
"    gl_Position = uProj * vec4(aPos, 0.0, 1.0);\n"
"}\n";

static const char* UI_FS_SRC =
"#version 330 core\n"
"in vec2 vUV;\n"
"in vec4 vColor;\n"
"out vec4 FragColor;\n"
"uniform sampler2D uTex;\n"
"void main() {\n"
"    float alpha = texture(uTex, vUV).r;\n"
"    FragColor = vec4(vColor.rgb, vColor.a * alpha);\n"
"}\n";

static GLuint ui_compile_program(const char* vs_src, const char* fs_src) {
    GLuint vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vs_src, NULL);
    glCompileShader(vs);

    GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &fs_src, NULL);
    glCompileShader(fs);

    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);

    glDeleteShader(vs);
    glDeleteShader(fs);
    return program;
}

static int studio_text_width(mu_Font font, const char* text, int len) {
    (void)font;
    if (!text) return 0;
    if (len < 0) len = (int)strlen(text);
    int res = 0;
    for (int i = 0; i < len && text[i]; ++i) {
        unsigned char ch = (unsigned char)text[i];
        if (ch >= 32 && ch < 128) {
            res += atlas[ATLAS_FONT + ch].w;
        }
    }
    return res;
}

static int studio_text_height(mu_Font font) {
    (void)font;
    return 17;
}

static void studio_draw_frame(mu_Context* ctx, mu_Rect rect, int colorid) {
    mu_draw_rect(ctx, rect, ctx->style->colors[colorid]);

    if (colorid == MU_COLOR_TITLEBG) {
        // Subtle light-gray divider beneath window title bar
        mu_Rect accent = mu_rect(rect.x, rect.y + rect.h - 2, rect.w, 2);
        mu_draw_rect(ctx, accent, mu_color(128, 128, 132, 220));
        return;
    }

    if (colorid == MU_COLOR_SCROLLBASE || colorid == MU_COLOR_SCROLLTHUMB) {
        return;
    }

    if (ctx->style->colors[MU_COLOR_BORDER].a) {
        mu_Rect border = mu_rect(rect.x - 1, rect.y - 1, rect.w + 2, rect.h + 2);
        mu_draw_box(ctx, border, ctx->style->colors[MU_COLOR_BORDER]);
    }
}

void ui_apply_studio_theme(mu_Context* ctx) {
    mu_init_atlas();

    ctx->text_width  = studio_text_width;
    ctx->text_height = studio_text_height;
    ctx->draw_frame  = studio_draw_frame;

    mu_Style* s = ctx->style;
    s->padding        = 7;
    s->spacing        = 5;
    s->indent         = 18;
    s->title_height   = 28;
    s->scrollbar_size = 10;
    s->thumb_size     = 10;

    s->colors[MU_COLOR_TEXT]        = mu_color(232, 232, 235, 255);
    s->colors[MU_COLOR_BORDER]      = mu_color(64,  64,  68,  220);
    s->colors[MU_COLOR_WINDOWBG]    = mu_color(22,  22,  24,  234);
    s->colors[MU_COLOR_TITLEBG]     = mu_color(32,  32,  35,  248);
    s->colors[MU_COLOR_TITLETEXT]   = mu_color(246, 246, 248, 255);
    s->colors[MU_COLOR_PANELBG]     = mu_color(28,  28,  30,  160);
    s->colors[MU_COLOR_BUTTON]      = mu_color(46,  46,  50,  255);
    s->colors[MU_COLOR_BUTTONHOVER] = mu_color(64,  64,  68,  255);
    s->colors[MU_COLOR_BUTTONFOCUS] = mu_color(84,  84,  90,  255);
    s->colors[MU_COLOR_BASE]        = mu_color(16,  16,  18,  255);
    s->colors[MU_COLOR_BASEHOVER]   = mu_color(24,  24,  26,  255);
    s->colors[MU_COLOR_BASEFOCUS]   = mu_color(32,  32,  35,  255);
    s->colors[MU_COLOR_SCROLLBASE]  = mu_color(16,  16,  18,  190);
    s->colors[MU_COLOR_SCROLLTHUMB] = mu_color(78,  78,  84,  255);
}

int ui_choice_button(mu_Context* ctx, const char* label, bool active) {
    if (!active) {
        return mu_button_ex(ctx, label, 0, MU_OPT_ALIGNCENTER);
    }

    mu_Color prev_btn   = ctx->style->colors[MU_COLOR_BUTTON];
    mu_Color prev_hover = ctx->style->colors[MU_COLOR_BUTTONHOVER];
    mu_Color prev_focus = ctx->style->colors[MU_COLOR_BUTTONFOCUS];

    ctx->style->colors[MU_COLOR_BUTTON]      = mu_color(100, 100, 106, 255);
    ctx->style->colors[MU_COLOR_BUTTONHOVER] = mu_color(116, 116, 122, 255);
    ctx->style->colors[MU_COLOR_BUTTONFOCUS] = mu_color(130, 130, 136, 255);

    int res = mu_button_ex(ctx, label, 0, MU_OPT_ALIGNCENTER);

    ctx->style->colors[MU_COLOR_BUTTON]      = prev_btn;
    ctx->style->colors[MU_COLOR_BUTTONHOVER] = prev_hover;
    ctx->style->colors[MU_COLOR_BUTTONFOCUS] = prev_focus;
    return res;
}

void ui_renderer_init(ui_renderer_t* r, int screen_width, int screen_height, int fb_width, int fb_height) {
    memset(r, 0, sizeof(*r));
    r->screen_width  = screen_width  > 0 ? screen_width  : 1;
    r->screen_height = screen_height > 0 ? screen_height : 1;
    r->fb_width      = fb_width      > 0 ? fb_width      : r->screen_width;
    r->fb_height     = fb_height     > 0 ? fb_height     : r->screen_height;

    r->shader_program = ui_compile_program(UI_VS_SRC, UI_FS_SRC);
    r->u_proj_loc     = glGetUniformLocation(r->shader_program, "uProj");
    r->u_tex_loc      = glGetUniformLocation(r->shader_program, "uTex");

    mu_init_atlas();

    glGenTextures(1, &r->atlas_texture);
    glBindTexture(GL_TEXTURE_2D, r->atlas_texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, ATLAS_WIDTH, ATLAS_HEIGHT, 0, GL_RED, GL_UNSIGNED_BYTE, atlas_texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    glGenVertexArrays(1, &r->vao);
    glGenBuffers(1, &r->vbo);
    glGenBuffers(1, &r->ebo);

    glBindVertexArray(r->vao);
    glBindBuffer(GL_ARRAY_BUFFER, r->vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(r->vbuf), NULL, GL_DYNAMIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, r->ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(r->ibuf), NULL, GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(ui_vertex_t), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(ui_vertex_t), (void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(ui_vertex_t), (void*)(4 * sizeof(float)));

    glBindVertexArray(0);
}

void ui_renderer_cleanup(ui_renderer_t* r) {
    if (!r) return;
    if (r->vao)           glDeleteVertexArrays(1, &r->vao);
    if (r->vbo)           glDeleteBuffers(1, &r->vbo);
    if (r->ebo)           glDeleteBuffers(1, &r->ebo);
    if (r->atlas_texture) glDeleteTextures(1, &r->atlas_texture);
    if (r->shader_program)glDeleteProgram(r->shader_program);
}

void ui_renderer_resize(ui_renderer_t* r, int screen_width, int screen_height, int fb_width, int fb_height) {
    if (!r) return;
    if (screen_width  > 0) r->screen_width  = screen_width;
    if (screen_height > 0) r->screen_height = screen_height;
    if (fb_width      > 0) r->fb_width      = fb_width;
    if (fb_height     > 0) r->fb_height     = fb_height;
}

static void flush(ui_renderer_t* r) {
    if (r->vcount == 0) return;

    glUseProgram(r->shader_program);

    float L = 0.0f, R_ = (float)r->screen_width, B = (float)r->screen_height, T = 0.0f;
    float proj[16] = {
        2.0f / (R_ - L), 0.0f, 0.0f, 0.0f,
        0.0f, 2.0f / (T - B), 0.0f, 0.0f,
        0.0f, 0.0f, -1.0f, 0.0f,
        (R_ + L) / (L - R_), (T + B) / (B - T), 0.0f, 1.0f
    };
    glUniformMatrix4fv(r->u_proj_loc, 1, GL_FALSE, proj);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, r->atlas_texture);
    glUniform1i(r->u_tex_loc, 0);

    glBindVertexArray(r->vao);
    glBindBuffer(GL_ARRAY_BUFFER, r->vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, r->vcount * sizeof(ui_vertex_t), r->vbuf);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, r->ebo);
    glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, 0, r->icount * sizeof(unsigned int), r->ibuf);

    glDrawElements(GL_TRIANGLES, r->icount, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);

    r->vcount = 0;
    r->icount = 0;
}

static void push_quad(ui_renderer_t* r, mu_Rect dst, mu_Rect src, mu_Color color) {
    if (r->vcount + 4 > UI_MAX_VERTS || r->icount + 6 > UI_MAX_INDICES) {
        flush(r);
    }

    float u0 = (float)src.x / ATLAS_WIDTH,         v0 = (float)src.y / ATLAS_HEIGHT;
    float u1 = (float)(src.x + src.w) / ATLAS_WIDTH, v1 = (float)(src.y + src.h) / ATLAS_HEIGHT;

    unsigned int base = (unsigned int)r->vcount;
    r->vbuf[r->vcount++] = (ui_vertex_t){ (float)dst.x,          (float)dst.y,          u0, v0, color.r, color.g, color.b, color.a };
    r->vbuf[r->vcount++] = (ui_vertex_t){ (float)(dst.x + dst.w),(float)dst.y,          u1, v0, color.r, color.g, color.b, color.a };
    r->vbuf[r->vcount++] = (ui_vertex_t){ (float)(dst.x + dst.w),(float)(dst.y + dst.h),u1, v1, color.r, color.g, color.b, color.a };
    r->vbuf[r->vcount++] = (ui_vertex_t){ (float)dst.x,          (float)(dst.y + dst.h),u0, v1, color.r, color.g, color.b, color.a };

    r->ibuf[r->icount++] = base + 0; r->ibuf[r->icount++] = base + 1; r->ibuf[r->icount++] = base + 2;
    r->ibuf[r->icount++] = base + 2; r->ibuf[r->icount++] = base + 3; r->ibuf[r->icount++] = base + 0;
}

static void push_rect(ui_renderer_t* r, mu_Rect rect, mu_Color color) {
    push_quad(r, rect, atlas[ATLAS_WHITE], color);
}

static void push_text(ui_renderer_t* r, const char* text, mu_Vec2 pos, mu_Color color) {
    mu_Rect dst = { pos.x, pos.y, 0, 0 };
    for (const char* p = text; *p; p++) {
        unsigned char ch = (unsigned char)*p;
        if (ch >= 32 && ch < 128) {
            mu_Rect src = atlas[ATLAS_FONT + ch];
            dst.w = src.w;
            dst.h = src.h;
            push_quad(r, dst, src, color);
            dst.x += src.w;
        }
    }
}

static void push_icon(ui_renderer_t* r, int id, mu_Rect rect, mu_Color color) {
    mu_Rect src = atlas[id];
    int x = rect.x + (rect.w - src.w) / 2;
    int y = rect.y + (rect.h - src.h) / 2;
    push_quad(r, (mu_Rect){ x, y, src.w, src.h }, src, color);
}

void ui_renderer_draw(ui_renderer_t* r, mu_Context* ctx) {
    if (!r || !ctx || r->screen_width <= 0 || r->screen_height <= 0) return;

    float scale_x = (float)r->fb_width  / (float)r->screen_width;
    float scale_y = (float)r->fb_height / (float)r->screen_height;

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_SCISSOR_TEST);
    glScissor(0, 0, r->fb_width, r->fb_height);

    r->vcount = 0;
    r->icount = 0;

    mu_Command* cmd = NULL;
    while (mu_next_command(ctx, &cmd)) {
        if (!cmd) continue;

        switch (cmd->type) {
        case MU_COMMAND_TEXT:
            push_text(r, cmd->text.str, cmd->text.pos, cmd->text.color);
            break;
        case MU_COMMAND_RECT:
            push_rect(r, cmd->rect.rect, cmd->rect.color);
            break;
        case MU_COMMAND_ICON:
            push_icon(r, cmd->icon.id, cmd->icon.rect, cmd->icon.color);
            break;
        case MU_COMMAND_CLIP: {
            flush(r);
            int cx = (int)(cmd->clip.rect.x * scale_x);
            int cy = (int)((r->screen_height - (cmd->clip.rect.y + cmd->clip.rect.h)) * scale_y);
            int cw = (int)(cmd->clip.rect.w * scale_x);
            int ch = (int)(cmd->clip.rect.h * scale_y);
            if (cw < 0) cw = 0;
            if (ch < 0) ch = 0;
            glScissor(cx, cy, cw, ch);
            break;
        }
        }
    }
    flush(r);

    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
}