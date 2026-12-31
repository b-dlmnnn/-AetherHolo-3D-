# AetherHolo-3D

Real-time **60 FPS Spatial Hologram & 3D Hand/Eye Tracking Engine** built in **C++17**, **Objective-C++ (Apple Vision Neural Engine)**, **OpenCV**, and **OpenGL / GLSL** for **Surgical Visualization, Robotics, and Autonomous Systems**.

![AetherHolo-3D Surgical Visualization Demo](assets/demo.png)

## Overview
`AetherHolo-3D` implements a low-latency **Head-Coupled Perspective (Off-Axis Projection)** pipeline coupled with 21-joint hand articulation and iris/eye tracking on macOS. Computer vision inference runs asynchronously on the Apple Neural Engine via Objective-C++ bridging, keeping the main OpenGL/Raylib rendering loop decoupled and deterministic.

## Measured Performance
Benchmarked on Apple Silicon (M-series, 1280×800 viewport, live 640×480 camera stream):
* **Render Loop:** `59–60 FPS` (decoupled from camera I/O via mutex-guarded atomic state)
* **Apple Neural Engine Inference:** `~8.5–19 ms` per frame (eye/iris + dual 21-joint hand landmarks)
* **Filtering:** Speed-adaptive **One-Euro filtering** applied to 3D head/eye coordinates and hand kinematics to eliminate tracking jitter
* **On-Device Speech Recognition:** Offline macOS `Speech.framework` / `AVAudioEngine` command pipeline with real-time dispatch-to-render latency (`ms`) telemetry

## Controls & Modes
* **`[1]` Turbine Assembly** | **`[2]` Medical Anatomy (`TAB`: Cardiac / Neuro)** | **`[3]` Radar Array**
* **`[E]` Endoscopic Fly-In:** Smoothly transitions the camera inside cardiac chambers / anatomical structures with camera-mounted endoscopic lighting
* **`[H]`:** Toggle HUD overlay for pure spatial display
* **Voice Commands (Offline):** `"Heart"` / `"Brain"` (organ switch), `"Reset"` (reset view), `"HUD"` / `"Hide"` (toggle overlay)
* **Spatial & Mouse Controls:** Hand pinch-to-rotate, open-finger spread to explode, mouse orbit & scroll zoom (`0.45x–6.50x`), `[SPACE]` reset

## Build & Run (macOS)
```bash
brew install cmake raylib opencv
mkdir -p build && cd build
cmake .. && make -j
./AetherHolo
```
*(Anatomical reference meshes derived from NIH 3D Print Exchange `3DPX-001549` and `3DPX-001614`; off-axis projection, GLSL subsurface/slicing shaders, and Apple Neural Engine tracking engineered from scratch in C++17 / Objective-C++.)*
