# MeshViewer — Cleanup, Profiler & Controls Guide

This document summarizes the architecture, continuous rotation control, on-screen profiler, and CPU vs CUDA performance pipeline in **MeshViewer**.

---

## 1. Controls Summary

| Key / Mouse Action | Description |
| :--- | :--- |
| **`R`** | Toggle continuous model rotation ON / OFF (maintains current angle when paused) |
| **`M`** | Toggle active compute backend between **CPU** and **CUDA (GPU)** |
| **`P`** | Toggle on-screen performance overlay (FPS, Frame Time, Transform Time, Draw Time) |
| **`B`** | Run CPU vs CUDA benchmark suite and output comparison table to console |
| **Left Click + Drag** | Natural orbit camera (both horizontal and vertical directions are intuitive) |
| **Mouse Wheel** | Smooth camera distance zoom in / out |

---

## 2. Continuous Rotation Implementation

- **State**: Controlled by `bool continuousRotation = true;` inside `rData` ([`inc/renderdata.h`](file:///c:/Comp/Cpp/3D%20Graphics/MeshViewer/inc/renderdata.h)).
- **Input**: Pressing **`R`** toggles `rd.continuousRotation = !rd.continuousRotation;` ([`src/input.cpp`](file:///c:/Comp/Cpp/3D%20Graphics/MeshViewer/src/input.cpp)).
- **Update Loop**: In [`SDLApp::Update()`](file:///c:/Comp/Cpp/3D%20Graphics/MeshViewer/src/win.cpp), the rotation is updated only when the flag is true:
  ```cpp
  if (renData.continuousRotation) {
      float dt = (renData.frameTimeMs > 0.0f) ? (renData.frameTimeMs / 1000.0f) : (1.0f / 60.0f);
      renData.modelTransform.rotation.y += 30.0f * dt;
  }
  ```
  This guarantees **frame-rate independent continuous rotation** without resetting the current model angle when paused.

---

## 3. On-Screen Overlay & Profiling

- **Mode Indicator**: Always visible in top-left (`Mode: CPU` or `Mode: CUDA`).
- **Profiler (`P`)**: Renders debug text directly onto the SDL canvas via `SDL_RenderDebugTextFormat()` with no external font dependencies:
  - `FPS: ...`
  - `Frame Time: ... ms`
  - `Transform: ... ms`
  - `Draw: ... ms`
- **Benchmark Suite (`B`)**: Runs 50 iterations on CPU and GPU across multiple workload sizes and displays a clean ASCII comparison table in the console.
