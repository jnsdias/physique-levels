# Physique Levels

*[Português](README.pt-BR.md)*

A GTA VI mod that makes strength training show. In the game, the strength levels of Jason and Lucia look much alike. With this mod each level has a clearly different body, and still a natural one.

![Jason, strength levels 1 to 4: the game above, the mod below](docs/jason.jpg)

![Lucia, strength levels 1 to 5: the game above, the mod below](docs/lucia.jpg)

The same clothes, light and weight in both rows. The game is above, the mod below.

- **Level 1** is a little leaner than in the game.
- **From level 2 on**, arms, shoulders, chest, back and legs grow past the game's own body at every level.
- **Lucia's fifth level** is the strongest of all. Jason has four, as in the game.
- **Weight shows too:** all four weights look different at each strength level, and a heavy character stays strong.
- The body is the same on the street, in the wardrobe and in cutscenes.

It only changes looks. Strength, health, training and your save stay as they are. Turn it off, for one of them or for both, and the game's own body is back at once.

## Do not combine it with other body mods

Use only one mod that changes the bodies of Jason and Lucia. Modmee Character Editor, Heavy Weight, BodySurgery and similar mods change the same values, and the two would undo each other. If Physique Levels notices another one, it tells you once on the screen.

## Requirements

- GTA VI **1.0.2.1**
- One of these mod loaders:
  - [VISE](https://github.com/letilav0/VISE) 1.1.0 or 1.2.2
  - [Kerosene](https://github.com/ACDevkit/Kerosene) 0.15.0

Tested on LarpMoreBetter 0.8.1 and, with VISE, on Tequila 1.1.0 (Native). Save your game before you try it. On another version of the game, the VISE version stays off.

## Installation

Install only one of the two versions.

**VISE:** extract `PhysiqueLevels-VISE-1.1.0.zip` into the folder that holds VISE's `plugins` folder, so that you get `plugins/PhysiqueLevels.asi`. In LarpMoreBetter 0.8 that is the `bin` folder.

**Kerosene:** extract `PhysiqueLevels.asi` from `PhysiqueLevels-Kerosene-1.1.0.zip` into your `mods` folder, next to `Kerosene.asi`.

To uninstall, close the game and delete `PhysiqueLevels.asi`. With VISE, also delete the folder `plugins/PhysiqueLevels` if there is one.

## Use

There is nothing to set up: the mod is on once installed and follows your training by itself.

Jason and Lucia each have their own switch, so you can use it for only one of them: **Clearer Levels: Jason** and **Clearer Levels: Lucia**, in the VISE menu under **Extensions > Physique Levels**, or in the Kerosene menu under **Addons > Physique Levels**. Your choice is kept.

## Good to know

- The body changes when your strength or weight reaches a new level, not a little after every workout.
- Muscle definition on the skin is the game's own.
- Other characters are never changed.
- If something goes wrong, details are in `vise.log` (VISE) or `ViceHook.log` (Kerosene).

## Development

`python build.py [zig]` builds both versions, runs the tests against a simulated game and packs the zips into `dist`. It needs [Zig](https://ziglang.org/download/) 0.17.

## Credits

- Idea and mod: Jonas
- [Kerosene](https://github.com/ACDevkit/Kerosene): the names of the body parts and the addon interface
- [ViceHook](sdk/LICENSE-ViceHook.txt) by Ethan Aldrich: how to reach the body in the game
- [VISE](https://github.com/letilav0/VISE): the plugin interface

[MIT License](LICENSE). The licenses of the projects above are in `sdk`.
