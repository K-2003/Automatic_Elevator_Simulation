# IIUC Green Campus & Town — 3D Elevator and Transit Simulation

An interactive computer graphics project built with **C++ and OpenGL (GLUT/FreeGLUT)**. Inspired by International Islamic University Chittagong (IIUC), the simulation connects a university campus with a nearby residential town, allowing students to travel by bus, use elevators, attend classes and return home.

The project combines procedural 3D modeling, animation, autonomous passenger behavior, interactive elevator controls, sound synthesis and real-time rendering optimization. No external textures, 3D models or sound files are required.

## Features

### Smart elevator system
- Three independent seven-story academic buildings with animated elevator cabins and sliding doors.
- Permanent, clickable elevator control panel with floor selection, door controls, automatic/manual door modes and emergency alarm.
- Students automatically request elevators, board, travel between floors and exit at their destinations.
- Six-passenger capacity per elevator. A seventh passenger triggers an overload warning, prevents movement and activates an alarm.
- Automatic overload recovery and manual passenger removal for demonstration.
- Live floor, destination, movement, door and passenger-load indicators.

### Campus and town transportation
- Nearby residential town with houses, a local market and shops.
- Two campus shuttle buses, each with a capacity of ten passengers.
- Continuous loop road with rounded corners, connecting the town and university bus stops.
- Autonomous student queues, boarding, bus journeys, campus arrivals and return trips.
- Four-lane highway with moving vehicles, lane markings and roadside infrastructure.
- Live transport statistics, including waiting passengers, arrivals and return journeys.

### 3D campus environment
- Engineering and academic buildings, a central library, mosque, cafeteria, administration and student center.
- Furnished classrooms with desks, chairs and teaching boards, plus library interiors.
- Football and practice grounds with animated players.
- Six hills, two lakes with animated ripples, trees, landscaping and a fountain.
- Animated clouds, flying birds, streetlights, benches and pedestrian paths.
- Campus, town, classroom, elevator cabin and bus-follow camera views.

### Sound and performance
- Procedurally generated elevator bells, button clicks, door sounds, motor hum, alarms, bus horns, bird calls and ambient road noise on Windows using WinMM.
- Static scenery caching with OpenGL display lists, adjustable polygon detail and distance-based classroom detail.
- Independent simulation and rendering timing.
- Three graphics quality modes and an on-screen FPS counter.

## Technologies used

| Technology | Purpose |
| --- | --- |
| C++11 or later | Simulation logic, data structures and animation |
| OpenGL | 3D rendering, lighting, transformations and geometry |
| GLU | Camera projection and geometric primitives |
| FreeGLUT / GLUT | Window management, input and event callbacks |
| Windows Multimedia API (WinMM) | Real-time procedural audio on Windows |
| Code::Blocks / MinGW | Windows development and compilation |

## Getting started

### Requirements

- A C++ compiler with C++11 support or later (for example, MinGW GCC).
- OpenGL and GLU libraries.
- FreeGLUT development headers and libraries.
- A graphics driver supporting legacy OpenGL / the compatibility profile.

### Option 1: Windows (Code::Blocks)

1. Download or clone this repository and open or create a C++ project in Code::Blocks.
2. Add `main.cpp` to the project. If your source file is named `IIUC_Performance.cpp`, rename it to `main.cpp` or use that file directly. Compile only one of these files to avoid duplicate `main()` definitions.
3. Install FreeGLUT for your MinGW architecture. Configure the compiler and linker search directories for its headers and libraries.
4. Under **Project → Build options → Linker settings**, add these libraries:

   ```text
   freeglut
   opengl32
   glu32
   winmm
   ```

5. Under compiler options, enable C++11 or newer. For a Release build, use `-O2`.
6. If using a dynamically linked FreeGLUT build, make the matching `freeglut.dll` available beside the executable or on your PATH.
7. Save the project and press **F9 (Build and run)**.

### Option 2: Windows (MinGW command line)

With FreeGLUT headers and libraries already configured in the compiler search paths, run:

```bash
g++ main.cpp -std=c++11 -O2 -o IIUCCampus.exe -lfreeglut -lopengl32 -lglu32 -lwinmm
```

Run `IIUCCampus.exe` to start the simulation.

### Option 3: Linux (Ubuntu / Debian)

