# AetherHolo-3D 🌌
**60 FPS Zero-Latency Spatial Hologram Engine with Apple Neural Engine 21-Joint Hand & Eye Tracking**

AetherHolo-3D is a hardware-accelerated spatial computing and touchless holographic visualization engine built in **C++17**, **Objective-C++ (Apple Vision Neural Engine)**, **OpenGL/Raylib**, and custom **GLSL shaders**.

## Key Features
- **Off-Axis 3D Projection (Asymmetric Frustum):** Real-time eye-center tracking dynamically updates the 3D camera frustum, creating true glasses-free parallax depth as you move your head.
- **One-Euro Adaptive Filtering:** Eliminates camera jitter while maintaining near-zero latency during rapid hand and head movements.
- **21-Joint Dual-Hand Tracking & Pinch-to-Explode:**
  - **Two-Hand Spread:** Pull hands apart to dynamically explode multi-layered 3D assemblies in mid-air.
  - **Single-Hand Pinch & Grab:** Pinch thumb and index finger to grab and rotate 3D models.
  - **Inspect Lock:** Lower your hands after exploding a model to freeze it in mid-air and inspect internal components from any angle using head tracking.
- **Custom Sci-Fi Hologram GLSL Shaders:** Fresnel rim glow, animated scanlines, additive blending, and spatial depth dust particles.

## Sector Modes
- **[1] Aerospace & Mechanical CAD:** Multi-stage jet turbine assembly with radial blade & core exploded view.
- **[2] Medical Imaging (Touchless OR):** Sterile, touchless 3D cardiac/anatomical visualization for operating rooms.
- **[3] Defense & Tactical Command:** Real-time 3D terrain elevation mesh and spatial telemetry.

## Build & Run (macOS Apple Silicon)
```bash
brew install raylib opencv cmake
cmake -B build && cmake --build build -j
./build/AetherHolo
```
