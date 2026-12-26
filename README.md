# Cloth Simulation 3D

An interactive real-time 3D cloth physics studio built from scratch in **C17** and **OpenGL 3.3 Core**. It combines a substepped Position-Based Dynamics (Verlet) cloth solver with two-way rigid sphere interaction, real-time PCF soft shadow mapping, strain heatmap and grid overlays, and a clean monochrome immediate-mode UI.

---

## Highlights

### Physics & Interactive Simulation
- **Substepped Verlet Solver (Small-Steps PBD):** Configurable physics substeps and constraint solver iterations over three thread networks:
  - **Structural** (axial warp/weft resistance)
  - **Shear** (diagonal in-plane shear resistance)
  - **Bending** (2-hop fold stiffness for smooth, natural draping)
- **Two-Way Sphere & Floor Collisions:** Supports both kinematic (draggable/slider-positioned) and **dynamic** mass-coupled sphere collision, plus frictional studio floor collisions at any mesh resolution (`12x12` to `56x56`).
- **Three Built-In Scene Presets:**
  1. **Sphere Drape** — Cloth sheet draping over a glossy sphere onto the studio floor
  2. **Hanging Curtain** — Top-hooked pleated curtain hanging naturally under gravity
  3. **4-Corner Hammock** — Corner-anchored trampoline supporting a heavy dynamic ball

### OpenGL 3.3 Studio Renderer
- **Batched GPU Submission:** Single-draw-call indexed cloth rendering (`VAO/VBO/EBO` streaming positions, smooth normals, and per-vertex strain) plus batched per-vertex colored line rendering.
- **Real-Time Soft Shadows:** Always-on `2048x2048` directional shadow map (`GL_DEPTH_COMPONENT24` FBO) with `3x3` Percentage-Closer Filtering (PCF) casting soft shadows across cloth folds, the sphere obstacle, and the floor.
- **Clean Studio Visualization:** Plain light-gray two-sided cloth shading with optional **Grid** overlay, **Wireframe** particle/constraint mode, and live **Stress Heatmap** visualization.
- **Studio Stage:** Neutral dithered sky gradient, always-on studio floor with derivative-antialiased (`fwidth`) multi-scale grid, 4x MSAA, and High-DPI framebuffer resize support.

---

## Controls

### Mouse Interaction
| Input | Action |
| :--- | :--- |
| **Left-Click Drag** *(on cloth or sphere)* | Grab and drag cloth vertex or collision sphere in 3D |
| **Left-Click Drag** *(on empty background)* | Orbit camera |
| **Ctrl + Left-Click** *(or Pin tool)* | Pin or unpin hovered cloth vertex |
| **Right-Click Drag** *(or Alt + Left-Drag)* | Orbit camera around target |
| **Middle-Click Drag** *(or Shift + Right-Drag)* | Pan camera target |
| **Mouse Wheel** | Smoothly zoom camera in / out |

### Keyboard Shortcuts
| Key | Action |
| :--- | :--- |
| `Space` | Pause / Resume physics simulation |
| `S` | Single-step one physics frame while paused |
| `R` | Reset active cloth and obstacle positions |
| `1` – `3` | Switch scene presets (*Sphere Drape*, *Curtain*, *Hammock*) |
| `V` | Cycle view modes (*Cloth* → *Grid* → *Wire*) |
| `M` | Toggle live Stress Heatmap |
| `P` | Pin or unpin hovered / currently grabbed vertex |
| `C` | Smoothly reset camera to preset framing |
| `H` | Toggle Studio UI & HUD overlay (clean screenshot mode) |
| `Esc` | Quit application |

---

## Project Architecture

```text
Cloth Simulation 3D/
├── CMakeLists.txt                       # Cross-platform CMake build configuration (C17)
├── Cloth Simulation 3D.slnx             # Visual Studio solution
└── Cloth Simulation 3D/
    ├── main.c                           # Application entry point
    ├── include/
    │   ├── vector3.h                    # 3D vector & column-major 4x4 matrix math
    │   ├── camera.h                     # Smooth spherical orbit camera & screen-to-world raycaster
    │   ├── particle.h                   # Verlet particle state, mass, strain & forces
    │   ├── constraint.h                 # Structural, shear & bending distance constraints
    │   ├── cloth.h                      # Substepped cloth solver, collisions, picking & presets
    │   ├── renderer.h                   # OpenGL 3.3 studio shaders, PCF shadow FBO & batched meshes
    │   ├── ui.h                         # Batched OpenGL UI renderer & neutral gray MicroUI theme
    │   └── engine.h                     # Windowing, input routing, main loop & studio control panels
    ├── src/
    │   ├── vector3.c
    │   ├── camera.c
    │   ├── particle.c
    │   ├── constraint.c
    │   ├── cloth.c
    │   ├── renderer.c
    │   ├── ui.c
    │   └── engine.c
    └── external/
        ├── microui.h / microui.c        # rxi's lightweight immediate-mode UI core (MIT)
        └── atlas.inl                    # Embedded proportional bitmap font & UI icon atlas
```

---

## Building & Running

### Prerequisites
- A **C17** compiler (MSVC 2022/2026, GCC, or Clang)
- **OpenGL 3.3+** capable GPU and drivers
- **GLFW 3** (`glfw3`) and **GLAD** (`glad`)

### Option 1: Visual Studio + vcpkg (Windows)
1. Install dependencies with [vcpkg](https://github.com/microsoft/vcpkg) and enable Visual Studio integration:
   ```powershell
   vcpkg install glfw3:x64-windows glad:x64-windows
   vcpkg integrate install
   ```
2. Open `Cloth Simulation 3D.slnx` in Visual Studio and build **Release | x64** (or **Debug | x64**), or build from PowerShell via MSBuild:
   ```powershell
   msbuild "Cloth Simulation 3D.slnx" /t:Build /p:Configuration=Release /p:Platform=x64
   ```
3. Run the executable at `x64\Release\Output\Cloth Simulation 3D.exe`.

### Option 2: CMake (Windows / Linux / macOS)
Configure and build using CMake 3.16+ (passing your `vcpkg.cmake` toolchain file if dependencies are managed via vcpkg):

```powershell
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="<path-to-vcpkg>/scripts/buildsystems/vcpkg.cmake"
cmake --build build --config Release
```
