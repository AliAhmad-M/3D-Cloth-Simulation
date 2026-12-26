#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "renderer.h"

static const float R_PI = 3.14159265359f;

// -----------------------------------------------------------------------------
// 1. Neutral Studio Sky Gradient Background Shader
// -----------------------------------------------------------------------------
static const char* SKY_VS_SRC =
"#version 330 core\n"
"out vec2 vNDC;\n"
"void main() {\n"
"    vec2 pos = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);\n"
"    vNDC = pos * 2.0 - 1.0;\n"
"    gl_Position = vec4(vNDC, 0.9999, 1.0);\n"
"}\n";

static const char* SKY_FS_SRC =
"#version 330 core\n"
"in vec2 vNDC;\n"
"out vec4 FragColor;\n"
"uniform vec3 uCamFwd;\n"
"uniform vec3 uCamRight;\n"
"uniform vec3 uCamUp;\n"
"uniform float uAspect;\n"
"uniform vec3 uLightDir;\n"
"void main() {\n"
"    float tanHalf = 0.41421356;\n"
"    vec3 ray = normalize(uCamFwd + uCamRight * (vNDC.x * uAspect * tanHalf) + uCamUp * (vNDC.y * tanHalf));\n"
"    vec3 nadir   = vec3(0.075, 0.078, 0.084);\n"
"    vec3 horizon = vec3(0.155, 0.162, 0.174);\n"
"    vec3 zenith  = vec3(0.088, 0.094, 0.106);\n"
"    vec3 col = (ray.y >= 0.0)\n"
"        ? mix(horizon, zenith, pow(clamp(ray.y, 0.0, 1.0), 0.65))\n"
"        : mix(horizon, nadir,  pow(clamp(-ray.y, 0.0, 1.0), 0.55));\n"
"    float sunGlow = pow(max(dot(ray, normalize(uLightDir)), 0.0), 12.0);\n"
"    col += vec3(0.07, 0.07, 0.068) * sunGlow;\n"
"    float dither = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453);\n"
"    col += (dither - 0.5) / 255.0;\n"
"    FragColor = vec4(col, 1.0);\n"
"}\n";

// -----------------------------------------------------------------------------
// 2. Shadow Map Depth Pass Shader
// -----------------------------------------------------------------------------
static const char* SHADOW_VS_SRC =
"#version 330 core\n"
"layout(location = 0) in vec3 aPos;\n"
"uniform mat4 uLightVP;\n"
"uniform vec3 uOffset;\n"
"uniform float uScale;\n"
"void main() {\n"
"    vec3 worldPos = aPos * uScale + uOffset;\n"
"    gl_Position = uLightVP * vec4(worldPos, 1.0);\n"
"}\n";

static const char* SHADOW_FS_SRC =
"#version 330 core\n"
"void main() {}\n";

// -----------------------------------------------------------------------------
// 3. Studio Ground Floor & Anti-Aliased Grid Shader (Always Active)
// -----------------------------------------------------------------------------
static const char* GROUND_VS_SRC =
"#version 330 core\n"
"layout(location = 0) in vec2 aXZ;\n"
"uniform mat4 uVP;\n"
"uniform mat4 uLightVP;\n"
"uniform float uGroundY;\n"
"out vec3 vWorldPos;\n"
"out vec4 vLightSpacePos;\n"
"void main() {\n"
"    vWorldPos = vec3(aXZ.x, uGroundY, aXZ.y);\n"
"    vLightSpacePos = uLightVP * vec4(vWorldPos, 1.0);\n"
"    gl_Position = uVP * vec4(vWorldPos, 1.0);\n"
"}\n";

static const char* GROUND_FS_SRC =
"#version 330 core\n"
"in vec3 vWorldPos;\n"
"in vec4 vLightSpacePos;\n"
"out vec4 FragColor;\n"
"uniform vec3 uLightDir;\n"
"uniform sampler2D uShadowMap;\n"
"uniform int uShadowsOn;\n"
"\n"
"float sampleShadow(vec4 lsPos) {\n"
"    if (uShadowsOn == 0) return 1.0;\n"
"    vec3 proj = lsPos.xyz / lsPos.w;\n"
"    proj = proj * 0.5 + 0.5;\n"
"    if (proj.z > 1.0 || proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0) return 1.0;\n"
"    float bias = 0.0012;\n"
"    vec2 texelSize = 1.0 / vec2(textureSize(uShadowMap, 0));\n"
"    float sum = 0.0;\n"
"    for (int x = -1; x <= 1; ++x) {\n"
"        for (int y = -1; y <= 1; ++y) {\n"
"            float d = texture(uShadowMap, proj.xy + vec2(x, y) * texelSize).r;\n"
"            sum += (proj.z - bias > d) ? 0.0 : 1.0;\n"
"        }\n"
"    }\n"
"    return sum / 9.0;\n"
"}\n"
"\n"
"float gridFactor(vec2 xz, float scale) {\n"
"    vec2 coord = xz / scale;\n"
"    vec2 deriv = fwidth(coord);\n"
"    vec2 grid = abs(fract(coord - 0.5) - 0.5) / max(deriv, vec2(0.0001));\n"
"    float line = min(grid.x, grid.y);\n"
"    return 1.0 - min(line, 1.0);\n"
"}\n"
"\n"
"void main() {\n"
"    float dist = length(vWorldPos.xz);\n"
"    float radialFade = exp(-dist * dist * 0.032);\n"
"    if (radialFade < 0.004) discard;\n"
"\n"
"    vec3 baseFloor = vec3(0.135, 0.138, 0.144);\n"
"    float stageSpot = exp(-dist * dist * 0.35);\n"
"    vec3 col = baseFloor + vec3(0.042, 0.044, 0.046) * stageSpot;\n"
"\n"
"    float minorG = gridFactor(vWorldPos.xz, 0.25) * 0.22;\n"
"    float majorG = gridFactor(vWorldPos.xz, 1.00) * 0.46;\n"
"    float g = max(minorG, majorG) * exp(-dist * 0.22);\n"
"    vec3 lineCol = vec3(0.35, 0.36, 0.38);\n"
"    col = mix(col, lineCol, g);\n"
"\n"
"    float shadow = sampleShadow(vLightSpacePos);\n"
"    float ndotl = max(normalize(uLightDir).y, 0.0);\n"
"    float lighting = 0.46 + 0.54 * ndotl * shadow;\n"
"    col *= lighting;\n"
"\n"
"    FragColor = vec4(col, radialFade * 0.92);\n"
"}\n";

