# Click Counter (Geode mod)

Counts your clicks in Geometry Dash 2.2091 (Geode 6.1.0).

## Get the mod

[Download the mod (.geode file)](https://github.com/mamdowna67213769/click-counter-v2/releases/latest/download/mamdowna67213769.click-counter.geode)

It works on Windows, Mac, Android and iOS. GitHub rebuilds it and updates this download after every change to `main`.

The developer name in `mod.json` is `mamdowna67213769`. Change it there if you like.

## Building on your PC instead

You need Visual Studio 2022 (17.14 or newer) with "Desktop development with C++", CMake, Git and the Geode CLI.
On Windows the CLI installs with `scoop bucket add extras`, then `scoop install geode-sdk-cli`.

In this folder run:

    geode sdk install
    geode sdk install-binaries
    geode build

## Installing

Copy the `.geode` file into `Geometry Dash/geode/mods/`, or use **Install From File** in Geode's own settings in-game.
Restart the game afterwards.

## How it counts

- Only presses count, not how long you hold.
- **Attempt** resets on every respawn, including practice checkpoints.
- Presses while dead or after the finish are ignored, and so is editor playtesting.
- Counting starts when you install the mod. Earlier clicks are not known.
- Editor levels are tracked by name, so renaming one starts a new count.
- To reset all counts on Windows, close the game and delete
  `%LOCALAPPDATA%\GeometryDash\geode\mods\mamdowna67213769.click-counter\saved.json`.
