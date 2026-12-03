# MeshViewer

A desktop 3D mesh viewer built with **C++17, SDL3, Dear ImGui and CUDA**.

It loads Wavefront `.obj` models and draws them as a **wireframe** (the model's edge list plus vertex dots) using a hand-written transformation and projection pipeline. Vertices can be processed on the CPU or with a CUDA kernel, and a built-in benchmark compares the two.

## What the renderer does (and does not do)

The renderer draws the model's **edge list** as 2D lines with SDL. It is a see-through wireframe.

Implemented:

- Wavefront `.obj` loading (vertices, faces, counts of `vt` and `vn`; negative indices supported)
- Custom 4x4 matrix transformations and perspective projection
- Orbit camera that always looks at the object's fixed centre (the world origin): orbit, zoom, reset view, optional automatic orbit
- Clipping: an edge that crosses the near plane is clipped (not dropped), then cut exactly to the viewport
- CPU and CUDA vertex processing
- World X/Y/Z axes, always visible
- GUI: a toolbar plus small floating Info and Settings windows
- Info window: mesh statistics, live profiler and CPU vs CUDA benchmark results (up to 500K vertices)

Not implemented (do not assume them):

- Filled triangles, back-face culling, depth buffer or any depth-based visibility
- Normals or lighting (normals and UVs are only counted for the Info window)
- Textures or painting
- Panning, model transforms or any editing (this is a viewer: navigation only moves the camera)

## Layout

The toolbar at the top has four buttons:

| Button | What it does |
|---|---|
| **Rotate** | Automatically orbits the camera around the object (off by default). Any manual navigation turns it off; press Rotate again to restart it. |
| **Compute: CPU / CUDA** | Transforms the vertices with the CPU loop or the CUDA kernel. |
| **Info** | Opens a small window at the top left with mesh information, the profiler and the benchmark. |
| **Settings** | Opens a small window listing the input of every camera control, where each can be changed. |

The 3D viewport fills the window below the toolbar; Info and Settings float over its top-left corner.

## Controls

Default inputs (all of them can be changed in **Settings**):

| Input | Action |
|---|---|
| Hold the middle mouse button and drag | Orbit around the object |
| Mouse wheel up / down | Zoom in / out |
| `Numpad 4` / `Numpad 6` | Orbit horizontally (15° steps) |
| `Numpad 8` / `Numpad 2` | Orbit vertically (15° steps, stops just short of straight up/down) |
| `Numpad .` | Reset view: look from the (1,1,1) direction, distance fitted to the model |

In **Settings**, click an input and press the new one: a mouse button for orbit, a key or wheel direction for the others (`Esc` cancels). Each control has one input. If two controls share an input, both are shown in red and the one higher in the list is used. Each row has a **Reset** button, and **Reset all** restores the defaults. The bindings are saved in `preferences.txt` inside the SDL per-user preferences folder for `MeshViewer`. The default inputs follow Blender's hotkeys; nothing else is taken from Blender.

## Coordinate system

Y is up. The world axes are drawn through the origin: X red, Y green, Z blue, with the positive halves bright and the negative halves dim.

## Benchmark

The benchmark compares end-to-end CPU and CUDA execution time, including GPU host-to-device transfers, kernel execution, and device-to-host transfers. Open **Info** and press **Run benchmark**; the window pauses while it runs, then the results table appears in the Info window. Nothing is printed to the terminal except errors (for example a missing `mesh.obj` or a CUDA failure).

The figures below were reported by the project author on their system and were not re-measured for this README: CUDA becomes competitive at around **50K vertices** and reaches approximately **2.56x end-to-end speedup at 500K vertices**. Results depend heavily on your GPU, build type and viewport size: in one Release run on the development machine the kernel alone was about 9x faster than the CPU at 500K vertices, but the full CUDA path (with transfers) was slightly slower than the CPU.

## Build

### Requirements

- C++17 compiler
- CMake
- SDL3 (expected in `ext/SDL`)
- NVIDIA CUDA Toolkit and an NVIDIA GPU (CUDA mode, benchmark and tests)
- Dear ImGui 1.91.9 is vendored in `third_party/imgui` (MIT licence, see `third_party/imgui/LICENSE.txt`)

### Build

```bash
mkdir build
cd build
cmake ..
cmake --build . --config Release
```

The program loads `mesh.obj` from the current working directory.

### Tests

`core_tests` is a dependency-free executable that checks the OBJ loader, camera, clipping (including the world-axis directions), preferences, input dispatch, the benchmark report and CPU/CUDA agreement. It does not open a window.

```bash
cmake --build . --config Release --target core_tests
ctest -C Release --output-on-failure
```
