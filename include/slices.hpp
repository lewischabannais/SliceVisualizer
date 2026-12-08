#pragma once

#include "GlobalNamespace/BeatmapObjectSpawnController.hpp"
#include "GlobalNamespace/NoteCutInfo.hpp"

#include "UnityEngine/Color.hpp"
#include "UnityEngine/Vector3.hpp"

bool Init();
bool MakeSprites();
void SetColors(UnityEngine::Color leftColor, UnityEngine::Color rightColor);
void SetSpawnController(GlobalNamespace::BeatmapObjectSpawnController* controller);
void CreateSlice(GlobalNamespace::NoteCutInfo& cutInfo);
void ResetSlices();
void ApplyVisualizerConfig();
void ShowPreview();
void ResetVisualizerSettings();
void HideVisuals();