// -----------------------------------------------------------------------------
// 4. Plain Light Gray / Stress Heatmap Cloth Shader (with PCF Soft Shadows)
// -----------------------------------------------------------------------------
static const char* CLOTH_VS_SRC =
"#version 330 core\n"
"layout(location = 0) in vec3 aPos;\n"
"layout(location = 1) in vec3 aNormal;\n"
"layout(location = 2) in float aStrain;\n"
"uniform mat4 uVP;\n"
"uniform mat4 uLightVP;\n"
"out vec3 vWorldPos;\n"
"out vec3 vNormal;\n"
"out float vStrain;\n"
"out vec4 vLightSpacePos;\n"
"void main() {\n"
"    vWorldPos = aPos;\n"
"    vNormal = aNormal;\n"
"    vStrain = aStrain;\n"
"    vLightSpacePos = uLightVP * vec4(aPos, 1.0);\n"
"    gl_Position = uVP * vec4(aPos, 1.0);\n"
"}\n";

static const char* CLOTH_FS_SRC =
"#version 330 core\n"
"in vec3 vWorldPos;\n"
"in vec3 vNormal;\n"
"in float vStrain;\n"
"in vec4 vLightSpacePos;\n"
"out vec4 FragColor;\n"
"uniform vec3 uLightDir;\n"
"uniform vec3 uCamPos;\n"
"uniform int  uHeatmap;\n"
"uniform sampler2D uShadowMap;\n"
"uniform int  uShadowsOn;\n"
"\n"
"float sampleShadow(vec4 lsPos, vec3 N, vec3 L) {\n"
"    if (uShadowsOn == 0) return 1.0;\n"
"    vec3 proj = lsPos.xyz / lsPos.w;\n"
"    proj = proj * 0.5 + 0.5;\n"
"    if (proj.z > 1.0 || proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0) return 1.0;\n"
"    float bias = max(0.0025 * (1.0 - abs(dot(N, L))), 0.0008);\n"
"    vec2 texelSize = 1.0 / vec2(textureSize(uShadowMap, 0));\n"
"    float sum = 0.0;\n"
"    for (int x = -1; x <= 1; ++x) {\n"
"        for (int y = -1; y <= 1; ++y) {\n"
"            float d = texture(uShadowMap, proj.xy + vec2(x, y) * texelSize).r;\n"
"            sum += (proj.z - bias > d) ? 0.0 : 1.0;\n"
"        }\n"
"    }\n"
"    return sum / 9.0;\n"
"}\n"
"\n"
"vec3 heatmapColor(float t) {\n"
"    t = clamp(t, 0.0, 1.0);\n"
"    vec3 c0 = vec3(0.76, 0.78, 0.80);\n"
"    vec3 c1 = vec3(0.92, 0.78, 0.24);\n"
"    vec3 c2 = vec3(0.95, 0.44, 0.16);\n"
"    vec3 c3 = vec3(0.92, 0.18, 0.18);\n"
"    if (t < 0.35) return mix(c0, c1, t / 0.35);\n"
"    if (t < 0.70) return mix(c1, c2, (t - 0.35) / 0.35);\n"
"    return mix(c2, c3, (t - 0.70) / 0.30);\n"
"}\n"
"\n"
"void main() {\n"
"    vec3 N = normalize(vNormal);\n"
"    bool front = gl_FrontFacing;\n"
"    if (!front) N = -N;\n"
"\n"
"    vec3 L = normalize(uLightDir);\n"
"    vec3 V = normalize(uCamPos - vWorldPos);\n"
"    vec3 H = normalize(L + V);\n"
"\n"
"    vec3 albedo = (uHeatmap != 0) ? heatmapColor(vStrain * 1.6) : vec3(0.84, 0.85, 0.86);\n"
"    if (!front) albedo *= 0.90;\n"
"\n"
"    vec3 hemiAmb = mix(vec3(0.20, 0.20, 0.21), vec3(0.32, 0.33, 0.35), N.y * 0.5 + 0.5);\n"
"    float shadow = sampleShadow(vLightSpacePos, N, L);\n"
"    float wrapDiff = max((dot(N, L) + 0.15) / 1.15, 0.0);\n"
"    float backlit  = max(dot(-N, L), 0.0) * 0.14;\n"
"\n"
"    vec3 fillDir   = normalize(vec3(-0.6, 0.35, -0.55));\n"
"    float fillDiff = max(dot(N, fillDir), 0.0) * 0.20;\n"
"\n"
"    float spec  = pow(max(dot(N, H), 0.0), 22.0) * 0.12 * shadow;\n"
"    float fres  = pow(1.0 - max(dot(N, V), 0.0), 3.4);\n"
"    vec3  sheen = vec3(0.95, 0.96, 0.98) * fres * 0.16 * (0.5 + 0.5 * shadow);\n"
"\n"
"    vec3 lit = albedo * (hemiAmb + vec3(1.0, 0.99, 0.97) * (wrapDiff * shadow * 0.80 + backlit) + vec3(0.88, 0.90, 0.94) * fillDiff)\n"
"             + vec3(1.0) * spec\n"
"             + sheen;\n"
"\n"
"    lit = lit / (vec3(1.0) + lit * 0.14);\n"
"    FragColor = vec4(lit, 1.0);\n"
"}\n";

