# Smart Elevator Control System

### Interactive 3D Simulation Using C++ and OpenGL

A Computer Graphics Lab project that demonstrates the working principles of a smart elevator control system in an interactive 3D environment. The simulation combines elevator movement, automatic passenger handling, manual controls and safety mechanisms. A virtual campus and nearby town provide the supporting environment for realistic passenger movement.

## Objectives

- Simulate automatic and manual elevator operation.
- Visualize passenger boarding, floor selection and elevator movement.
- Demonstrate overload detection, emergency stops and door interlocks.
- Apply 3D transformations, lighting, animation and user interaction using OpenGL.

## Main Features

- Three independently controlled elevators, each serving seven floors.
- Maximum capacity of six passengers per elevator.
- Automatic passenger pickup and destination-floor selection.
- Manual floor selection and sliding door controls.
- Overload demonstration with a seventh passenger, movement locking and passenger removal.
- Emergency stop and alarm system.
- Real-time elevator status and passenger-load display.
- Interactive 3D camera, furnished interiors and animated passengers.
- Supporting shuttle transport, roads and landscape.
- Adjustable graphics quality and procedural sound effects on Windows.

## Technologies Used

| Technology | Purpose |
|---|---|
| C++11 or later | Simulation logic and data structures |
| OpenGL | 3D rendering, lighting and transformations |
| GLU | Perspective projection and geometry utilities |
| GLUT / FreeGLUT | Window management, keyboard and mouse interaction |
| WinMM | Windows sound effects and alarms |
| Code::Blocks | Development environment |
| Git and GitHub | Version control and source code hosting |

## How the System Works

1. Initialize the buildings, elevators and passengers.
2. Generate passenger requests for different floors.
3. Select a target floor from onboard or waiting passengers, or accept a manual request.
4. Check passenger capacity, emergency status and door conditions.
5. Close the doors before normal elevator movement.
6. Move the cabin toward the target floor and open the doors upon arrival.
7. Allow passengers to enter or exit, then repeat the simulation cycle.

When an overload or emergency is detected, elevator movement is blocked. These mechanisms are educational simulations, not certified real-world elevator safety controls.

## Keyboard and Mouse Controls

| Control | Action |
|---|---|
| Tab | Select the next elevator/building |
| 1–7 | Select destination floor |
| O | Open doors when stopped at a floor |
| X or C | Close doors |
| M | Toggle manual door mode |
| E | Toggle emergency stop |
| P | Add a test passenger when stopped at a floor |
| R | Remove a passenger during overload |
| V | Toggle elevator-follow camera |
| H | Toggle current-floor inspection |
| J | Cycle through floor interiors |
| I | Toggle interior visibility |
| G | Show full environment |
| U / T | Campus / town view |
| F | Toggle shuttle-follow camera |
| N | Toggle sound |
| K | Cycle graphics quality |
| W / S or + / - | Zoom in / out |
| Mouse wheel | Zoom in / out |
| Mouse drag | Rotate camera |
| Arrow keys | Pan camera |
| Q or Esc | Exit simulation |

## Installation and Execution

### Requirements

- C++ compiler with C++11 support or later
- Code::Blocks or another C++ IDE
- OpenGL, GLU and GLUT/FreeGLUT development libraries
- Windows for the WinMM audio implementation

### Run with Code::Blocks (Windows)

1. Clone or download this repository.
2. Install and configure GLUT or FreeGLUT for your compiler.
3. Open `Automatic_Elevator_Simulation.cbp` in Code::Blocks.
4. Check the compiler include paths and linker settings for your local installation. Link OpenGL (`opengl32`), GLU (`glu32`), your GLUT library (`freeglut` or `glut32` as appropriate), and `winmm`.
5. Build and run the project using **F9**.

Clone using Git:

```bash
git clone https://github.com/afrozasharminprome-commits/Smart-Elevator-Control-System.git
```

## Project Files

```text
Smart-Elevator-Control-System/
├── main.cpp
├── Automatic_Elevator_Simulation.cbp
└── README.md
```

## Results and Demonstration

The simulation provides a visual demonstration of floor-to-floor elevator travel, passenger boarding and exiting, door operation, overload protection and emergency controls. The dashboard displays the current operating state of each elevator.

## Applications

- Computer graphics and simulation education
- Elevator control algorithm demonstrations
- Passenger-flow visualization
- Building automation prototyping

## Future Scope

- Advanced scheduling algorithms to reduce waiting time
- Coordinated multi-elevator dispatch in a shared building
- Energy-efficiency analysis and performance metrics
- IoT-based monitoring and sensor integration
- More comprehensive safety testing and realistic traffic patterns

## Academic Information

**University:** International Islamic University Chittagong (IIUC)  
**Department:** Computer Science and Engineering  
**Course:** Computer Graphics Lab (CSE-4742)  
**Project:** Smart Elevator Control System

## Conclusion

This project illustrates how computer graphics and programming logic can be combined to visualize elevator operations, passenger movement and basic safety mechanisms in a 3D simulation.

## References

- [OpenGL](https://www.opengl.org/)
- [FreeGLUT](https://freeglut.sourceforge.net/)
- [Code::Blocks](https://www.codeblocks.org/)
- [C++ Reference](https://en.cppreference.com/)