```bash
sudo apt update
sudo apt install g++ freeglut3-dev libglu1-mesa-dev
g++ main.cpp -std=c++11 -O2 -o iiuc-campus -lglut -lGLU -lGL
./iiuc-campus
```

**Note:** The current sound implementation uses Windows WinMM. The graphics and simulation can run on Linux, but audio is disabled in non-Windows builds.

## Controls

| Input | Action |
| --- | --- |
| Mouse wheel | Zoom in / out |
| Left mouse drag | Rotate the orbit camera |
| Left mouse click | Operate the elevator control panel |
| Arrow keys | Pan the orbit camera |
| `W` / `S` or `+` / `-` | Zoom in / out |
| `G` | View the entire campus and town |
| `U` | Focus on the university |
| `T` | Focus on the nearby town |
| `F` | Toggle bus-follow view |
| `Tab` | Select the next academic building |
| `1`–`7` | Request an elevator floor |
| `O` | Open elevator doors |
| `X` / `C` | Close elevator doors |
| `M` | Toggle automatic/manual door mode |
| `E` | Toggle emergency alarm |
| `P` | Add a simulated elevator passenger while stopped |
| `R` | Remove a passenger during overload |
| `V` | Toggle elevator cabin view |
| `H` | Toggle classroom inspection view |
| `J` | Inspect the next classroom floor |
| `I` | Toggle cutaway interiors / exterior |
| `N` | Toggle sound (Windows) |
| `B` | Play bus horn (Windows) |
| `K` | Cycle graphics quality |
| `Q` / `Esc` | Exit |

Use the three numbered building-selection buttons at the bottom of the right-side panel to select a specific lift.

## How the simulation works

```mermaid
flowchart TD
    A[Student leaves home] --> B[Walk to town bus stop]
    B --> C[Wait and board campus shuttle]
    C --> D[Travel along continuous road loop]
    D --> E[Exit at university bus stop]
    E --> F[Walk to academic building]
    F --> G[Request elevator]
    G --> H{More than six passengers?}
    H -- Yes --> I[Overload alarm and passenger removal]
    I --> H
    H -- No --> J[Travel to destination floor]
    J --> K[Attend class]
    K --> L[Return to ground floor by elevator]
    L --> M[Board shuttle back to town]
    M --> A
```

Students, buses and elevators are updated using individual simulation states. Rendering uses procedural geometry and camera transformations to visualize their movement in real time.

## Graphics quality settings

Press `K` to cycle through the available modes:

| Mode | Target frame rate | Recommended use |
| --- | ---: | --- |
| Low | 25 FPS | Lower-performance computers |
| Balanced (default) | 30 FPS | Normal use and project demonstrations |
| High | About 60 FPS | Higher-performance graphics hardware |

These are rendering targets, not guaranteed measured frame rates. Actual performance depends on the computer, graphics driver, camera view and scene complexity.

For the smoothest experience, use a Release build with `-O2`, start in Balanced mode and switch to Low if necessary.

## Demonstration: elevator overload

1. Select an academic building using `Tab` or the control panel.
2. Wait until the elevator is stationary at a floor.
3. Press `O` to hold its doors open.
4. Press `P` repeatedly until the total load reaches seven passengers.
5. Observe the overload warning and alarm. The lift remains stopped with its doors open.
6. Press `R` to remove a passenger, or observe automatic overload recovery. If the doors are being held open, press `X` to release them after the overload clears.

## Project structure

The project is implemented as a single C++ source file.

```text
repository/
├── main.cpp       # Complete graphics and simulation implementation
└── README.md      # Documentation and build instructions
```

## Future improvements

- More detailed architectural models based on actual IIUC campus buildings.
- Texture mapping, improved materials and dynamic shadows.
- More advanced pedestrian pathfinding and traffic interactions.
- Cross-platform audio support.
- Modern OpenGL shaders and GPU-based rendering optimizations.
- Additional accessibility features and elevator scheduling algorithms.

## Project scope

This project is an educational computer graphics simulation inspired by IIUC. The campus and nearby town are fictionalized procedural layouts, not an exact architectural or geographic replica. The elevator logic is for demonstration only and is not intended for real-world elevator control.

---

**IIUC Green Campus & Town — Performance Edition**  
Computer Graphics Project | C++ | OpenGL | FreeGLUT
