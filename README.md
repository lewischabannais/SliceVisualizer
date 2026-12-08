# Slice Visualizer

See your slices right in front of you.

Quest port of [Metalit's SliceVisualizer](https://github.com/Metalit/SliceVisualizer), built for Beat Saber **1.40.8_7379**.

## Features

- Shows the direction, color, and cut line of your latest slices in game.
- Keeps one slice per color: a new cut replaces the previous cut of the same color (newest red and newest blue stay visible).
- Slice colors follow the active color scheme.
- Position and scale are adjustable in the mod settings and saved automatically.
- While adjusting the position or scale, sample notes appear so you can see exactly where the visuals are.

## Positioning the visualizer

Open the **Slice Visualizer** settings from the in-game mod settings (main menu or pause menu) and adjust:

- **Visualizer X** — left/right
- **Visualizer Y** — up/down
- **Visualizer Z** — distance in front of you
- **Visualizer Scale (%)** — size of the slices

The sample notes update live, so you can tune the position and size without leaving the menu. **Reset Position & Scale** restores the defaults.

## Building

Requirements:

- QPM
- Android NDK r28
- CMake (QPM can use the one in your PATH)

```powershell
qpm restore
qpm s qmod
```

The resulting `SliceVisualizer.qmod` is ready to install with QuestPatcher, BMBF, or another qmod installer.

## Credits

- Original PC mod: [Metalit](https://github.com/Metalit/SliceVisualizer)
- Quest port and 1.40.8 update: contributors of this fork
