#pragma once

#include "config-utils/shared/config-utils.hpp"
#include "UnityEngine/Vector3.hpp"

DECLARE_CONFIG(ModConfig) {
    CONFIG_VALUE(Enabled, bool, "Mod Enabled", true);
    CONFIG_VALUE(PositionX, float, "Visualizer X", 0.0f, "Horizontal position of the slice visuals");
    CONFIG_VALUE(PositionY, float, "Visualizer Y", 3.0f, "Vertical position of the slice visuals");
    CONFIG_VALUE(PositionZ, float, "Visualizer Z", 15.0f, "Distance of the slice visuals");
    CONFIG_VALUE(Scale, float, "Visualizer Scale (%)", 100.0f, "Size of the slice visuals");
};
