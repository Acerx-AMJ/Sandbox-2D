<img src="assets/sprites/ui/title.png"/>

---
Sandbox-2D is an open-source 2D sandbox survival game where you can build, destroy and explore. You can download it for free on [Itch.io](https://acerxamj.itch.io/sandbox-2d).

## Table of Contents
- [Features](#features)
- [Controls](#controls)
- [Building](#building)
- [Credits](#credits)

## Features
The game is a WIP, so stay tuned for new features! Currently it includes;
- Building and destroying.
- Water, lava and sand physics.
- Player controller.
- World generation with multiple biomes.
- Lighting system.
- Survival mode.

![Game Screenshot](assets/screenshots/2026-03-11_13-54.png)

## Controls
- A, D - move left/right
- SPACE - jump

- LEFT CLICK - place blocks
- RIGHT CLICK - destroy blocks
- MIDDLE CLICK - select a block

- E - Toggle inventory
- ESC - Toggle pause screen
- MINUS - zoom in
- EQUAL - zoom out
- GRAVE - open console

- F11 - toggle fullscreen

## Building
This project depends on Raylib 5.5 and SRUlib and it uses the C++17 standard. If you have not installed Raylib or SRUlib, CMake will fetch it automatically for you. Build using CMake:
```bash
cmake -B build
cmake --build build
```
The executable will be found in `build/sandbox`. If something didn't work as expected, feel free to open an issue.

Simply run the executable after building. Assets folder must be in the same directory in which the executable is ran. CMake does not place assets in the build folder and if you run it from build it will throw an error.

## Credits
This game was possible thanks to these people and organizations:

- The code was written and assets were made by Daniel Vishnevsky.
- Windows builds were made by Joseph Hyde.
- SFX by DTChords.
- Thanks to Steve Matteson for creating the "Andy" font!
- Thanks to Google for creating the "Roboto" font!
- [Raylib](https://www.raylib.com/), which is used in everything from input and rendering to playing sounds and doing math.
- [SRU-Lib](https://github.com/Acerx-AMJ/SRU-Library), which is used for utilities for Raylib.
- [siv::PerlinNoise](https://github.com/Reputeless/PerlinNoise), which is used to generate worlds.

This project is licensed under the [MIT License](LICENSE). Feel free to contribute.