// -----------------------------------------------------------------------------
// 5. High-Res Lit Sphere & Marker Shader
// -----------------------------------------------------------------------------
static const char* SPHERE_VS_SRC =
"#version 330 core\n"
"layout(location = 0) in vec3 aPos;\n"
"uniform mat4 uVP;\n"
"uniform mat4 uLightVP;\n"
"uniform vec3 uOffset;\n"
"uniform float uScale;\n"
"out vec3 vNormal;\n"
"out vec3 vWorldPos;\n"
"out vec4 vLightSpacePos;\n"
"void main() {\n"
"    vNormal = aPos;\n"
"    vWorldPos = (aPos * uScale) + uOffset;\n"
"    vLightSpacePos = uLightVP * vec4(vWorldPos, 1.0);\n"
"    gl_Position = uVP * vec4(vWorldPos, 1.0);\n"
"}\n";

static const char* SPHERE_FS_SRC =
"#version 330 core\n"
"in vec3 vNormal;\n"
"in vec3 vWorldPos;\n"
"in vec4 vLightSpacePos;\n"
"out vec4 FragColor;\n"
"uniform vec3 uColor;\n"
"uniform vec3 uLightDir;\n"
"uniform vec3 uCamPos;\n"
"uniform sampler2D uShadowMap;\n"
"uniform int uShadowsOn;\n"
"uniform int uUnlit;\n"
"\n"
"float sampleShadow(vec4 lsPos, vec3 N, vec3 L) {\n"
"    if (uShadowsOn == 0) return 1.0;\n"
"    vec3 proj = lsPos.xyz / lsPos.w;\n"
"    proj = proj * 0.5 + 0.5;\n"
"    if (proj.z > 1.0 || proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0) return 1.0;\n"
"    float bias = max(0.0022 * (1.0 - max(dot(N, L), 0.0)), 0.0009);\n"
"    vec2 texelSize = 1.0 / vec2(textureSize(uShadowMap, 0));\n"
"    float sum = 0.0;\n"
"    for (int x = -1; x <= 1; ++x) {\n"
"        for (int y = -1; y <= 1; ++y) {\n"
"            float d = texture(uShadowMap, proj.xy + vec2(x, y) * texelSize).r;\n"
"            sum += (proj.z - bias > d) ? 0.0 : 1.0;\n"
"        }\n"
"    }\n"
"    return sum / 9.0;\n"
"}\n"
"\n"
"void main() {\n"
"    if (uUnlit != 0) {\n"
"        FragColor = vec4(uColor, 1.0);\n"
"        return;\n"
"    }\n"
"    vec3 N = normalize(vNormal);\n"
"    vec3 L = normalize(uLightDir);\n"
"    vec3 V = normalize(uCamPos - vWorldPos);\n"
"    vec3 H = normalize(L + V);\n"
"\n"
"    float shadow = sampleShadow(vLightSpacePos, N, L);\n"
"    vec3 hemiAmb = mix(vec3(0.16, 0.16, 0.18), vec3(0.32, 0.34, 0.38), N.y * 0.5 + 0.5);\n"
"    float diff = max(dot(N, L), 0.0) * shadow;\n"
"    float spec = pow(max(dot(N, H), 0.0), 48.0) * 0.42 * shadow;\n"
"    float rim  = pow(1.0 - max(dot(N, V), 0.0), 3.0) * 0.22;\n"
"\n"
"    vec3 shaded = uColor * (hemiAmb + diff * 0.82) + vec3(1.0, 0.99, 0.97) * spec + vec3(0.75, 0.78, 0.82) * rim;\n"
"    FragColor = vec4(shaded, 1.0);\n"
"}\n";

// -----------------------------------------------------------------------------
// 6. Batched Per-Vertex Colored Line Shader
// -----------------------------------------------------------------------------
static const char* LINE_VS_SRC =
"#version 330 core\n"
"layout(location = 0) in vec3 aPos;\n"
"layout(location = 1) in vec4 aColor;\n"
"uniform mat4 uViewProj;\n"
"out vec4 vColor;\n"
"void main() {\n"
"    vColor = aColor;\n"
"    gl_Position = uViewProj * vec4(aPos, 1.0);\n"
"}\n";

static const char* LINE_FS_SRC =
"#version 330 core\n"
"in vec4 vColor;\n"
"out vec4 FragColor;\n"
"void main() {\n"
"    FragColor = vColor;\n"
"}\n";

