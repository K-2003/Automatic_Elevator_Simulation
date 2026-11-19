# Auto# SmartLift 3D — OpenGL / GLU Digital Twin Elevator Simulation

An interactive 3D elevator simulation and digital twin dashboard built in C++ using **OpenGL**, **GLU**, and **FreeGLUT**. The project models a 5-floor elevator shaft with real-time 3D lighting, sliding doors, interactive camera orbit controls, safety fault simulations, and live diagnostic telemetry.

---

## Features

- **True 3D Perspective & Lighting**: Uses `gluPerspective`, `gluLookAt`, and OpenGL lighting (`GL_LIGHT0`) to render a 5-floor wireframe shaft, guide rails, overhead cable, and shaded 3D cabin.
- **Interactive Camera Orbit**: Click and drag anywhere in the window to rotate the 3D view around the elevator shaft in real time.
- **Automated 5-Trip Cycle**: Single-clicking the viewport launches an automatic 5-trip up-and-down demonstration cycle with timed door boarding intervals.
- **Smart Navigation & Control Modes**:
  - **Travel Modes**: Switch between `NORMAL`, `ECO SAVER`, and `EXPRESS` speeds.
  - **Cabin Modes**: Switch between `PASSENGER`, `VIP EXPRESS`, and `CARGO` profiles.
  - **Busy-Floor Prediction**: Dynamically predicts high-traffic floors after each trip.
- **Safety & Digital Twin Diagnostics**:
  - Live monitoring of **motor temperature**, **door cycles**, **trip count**, and **regenerative energy recovery** during downward travel.
  - Interactive simulations for **Door Obstruction**, **Weight Overload**, **Emergency Stop**, **Audible/Visual Alarm**, and **System Diagnostic Scans**.

---

## Controls

### Mouse Controls

| Action | Function |
| :--- | :--- |
| **Left-Click (Single Click)** | Start automatic **5-trip up-and-down cycle** |
| **Left-Click + Drag** | Orbit / rotate the 3D camera around the shaft |

### Keyboard Shortcuts

| Key | Function |
| :--- | :--- |
| **`1` – `5`** | Select destination floor (Floors 1 to 5) |
| **`O` / `X`** | Manually **Open** / **Close** cabin doors |
| **`M`** | Cycle Travel Mode (`NORMAL` / `ECO SAVER` / `EXPRESS`) |
| **`C`** | Cycle Cabin Mode (`PASSENGER` / `VIP EXPRESS` / `CARGO`) |
| **`P`** | Toggle Smart Busy-Floor Prediction (`ON` / `OFF`) |
| **`B`** | Toggle Door Obstruction sensor (auto-reopens doors) |
| **`L`** | Toggle Overload warning alert |
| **`A`** | Toggle Emergency Alarm (flashing red beacon + audio beep) |
| **`E`** | Toggle Emergency Stop |
| **`D`** | Run Digital Twin Diagnostic Scan & recalibrate motor temp |
| **`R`** | Reset all active alerts and faults |
| **`Q` / `Esc`** | Exit simulation |

---

## Setup & Compilation (Code::Blocks on Windows)

1. **Install FreeGLUT**:
   - Download the **FreeGLUT MinGW 32-bit** package.
   - Copy `include/GL/*.h` to your compiler's `include/GL/` directory.
   - Copy `lib/libfreeglut.a` to your compiler's `lib/` directory.
   - Copy `bin/freeglut.dll` to `C:\Windows\SysWOW64\` (or your project's output folder).
2. **Configure Linker Settings**:
   - Open the project in **Code::Blocks**.
   - Go to **Project** → **Build options...** → **Linker settings**.
   - Add the following libraries in order:
     - `freeglut`
     - `glu32`
     - `opengl32`
3. **Build & Run**:
   - Press **`Ctrl + F11`** to rebuild and launch the simulation.

---

## Tech Stack

- **Language**: C++
- **Graphics APIs**: OpenGL, GLU (OpenGL Utility Library), FreeGLUT
- **IDE / Compiler**: Code::Blocks with TDM-GCC / MinGW
matic_Elevator_Simulation
