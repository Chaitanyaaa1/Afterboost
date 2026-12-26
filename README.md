# Afterboost: World Road Series

A three-lap arcade racer in C++17, SDL2, and OpenGL 3.3. Build an open-top roadster and race three AI drivers across five original regional circuits.

The [development case study](Afterboost_Case_Study.pdf) includes in-game screenshots, design notes, and results from 15 simulated races.

| # | Circuit | Lap | Setting |
| --- | --- | ---: | --- |
| 1 | Sunwater Coast | 3.75 km | Florida Gulf Coast: palms, Art Deco hotels, and oceanfront boulevards |
| 2 | Kurohama | 3.92 km | Japanese Pacific Coast: rainy neon avenues and glass towers |
| 3 | Cinder Basin | 4.76 km | American Southwest: sandstone mesas and long desert straights |
| 4 | Northglass Fjord | 4.35 km | Nordic coast: pine forests, timber villages, and glacial peaks |
| 5 | Atlas Crossing | 4.62 km | North Africa: sandstone settlements, date palms, and dunes |

All five circuits are longer and cover a larger area than the original 2.47 km track. The garage has 10 roadster bodies, 11 paint choices, 10 wheel sets, and a roof that can be opened or closed. There are 10 drivers, 11 suit options, and 10 headwear options. Car and driver changes appear in the 3D preview and carry into the race.

## Build and run

**Windows**
1. Install Visual Studio Community (tick "Desktop development with C++"), and Git.
2. Open "Developer PowerShell for VS" in this folder and run:

       cmake -B build
       cmake --build build --config Release
       .\build\Release\Afterboost.exe

The first build downloads SDL2, so it needs internet and takes a few minutes.

**Linux (Ubuntu / Debian)**

    sudo apt install g++ cmake libsdl2-dev
    cmake -B build && cmake --build build
    ./build/Afterboost

**macOS**

    xcode-select --install
    brew install cmake sdl2
    cmake -B build && cmake --build build
    ./build/Afterboost

## Controls

| Key | Action |
| --- | --- |
| W / Up | Accelerate |
| S / Down | Brake, then reverse |
| A / Left, D / Right | Steer |
| Left Shift | Speed boost |
| E / Q | Shift up / down in Manual mode |
| Esc | Pause / resume |

In the garage, click the Circuits, Vehicle, or Driver tabs, or switch with Tab / Shift+Tab. Use Up/Down to move, Left/Right to change a selection, and Enter or Space to confirm. Select Automatic or Manual and your race difficulty before starting. Garage choices are kept when you restart or return to the menu.

**Peaceful** gives you slower rivals who don't boost. **Moderate** (default) keeps the original AI pace. **Challenging** gives you faster rivals who save boost for quicker sections. Your car's handling and boost work the same on every difficulty.

Brake while turning to drift. Take ramps to jump, use boost pads to recharge, and follow the mint markings into a shortcut lane. The circular minimap marks rivals, ramps, pads, and pickups. Both analog dials sweep clockwise; the tachometer marks the redline next to the gear readout.

The frosted pause screen has Home, Graphics and Controls tabs and a Close button. Use Home to resume, restart, or return to the garage. Graphics changes update the frozen scene immediately. Low uses a lower internal resolution and lighter edge smoothing; Medium increases detail; High adds multisample anti-aliasing where supported, shadows, and volumetric lighting. Rain, wet-road reflections, neon glow, motion blur, brightness, and VSync are separate controls. Weather varies by region.

## Command line

    --simtest                 test controls, menus, and all three difficulties on all five circuits
    --autopilot               the computer drives your car
    --mute                    no sound
    --size 1920 1080          window size
    --region 1               start with a circuit from the table above (1-5)
    --preview car            open the circuits, car, or driver garage tab
    --grade 1                 starting colour grade (0-4; default: 4)
    --camera 1                starting camera (0 chase, 1 wide chase, 2 cockpit)
    --graphics low|medium|high  starting quality (default: high)
    --vsync on|off            starting VSync state (default: on)
    --shot out.bmp 20         save a race screenshot at 20 seconds, or capture the selected --preview tab

## Files

| File | Contents |
| --- | --- |
| src/main.cpp | renderer, circuit furniture, HUD and menus, sound, main loop |
| src/frontend.h, src/garage.h | input, pause and garage layout, customization catalog |
| src/regions.h, src/scenery.h | circuit layouts, regional lighting, architecture, and landscapes |
| src/shaders.h | GLSL shaders |
| src/assets.h | procedural textures, meshes, colour lookup tables |
| src/car_model.h, src/vehicle_detail.h | convertible bodywork, interiors, wheels, and seated drivers |
| src/ui_type.h, src/ui_font_atlas.h | antialiased type for the garage and dashboard |
| src/game.h | track, car physics, AI, lap rules |
| src/gl.h | OpenGL function loader |
| src/math3d.h | vectors and matrices |

The game art is original and generated in code. The interface uses [Barlow](https://github.com/jpt/barlow) under the [SIL Open Font License](assets/Barlow-OFL.txt). To regenerate the embedded atlas, use `tools\build_ui_font.py` with Barlow Regular and Bold; Pillow is needed only for that tool, not the game.
