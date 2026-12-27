# AetherHolo-3D

Real-time **60 FPS Spatial Hologram & 3D Hand/Eye Tracking Engine** built in **C++17**, **Objective-C++ (Apple Vision Neural Engine)**, **OpenCV**, and **OpenGL / GLSL**.

![AetherHolo-3D Live Demo](assets/demo.png)

## Overview
`AetherHolo-3D` implements a low-latency **Head-Coupled Perspective (Off-Axis Projection)** pipeline coupled with 21-joint hand articulation and iris/eye tracking on macOS. Computer vision inference runs asynchronously on the Apple Neural Engine via Objective-C++ bridging, keeping the main OpenGL/Raylib rendering loop decoupled and deterministic.

## Measured Performance
Benchmarked on Apple Silicon (M-series, 1280×800 viewport, live 640×480 camera stream):
* **Render Loop:** `59–60 FPS` (decoupled from camera I/O via mutex-guarded atomic state)
* **Apple Neural Engine Inference:** `~19.3 ms` per frame (eye/iris + dual 21-joint hand landmarks)
* **Filtering:** Speed-adaptive **One-Euro filtering** applied to 3D head/eye coordinates and hand kinematics to eliminate tracking jitter

## Architecture & Controls
* **Off-Axis Frustum Projection:** Dynamically computes asymmetric projection matrices (`RL_PROJECTION`) from real-time 3D eye coordinates `(X, Y, Z)` to create window-like spatial parallax.
* **Custom GLSL Hologram Shaders:** Fresnel rim lighting, scanline modulation, and state-reactive color transitions (Cyan idle, Gold active pinch/grab, Red/Green inspection modes).
* **Multimodal Interaction:**
  * **Hand Tracking:** Single-hand pinch-to-rotate, open-finger / two-hand spread to explode sub-assemblies.
  * **Mouse & Keyboard:** Left-click drag to orbit, scroll wheel to zoom (`0.45x–2.20x`), `[1]` Turbine, `[2]` Medical Heart, `[3]` Tactical Radar, `[SPACE]` Reset view.

## Build & Run (macOS)

### Prerequisites
```bash
brew install cmake raylib opencv
```

### Compile & Execute
```bash
mkdir -p build && cd build
cmake .. && make -j
./AetherHolo
```
*(Grant camera permissions on first launch to enable live eye and hand tracking.)*
