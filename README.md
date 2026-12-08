# Slice Visualizer

See your slices right in front of you.

Quest port of [Metalit's SliceVisualizer](https://github.com/Metalit/SliceVisualizer), built for Beat Saber **1.40.8_7379**.

## Features

- Shows the direction, color, and cut line of your latest slices in game.
- Keeps the newest slice per color for normal sequences, but keeps **all notes in a stack** (2-3 notes on the same beat, stacked, side by side, or diagonal) visible.
- Slice colors follow the active color scheme.
- Optional background panel and 4x3 spawn-location grid, each with its own on/off toggle and color picker.
- Position, note size, and display-area scale are adjustable in the mod settings and saved automatically.
- While adjusting the settings, sample notes appear so you can see exactly where the visuals are.
- Mapping Extensions precision lanes/layers are decoded correctly, and Noodle Extensions notes that use custom coordinates are placed from their real in-game position instead of being pushed into a corner.

## Positioning the visualizer

Open the **Slice Visualizer** settings from the in-game mod settings (main menu or pause menu) and adjust:

- **Visualizer X** — left/right
- **Visualizer Y** — up/down
- **Visualizer Z** — distance in front of you
- **Note Scale (%)** — size of the slice graphics
- **Display Area Scale (%)** — spreads the note spawn locations apart without changing the note size
- **Show Background / Background Color** — panel behind the notes
- **Show Spawn Grid / Grid Color** — 4x3 grid of note spawn locations

The sample notes update live, so you can tune the position, size, and colors without leaving the menu. **Reset Visualizer Settings** restores the defaults.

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