// -----------------------------------------------------------------------------
// Shader Compilation Helper
// -----------------------------------------------------------------------------
static GLuint compile_shader(GLenum type, const char* src, const char* debug_name) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);

    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(s, sizeof(log), NULL, log);
        fprintf(stderr, "[Renderer] Shader compile error (%s):\n%s\n", debug_name, log);
    }
    return s;
}

static GLuint compile_program(const char* vs_src, const char* fs_src, const char* name) {
    GLuint vs = compile_shader(GL_VERTEX_SHADER, vs_src, name);
    GLuint fs = compile_shader(GL_FRAGMENT_SHADER, fs_src, name);

    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);

    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(program, sizeof(log), NULL, log);
        fprintf(stderr, "[Renderer] Program link error (%s):\n%s\n", name, log);
    }

    glDeleteShader(vs);
    glDeleteShader(fs);
    return program;
}

bool renderer_init(renderer_t* r) {
    memset(r, 0, sizeof(*r));

    r->light_dir        = vector3_norm((vector3_t){ 0.52f, 1.00f, 0.44f });
    r->heatmap_enabled  = false;
    r->show_pins        = true;
    r->shadow_fbo_ready = true;

    glEnable(GL_MULTISAMPLE);
    glEnable(GL_DEPTH_TEST);

    // 1. Sky pass
    r->sky_program         = compile_program(SKY_VS_SRC, SKY_FS_SRC, "sky");
    r->u_sky_cam_fwd_loc   = glGetUniformLocation(r->sky_program, "uCamFwd");
    r->u_sky_cam_right_loc = glGetUniformLocation(r->sky_program, "uCamRight");
    r->u_sky_cam_up_loc    = glGetUniformLocation(r->sky_program, "uCamUp");
    r->u_sky_aspect_loc    = glGetUniformLocation(r->sky_program, "uAspect");
    r->u_sky_light_dir_loc = glGetUniformLocation(r->sky_program, "uLightDir");
    glGenVertexArrays(1, &r->empty_vao);

    // 2. Shadow FBO (2048x2048 depth map)
    r->shadow_program         = compile_program(SHADOW_VS_SRC, SHADOW_FS_SRC, "shadow");
    r->u_shadow_light_vp_loc  = glGetUniformLocation(r->shadow_program, "uLightVP");
    r->u_shadow_offset_loc    = glGetUniformLocation(r->shadow_program, "uOffset");
    r->u_shadow_scale_loc     = glGetUniformLocation(r->shadow_program, "uScale");

    glGenFramebuffers(1, &r->shadow_fbo);
    glGenTextures(1, &r->shadow_depth_tex);
    glBindTexture(GL_TEXTURE_2D, r->shadow_depth_tex);
    glTexImage2D(
        GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24,
        SHADOW_MAP_SIZE, SHADOW_MAP_SIZE, 0,
        GL_DEPTH_COMPONENT, GL_FLOAT, NULL
    );
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    float border_white[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border_white);

    glBindFramebuffer(GL_FRAMEBUFFER, r->shadow_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, r->shadow_depth_tex, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        fprintf(stderr, "[Renderer] Warning: Shadow FBO incomplete, disabling shadows.\n");
        r->shadow_fbo_ready = false;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // 3. Studio Ground Floor (always active with grid & soft shadows)
    r->ground_program          = compile_program(GROUND_VS_SRC, GROUND_FS_SRC, "ground");
    r->u_ground_vp_loc         = glGetUniformLocation(r->ground_program, "uVP");
    r->u_ground_light_vp_loc   = glGetUniformLocation(r->ground_program, "uLightVP");
    r->u_ground_light_dir_loc  = glGetUniformLocation(r->ground_program, "uLightDir");
    r->u_ground_shadow_map_loc = glGetUniformLocation(r->ground_program, "uShadowMap");
    r->u_ground_shadows_on_loc = glGetUniformLocation(r->ground_program, "uShadowsOn");
    r->u_ground_y_loc          = glGetUniformLocation(r->ground_program, "uGroundY");

    const float S = 14.0f;
    float ground_verts[12] = {
        -S, -S,   S, -S,   S,  S,
        -S, -S,   S,  S,  -S,  S
    };
    glGenVertexArrays(1, &r->ground_vao);
    glGenBuffers(1, &r->ground_vbo);
    glBindVertexArray(r->ground_vao);
    glBindBuffer(GL_ARRAY_BUFFER, r->ground_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(ground_verts), ground_verts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glBindVertexArray(0);

    // 4. High-res Sphere (40x40)
    r->sphere_shader_program   = compile_program(SPHERE_VS_SRC, SPHERE_FS_SRC, "sphere");
    r->u_sphere_vp_loc         = glGetUniformLocation(r->sphere_shader_program, "uVP");
    r->u_sphere_light_vp_loc   = glGetUniformLocation(r->sphere_shader_program, "uLightVP");
    r->u_sphere_offset_loc     = glGetUniformLocation(r->sphere_shader_program, "uOffset");
    r->u_sphere_scale_loc      = glGetUniformLocation(r->sphere_shader_program, "uScale");
    r->u_sphere_color_loc      = glGetUniformLocation(r->sphere_shader_program, "uColor");
    r->u_sphere_light_dir_loc  = glGetUniformLocation(r->sphere_shader_program, "uLightDir");
    r->u_sphere_cam_pos_loc    = glGetUniformLocation(r->sphere_shader_program, "uCamPos");
    r->u_sphere_shadow_map_loc = glGetUniformLocation(r->sphere_shader_program, "uShadowMap");
    r->u_sphere_shadows_on_loc = glGetUniformLocation(r->sphere_shader_program, "uShadowsOn");
    r->u_sphere_unlit_loc      = glGetUniformLocation(r->sphere_shader_program, "uUnlit");

    const int rings = 40, sectors = 40;
    int num_s_verts = (rings + 1) * (sectors + 1);
    float* s_verts = (float*)malloc(num_s_verts * 3 * sizeof(float));
    r->sphere_index_count = rings * sectors * 6;
    unsigned int* s_indices = (unsigned int*)malloc(r->sphere_index_count * sizeof(unsigned int));

    if (!s_verts || !s_indices) {
        free(s_verts);
        free(s_indices);
        return false;
    }

    int v_idx = 0;
    for (int ring = 0; ring <= rings; ++ring) {
        float phi = R_PI * (float)ring / (float)rings;
        for (int s = 0; s <= sectors; ++s) {
            float theta = 2.0f * R_PI * (float)s / (float)sectors;
            s_verts[v_idx++] = sinf(phi) * cosf(theta);
            s_verts[v_idx++] = cosf(phi);
            s_verts[v_idx++] = sinf(phi) * sinf(theta);
        }
    }

    int i_idx = 0;
    for (int ring = 0; ring < rings; ++ring) {
        for (int s = 0; s < sectors; ++s) {
            int cur  = ring * (sectors + 1) + s;
            int next = cur + sectors + 1;
            s_indices[i_idx++] = cur;     s_indices[i_idx++] = next; s_indices[i_idx++] = cur + 1;
            s_indices[i_idx++] = cur + 1; s_indices[i_idx++] = next; s_indices[i_idx++] = next + 1;
        }
    }

    glGenVertexArrays(1, &r->sphere_vao);
    glGenBuffers(1, &r->sphere_vbo);
    glGenBuffers(1, &r->sphere_ebo);
    glBindVertexArray(r->sphere_vao);
    glBindBuffer(GL_ARRAY_BUFFER, r->sphere_vbo);
    glBufferData(GL_ARRAY_BUFFER, num_s_verts * 3 * sizeof(float), s_verts, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, r->sphere_ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, r->sphere_index_count * sizeof(unsigned int), s_indices, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glBindVertexArray(0);

    free(s_verts);
    free(s_indices);

    // 5. Batched Indexed Cloth Mesh Buffers
    r->cloth_program          = compile_program(CLOTH_VS_SRC, CLOTH_FS_SRC, "cloth");
    r->u_cloth_vp_loc         = glGetUniformLocation(r->cloth_program, "uVP");
    r->u_cloth_light_vp_loc   = glGetUniformLocation(r->cloth_program, "uLightVP");
    r->u_cloth_light_dir_loc  = glGetUniformLocation(r->cloth_program, "uLightDir");
    r->u_cloth_cam_pos_loc    = glGetUniformLocation(r->cloth_program, "uCamPos");
    r->u_cloth_heatmap_loc    = glGetUniformLocation(r->cloth_program, "uHeatmap");
    r->u_cloth_shadow_map_loc = glGetUniformLocation(r->cloth_program, "uShadowMap");
    r->u_cloth_shadows_on_loc = glGetUniformLocation(r->cloth_program, "uShadowsOn");

    int max_cloth_verts   = CLOTH_MAX_RES * CLOTH_MAX_RES;
    int max_cloth_indices = (CLOTH_MAX_RES - 1) * (CLOTH_MAX_RES - 1) * 6;
    r->cloth_cpu_verts    = (cloth_vertex_t*)malloc(sizeof(cloth_vertex_t) * max_cloth_verts);
    r->cloth_cpu_indices  = (unsigned int*)malloc(sizeof(unsigned int) * max_cloth_indices);
    if (!r->cloth_cpu_verts || !r->cloth_cpu_indices) {
        return false;
    }

    glGenVertexArrays(1, &r->cloth_vao);
    glGenBuffers(1, &r->cloth_vbo);
    glGenBuffers(1, &r->cloth_ebo);

    glBindVertexArray(r->cloth_vao);
    glBindBuffer(GL_ARRAY_BUFFER, r->cloth_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(cloth_vertex_t) * max_cloth_verts, NULL, GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, r->cloth_ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(unsigned int) * max_cloth_indices, NULL, GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(cloth_vertex_t), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(cloth_vertex_t), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(cloth_vertex_t), (void*)(6 * sizeof(float)));
    glBindVertexArray(0);

    // 6. Batched Line Renderer
    r->line_shader_program = compile_program(LINE_VS_SRC, LINE_FS_SRC, "line");
    r->u_line_view_proj_loc = glGetUniformLocation(r->line_shader_program, "uViewProj");

    glGenVertexArrays(1, &r->line_vao);
    glGenBuffers(1, &r->line_vbo);
    glBindVertexArray(r->line_vao);
    glBindBuffer(GL_ARRAY_BUFFER, r->line_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(r->line_cpu_verts), NULL, GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(line_vertex_t), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(line_vertex_t), (void*)(3 * sizeof(float)));
    glBindVertexArray(0);

    return true;
}

void renderer_cleanup(renderer_t* r) {
    if (!r) return;

    free(r->cloth_cpu_verts);
    free(r->cloth_cpu_indices);
    r->cloth_cpu_verts   = NULL;
    r->cloth_cpu_indices = NULL;

    if (r->empty_vao)  glDeleteVertexArrays(1, &r->empty_vao);
    if (r->ground_vao) glDeleteVertexArrays(1, &r->ground_vao);
    if (r->ground_vbo) glDeleteBuffers(1, &r->ground_vbo);

    if (r->sphere_vao) glDeleteVertexArrays(1, &r->sphere_vao);
    if (r->sphere_vbo) glDeleteBuffers(1, &r->sphere_vbo);
    if (r->sphere_ebo) glDeleteBuffers(1, &r->sphere_ebo);

    if (r->cloth_vao)  glDeleteVertexArrays(1, &r->cloth_vao);
    if (r->cloth_vbo)  glDeleteBuffers(1, &r->cloth_vbo);
    if (r->cloth_ebo)  glDeleteBuffers(1, &r->cloth_ebo);

    if (r->line_vao)   glDeleteVertexArrays(1, &r->line_vao);
    if (r->line_vbo)   glDeleteBuffers(1, &r->line_vbo);

    if (r->shadow_depth_tex) glDeleteTextures(1, &r->shadow_depth_tex);
    if (r->shadow_fbo)       glDeleteFramebuffers(1, &r->shadow_fbo);

    if (r->sky_program)           glDeleteProgram(r->sky_program);
    if (r->shadow_program)        glDeleteProgram(r->shadow_program);
    if (r->ground_program)        glDeleteProgram(r->ground_program);
    if (r->sphere_shader_program) glDeleteProgram(r->sphere_shader_program);
    if (r->cloth_program)         glDeleteProgram(r->cloth_program);
    if (r->line_shader_program)   glDeleteProgram(r->line_shader_program);
}

void renderer_upload_cloth_mesh(renderer_t* r, const cloth_sim_t* sim) {
    if (!r || !sim || !sim->particles) return;

    int w = sim->grid_w;
    int h = sim->grid_h;
    int num_v = sim->num_particles;

    for (int i = 0; i < num_v; ++i) {
        const particle_t* p = &sim->particles[i];
        r->cloth_cpu_verts[i] = (cloth_vertex_t){
            p->curr_position.x, p->curr_position.y, p->curr_position.z,
            p->normal.x,        p->normal.y,        p->normal.z,
            p->strain
        };
    }

    int idx_count = 0;
    for (int z = 0; z < h - 1; ++z) {
        for (int x = 0; x < w - 1; ++x) {
            unsigned int i00 = (unsigned int)(z * w + x);
            unsigned int i10 = (unsigned int)(z * w + x + 1);
            unsigned int i11 = (unsigned int)((z + 1) * w + x + 1);
            unsigned int i01 = (unsigned int)((z + 1) * w + x);

            r->cloth_cpu_indices[idx_count++] = i00;
            r->cloth_cpu_indices[idx_count++] = i01;
            r->cloth_cpu_indices[idx_count++] = i11;

            r->cloth_cpu_indices[idx_count++] = i00;
            r->cloth_cpu_indices[idx_count++] = i11;
            r->cloth_cpu_indices[idx_count++] = i10;
        }
    }

    r->cloth_active_index_count = idx_count;

    glBindVertexArray(r->cloth_vao);
    glBindBuffer(GL_ARRAY_BUFFER, r->cloth_vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(cloth_vertex_t) * num_v, r->cloth_cpu_verts);
    if (idx_count > 0) {
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, r->cloth_ebo);
        glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, 0, sizeof(unsigned int) * idx_count, r->cloth_cpu_indices);
    }
    glBindVertexArray(0);
}

static void flush_lines(renderer_t* r, const float* view_proj) {
    if (r->line_vert_count == 0) return;

    glUseProgram(r->line_shader_program);
    glUniformMatrix4fv(r->u_line_view_proj_loc, 1, GL_FALSE, view_proj);

    glBindVertexArray(r->line_vao);
    glBindBuffer(GL_ARRAY_BUFFER, r->line_vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(line_vertex_t) * r->line_vert_count, r->line_cpu_verts);
    glDrawArrays(GL_LINES, 0, r->line_vert_count);
    glBindVertexArray(0);

    r->line_vert_count = 0;
}

static void push_line(
    renderer_t* r,
    vector3_t a, vector3_t b,
    float cr, float cg, float cb, float ca,
    const float* view_proj) {

    if (r->line_vert_count + 2 > LINE_BATCH_MAX_VERTS) {
        flush_lines(r, view_proj);
    }
    r->line_cpu_verts[r->line_vert_count++] = (line_vertex_t){ a.x, a.y, a.z, cr, cg, cb, ca };
    r->line_cpu_verts[r->line_vert_count++] = (line_vertex_t){ b.x, b.y, b.z, cr, cg, cb, ca };
}

static void draw_lit_sphere(
    renderer_t* r,
    vector3_t pos, float radius,
    float cr, float cg, float cb,
    bool unlit,
    const camera_t* cam) {

    glUseProgram(r->sphere_shader_program);
    glUniformMatrix4fv(r->u_sphere_vp_loc, 1, GL_FALSE, cam->view_proj_matrix);
    glUniformMatrix4fv(r->u_sphere_light_vp_loc, 1, GL_FALSE, r->light_vp_matrix);
    glUniform3f(r->u_sphere_offset_loc, pos.x, pos.y, pos.z);
    glUniform1f(r->u_sphere_scale_loc, radius);
    glUniform3f(r->u_sphere_color_loc, cr, cg, cb);
    glUniform3f(r->u_sphere_light_dir_loc, r->light_dir.x, r->light_dir.y, r->light_dir.z);
    glUniform3f(r->u_sphere_cam_pos_loc, cam->position.x, cam->position.y, cam->position.z);
    glUniform1i(r->u_sphere_shadow_map_loc, 1);
    glUniform1i(r->u_sphere_shadows_on_loc, r->shadow_fbo_ready ? 1 : 0);
    glUniform1i(r->u_sphere_unlit_loc, unlit ? 1 : 0);

    glBindVertexArray(r->sphere_vao);
    glDrawElements(GL_TRIANGLES, r->sphere_index_count, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}

static void compute_light_space_matrix(renderer_t* r) {
    vector3_t focus = { 0.0f, 0.45f, 0.0f };
    vector3_t eye   = vector3_add(focus, vector3_mul(r->light_dir, 4.2f));
    float l_view[16], l_proj[16];
    mat4_look_at(l_view, eye, focus, (vector3_t){ 0.0f, 1.0f, 0.0f });
    mat4_ortho(l_proj, -2.3f, 2.3f, -2.3f, 2.3f, 0.4f, 9.0f);
    mat4_multiply(r->light_vp_matrix, l_proj, l_view);
}

void renderer_render_scene(
    renderer_t* r,
    const cloth_sim_t* sim,
    const camera_t* cam,
    render_mode_t mode,
    int hovered_id,
    int grabbed_id,
    int fb_width,
    int fb_height) {

    if (!r || !sim || !cam || fb_width <= 0 || fb_height <= 0) return;

    renderer_upload_cloth_mesh(r, sim);
    compute_light_space_matrix(r);

    // -------------------------------------------------------------------------
    // Pass 1: Directional Shadow Map (always on)
    // -------------------------------------------------------------------------
    if (r->shadow_fbo_ready && r->shadow_fbo) {
        glBindFramebuffer(GL_FRAMEBUFFER, r->shadow_fbo);
        glViewport(0, 0, SHADOW_MAP_SIZE, SHADOW_MAP_SIZE);
        glClear(GL_DEPTH_BUFFER_BIT);

        glEnable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(1.8f, 4.0f);

        glUseProgram(r->shadow_program);
        glUniformMatrix4fv(r->u_shadow_light_vp_loc, 1, GL_FALSE, r->light_vp_matrix);

        if (r->cloth_active_index_count > 0) {
            glUniform3f(r->u_shadow_offset_loc, 0.0f, 0.0f, 0.0f);
            glUniform1f(r->u_shadow_scale_loc, 1.0f);
            glBindVertexArray(r->cloth_vao);
            glDrawElements(GL_TRIANGLES, r->cloth_active_index_count, GL_UNSIGNED_INT, 0);
            glBindVertexArray(0);
        }

        if (sim->sphere_enabled) {
            glUniform3f(
                r->u_shadow_offset_loc,
                sim->sphere.curr_position.x,
                sim->sphere.curr_position.y,
                sim->sphere.curr_position.z
            );
            glUniform1f(r->u_shadow_scale_loc, sim->sphere.radius);
            glBindVertexArray(r->sphere_vao);
            glDrawElements(GL_TRIANGLES, r->sphere_index_count, GL_UNSIGNED_INT, 0);
            glBindVertexArray(0);
        }

        glDisable(GL_POLYGON_OFFSET_FILL);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    // -------------------------------------------------------------------------
    // Pass 2: Main Viewport Sky, Ground, Cloth, Obstacles & Gizmos
    // -------------------------------------------------------------------------
    glViewport(0, 0, fb_width, fb_height);
    glClearColor(0.09f, 0.09f, 0.10f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, r->shadow_depth_tex);

    // 2a. Neutral Studio Sky Gradient
    glDepthMask(GL_FALSE);
    glDisable(GL_DEPTH_TEST);
    glUseProgram(r->sky_program);
    glUniform3f(r->u_sky_cam_fwd_loc,   cam->forward.x, cam->forward.y, cam->forward.z);
    glUniform3f(r->u_sky_cam_right_loc, cam->right.x,   cam->right.y,   cam->right.z);
    glUniform3f(r->u_sky_cam_up_loc,    cam->up.x,      cam->up.y,      cam->up.z);
    glUniform1f(r->u_sky_aspect_loc,    cam->aspect);
    glUniform3f(r->u_sky_light_dir_loc, r->light_dir.x, r->light_dir.y, r->light_dir.z);
    glBindVertexArray(r->empty_vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);

    // 2b. Studio Ground Floor + Grid (always active)
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(r->ground_program);
    glUniformMatrix4fv(r->u_ground_vp_loc, 1, GL_FALSE, cam->view_proj_matrix);
    glUniformMatrix4fv(r->u_ground_light_vp_loc, 1, GL_FALSE, r->light_vp_matrix);
    glUniform3f(r->u_ground_light_dir_loc, r->light_dir.x, r->light_dir.y, r->light_dir.z);
    glUniform1i(r->u_ground_shadow_map_loc, 1);
    glUniform1i(r->u_ground_shadows_on_loc, r->shadow_fbo_ready ? 1 : 0);
    glUniform1f(r->u_ground_y_loc, sim->ground_y);

    glBindVertexArray(r->ground_vao);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
    glDisable(GL_BLEND);

    // 2c. Solid Shaded Cloth Mesh (Plain Light Gray or Stress Heatmap)
    if ((mode == RENDER_MODE_CLOTH || mode == RENDER_MODE_HYBRID) && r->cloth_active_index_count > 0) {
        glDisable(GL_CULL_FACE);
        if (mode == RENDER_MODE_HYBRID) {
            glEnable(GL_POLYGON_OFFSET_FILL);
            glPolygonOffset(1.0f, 1.0f);
        }

        glUseProgram(r->cloth_program);
        glUniformMatrix4fv(r->u_cloth_vp_loc, 1, GL_FALSE, cam->view_proj_matrix);
        glUniformMatrix4fv(r->u_cloth_light_vp_loc, 1, GL_FALSE, r->light_vp_matrix);
        glUniform3f(r->u_cloth_light_dir_loc, r->light_dir.x, r->light_dir.y, r->light_dir.z);
        glUniform3f(r->u_cloth_cam_pos_loc, cam->position.x, cam->position.y, cam->position.z);
        glUniform1i(r->u_cloth_heatmap_loc, r->heatmap_enabled ? 1 : 0);
        glUniform1i(r->u_cloth_shadow_map_loc, 1);
        glUniform1i(r->u_cloth_shadows_on_loc, r->shadow_fbo_ready ? 1 : 0);

        glBindVertexArray(r->cloth_vao);
        glDrawElements(GL_TRIANGLES, r->cloth_active_index_count, GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);

        if (mode == RENDER_MODE_HYBRID) {
            glDisable(GL_POLYGON_OFFSET_FILL);
        }
    }

    // 2d. Batched Grid Overlay / Wireframe Network & Curtain Rod
    r->line_vert_count = 0;
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    if (mode == RENDER_MODE_HYBRID || mode == RENDER_MODE_WIREFRAME) {
        for (int i = 0; i < sim->num_constraints; ++i) {
            const constraint_t* c = &sim->constraints[i];
            if (!c->is_active) continue;
            if (mode == RENDER_MODE_HYBRID && c->type != CONSTRAINT_STRUCTURAL) continue;
            if (mode == RENDER_MODE_WIREFRAME && c->type == CONSTRAINT_BENDING) continue;

            float cr, cg, cb, ca;
            if (mode == RENDER_MODE_HYBRID) {
                cr = 0.22f; cg = 0.23f; cb = 0.25f; ca = 0.35f;
            } else {
                float s = cloth_constraint_strain(c) * 1.6f;
                if (s > 1.0f) s = 1.0f;
                if (r->heatmap_enabled) {
                    cr = 0.72f + 0.24f * s;
                    cg = 0.74f - 0.50f * s;
                    cb = 0.76f - 0.58f * s;
                    ca = (c->type == CONSTRAINT_STRUCTURAL) ? 0.90f : 0.40f;
                } else {
                    cr = 0.78f; cg = 0.80f; cb = 0.82f;
                    ca = (c->type == CONSTRAINT_STRUCTURAL) ? 0.85f : 0.35f;
                }
            }

            push_line(r, c->a->curr_position, c->b->curr_position, cr, cg, cb, ca, cam->view_proj_matrix);
        }
    }

    if (sim->preset == SCENE_HANGING_CURTAIN) {
        float half_w = sim->cloth_width * 0.5f + 0.08f;
        vector3_t rod_l = { -half_w, 1.30f, 0.0f };
        vector3_t rod_r = {  half_w, 1.30f, 0.0f };
        push_line(r, rod_l, rod_r, 0.72f, 0.74f, 0.76f, 0.85f, cam->view_proj_matrix);
    }

    flush_lines(r, cam->view_proj_matrix);
    glDisable(GL_BLEND);

    // 2e. Particle Spheres (Wireframe mode) & Pin / Hover / Grab Gizmos
    if (mode == RENDER_MODE_WIREFRAME) {
        for (int i = 0; i < sim->num_particles; ++i) {
            const particle_t* p = &sim->particles[i];
            if (p->is_fixed) continue;
            draw_lit_sphere(r, p->curr_position, p->radius * 0.75f, 0.82f, 0.83f, 0.85f, false, cam);
        }
    }

    if (r->show_pins) {
        for (int i = 0; i < sim->num_particles; ++i) {
            const particle_t* p = &sim->particles[i];
            if (p->is_fixed) {
                draw_lit_sphere(r, p->curr_position, 0.017f, 0.94f, 0.72f, 0.24f, false, cam);
            }
        }
    }

    int active_particle = (grabbed_id >= 0) ? grabbed_id : hovered_id;
    if (active_particle >= 0 && active_particle < sim->num_particles) {
        vector3_t pos = sim->particles[active_particle].curr_position;
        if (grabbed_id >= 0) {
            draw_lit_sphere(r, pos, 0.022f, 0.96f, 0.96f, 0.96f, true, cam);
        } else {
            draw_lit_sphere(r, pos, 0.019f, 0.84f, 0.84f, 0.86f, true, cam);
        }
    }

    // 2f. Obstacle Sphere
    if (sim->sphere_enabled) {
        float sr = sim->sphere.color_r / 255.0f;
        float sg = sim->sphere.color_g / 255.0f;
        float sb = sim->sphere.color_b / 255.0f;
        if (grabbed_id == -2) {
            sr = 0.45f; sg = 0.85f; sb = 0.70f;
        } else if (hovered_id == -2) {
            sr = 0.35f; sg = 0.74f; sb = 0.96f;
        }
        draw_lit_sphere(r, sim->sphere.curr_position, sim->sphere.radius, sr, sg, sb, false, cam);
    }

    glActiveTexture(GL_TEXTURE0);
}