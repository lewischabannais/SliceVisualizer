#pragma once

#include "config-utils/shared/config-utils.hpp"
#include "UnityEngine/Color.hpp"

DECLARE_CONFIG(ModConfig) {
    CONFIG_VALUE(Enabled, bool, "Mod Enabled", true);
    CONFIG_VALUE(PositionX, float, "Visualizer X", 0.0f, "Horizontal position of the slice visuals");
    CONFIG_VALUE(PositionY, float, "Visualizer Y", 3.0f, "Vertical position of the slice visuals");
    CONFIG_VALUE(PositionZ, float, "Visualizer Z", 15.0f, "Distance of the slice visuals");
    CONFIG_VALUE(Scale, float, "Note Scale (%)", 100.0f, "Size of the notes themselves");
    CONFIG_VALUE(AreaScale, float, "Display Area Scale (%)", 100.0f, "Spreads the note spawn locations apart without changing note size");
    CONFIG_VALUE(ShowBackground, bool, "Show Background", true, "Draw a solid panel behind the notes");
    CONFIG_VALUE(BackgroundColor, UnityEngine::Color, "Background Color", UnityEngine::Color(0.02f, 0.02f, 0.05f, 0.65f), "Color of the background panel");
    CONFIG_VALUE(ShowGrid, bool, "Show Spawn Grid", true, "Show the 4x3 grid of note spawn locations");
    CONFIG_VALUE(GridColor, UnityEngine::Color, "Grid Color", UnityEngine::Color(0.2f, 0.8f, 1.0f, 0.22f), "Color of the spawn grid cells");
};
