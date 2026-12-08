#include "main.hpp"
#include "slices.hpp"
#include "sprites.hpp"
#include "config.hpp"

#include "GlobalNamespace/BeatmapObjectSpawnController.hpp"
#include "GlobalNamespace/BeatmapObjectSpawnMovementData.hpp"
#include "GlobalNamespace/ColorType.hpp"
#include "GlobalNamespace/NoteCutDirectionExtensions.hpp"
#include "GlobalNamespace/NoteData.hpp"
#include "GlobalNamespace/StaticBeatmapObjectSpawnMovementData.hpp"

#include "UnityEngine/Canvas.hpp"
#include "UnityEngine/RenderMode.hpp"
#include "UnityEngine/RectTransform.hpp"
#include "UnityEngine/Resources.hpp"
#include "UnityEngine/GameObject.hpp"
#include "UnityEngine/UI/Image.hpp"
#include "UnityEngine/UI/Mask.hpp"

#include "bsml/shared/BSML-Lite.hpp"
#include "bsml/shared/Helpers/getters.hpp"

#include <algorithm>
#include <vector>

using namespace GlobalNamespace;
using namespace UnityEngine;

struct Slice {
    GameObject* parent;
    UI::Image* typeImage;
    UI::Image* backgroundImage;
    UI::Image* line;
    ColorType colorType;
};

std::vector<Slice> cuts;

Transform* mainGO;

Sprite* arrowSprite;
Sprite* dotSprite;
Sprite* arrowBackgroundSprite;
Sprite* dotBackgroundSprite;
Material* spriteMaterial;

BeatmapObjectSpawnController* spawnController;

Color leftColor{0.85f, 0.12f, 0.12f, 1.0f};
Color rightColor{0.12f, 0.35f, 0.9f, 1.0f};

namespace {
    constexpr float BaseCanvasScale = 0.01f;
    constexpr float SpriteSize = 0.6f;

    float GetCanvasScale() {
        float percent = std::clamp(getModConfig().Scale.GetValue(), 10.0f, 400.0f);
        return BaseCanvasScale * percent / 100.0f;
    }

    Vector3 GetConfiguredPosition() {
        Vector3 position{
            getModConfig().PositionX.GetValue(),
            getModConfig().PositionY.GetValue(),
            getModConfig().PositionZ.GetValue()
        };
        position.x = std::clamp(position.x, -10.0f, 10.0f);
        position.y = std::clamp(position.y, 0.0f, 10.0f);
        position.z = std::clamp(position.z, 1.0f, 30.0f);
        return position;
    }
}

BeatmapObjectSpawnController* FindSpawnController() {
    auto controllers = Resources::FindObjectsOfTypeAll<BeatmapObjectSpawnController*>();
    for (auto* controller : controllers) {
        if (controller && controller->get_beatmapObjectSpawnMovementData())
            return controller;
    }
    return nullptr;
}

void SetSpawnController(BeatmapObjectSpawnController* controller) {
    spawnController = controller;
}

bool MakeSprites() {
    LOG_INFO("Initializing sprites");
    if (!arrowSprite || !dotSprite || !arrowBackgroundSprite || !dotBackgroundSprite) {
        arrowSprite = BSML::Lite::Base64ToSprite(arrowBase64);
        dotSprite = BSML::Lite::Base64ToSprite(dotBase64);
        arrowBackgroundSprite = BSML::Lite::Base64ToSprite(arrowBackgroundBase64);
        dotBackgroundSprite = BSML::Lite::Base64ToSprite(dotBackgroundBase64);
    }

    // Optional: without it Unity's default UI material is used.
    if (!spriteMaterial)
        spriteMaterial = BSML::Helpers::GetUINoGlowMat();

    if (!spawnController)
        spawnController = FindSpawnController();

    SLOG_INFO("MakeSprites: arrow=%p dot=%p arrowBg=%p dotBg=%p mat=%p spawn=%p",
              (void*) arrowSprite, (void*) dotSprite, (void*) arrowBackgroundSprite,
              (void*) dotBackgroundSprite, (void*) spriteMaterial, (void*) spawnController);
    return arrowSprite && dotSprite && arrowBackgroundSprite && dotBackgroundSprite;
}

bool EnsureCanvas() {
    if (mainGO)
        return true;

    auto* canvasGO = BSML::Lite::CreateCanvas();
    if (!canvasGO) {
        LOG_INFO("Failed to create slice visualizer canvas");
        SLOG_INFO("EnsureCanvas: CreateCanvas returned null");
        return false;
    }

    Object::DontDestroyOnLoad(canvasGO);
    canvasGO->set_name("SliceVisualizerCanvas");

    auto* canvas = canvasGO->GetComponent<Canvas*>();
    if (canvas) {
        canvas->set_renderMode(RenderMode::WorldSpace);
        canvas->set_overrideSorting(true);
        canvas->set_sortingOrder(30);
    }

    mainGO = canvasGO->get_transform();
    SLOG_INFO("EnsureCanvas: created canvas=%p", (void*) canvasGO);
    return true;
}

void ApplyVisualizerConfig() {
    if (!mainGO)
        return;

    auto position = GetConfiguredPosition();
    float scale = GetCanvasScale();
    mainGO->get_gameObject()->SetActive(true);
    mainGO->set_position(position);
    mainGO->set_localScale({scale, scale, scale});

    SLOG_INFO("ApplyVisualizerConfig: pos=(%.2f,%.2f,%.2f) scale=%.3f",
              position.x, position.y, position.z, scale);
}

void ResetSlices() {
    for (auto& cut : cuts) {
        if (cut.parent)
            Object::Destroy(cut.parent);
    }
    cuts.clear();
    if (mainGO)
        mainGO->get_gameObject()->SetActive(false);
    spawnController = nullptr;
}

void HideVisuals() {
    ResetSlices();
}

bool Init() {
    LOG_INFO("Initializing slice visualizer canvas");
    ResetSlices();

    if (!EnsureCanvas())
        return false;

    ApplyVisualizerConfig();

    SLOG_INFO("Init: mainGO=%p active=%d pos=(%.2f,%.2f,%.2f) scale=(%.3f,%.3f,%.3f)",
              (void*) mainGO, mainGO->get_gameObject()->get_activeSelf(),
              mainGO->get_position().x, mainGO->get_position().y, mainGO->get_position().z,
              mainGO->get_localScale().x, mainGO->get_localScale().y, mainGO->get_localScale().z);
    return true;
}

void SetColors(Color leftCol, Color rightCol) {
    leftColor = leftCol;
    rightColor = rightCol;
}

// 1.40.8 moved the 2D note offset math to StaticBeatmapObjectSpawnMovementData::Get2DNoteOffset.
// MappingExtensions hooks that tiny method, and its hook trampoline mis-relocates the ADRP inside it,
// so the first call (the game itself no longer calls it) segfaults. Reimplement the same math locally.
Vector2 Get2DNoteOffset(int noteLinesCount, int noteLineIndex, NoteLineLayer noteLineLayer) {
    float x = (static_cast<float>(noteLineIndex) - (noteLinesCount - 1) * 0.5f) *
              StaticBeatmapObjectSpawnMovementData::kNoteLinesDistance;
    float y = StaticBeatmapObjectSpawnMovementData::kTopLinesYPos;
    if (noteLineLayer.value__ == 0)
        y = StaticBeatmapObjectSpawnMovementData::kBaseLinesYPos;
    else if (noteLineLayer.value__ == 1)
        y = StaticBeatmapObjectSpawnMovementData::kUpperLinesYPos;
    return {x, y};
}

UI::Image* CreateImage(Transform* parent, Sprite* sprite, std::string name) {
    auto* object = GameObject::New_ctor(name);
    auto* image = object->AddComponent<UI::Image*>();
    image->set_sprite(sprite);
    if (spriteMaterial)
        image->set_material(spriteMaterial);
    image->set_raycastTarget(false);

    // UI images need an explicit rect; a bare RectTransform is zero-sized.
    auto* rect = object->GetComponent<RectTransform*>();
    if (rect)
        rect->set_sizeDelta({100, 100});

    UnityEngine::Transform* trans = object->get_transform();
    trans->SetParent(parent, false);
    return image;
}

void RemoveSlicesOfColor(ColorType colorType) {
    for (auto iter = cuts.begin(); iter != cuts.end();) {
        if (iter->colorType.value__ == colorType.value__) {
            if (iter->parent)
                Object::Destroy(iter->parent);
            iter = cuts.erase(iter);
        } else {
            ++iter;
        }
    }
}

void CreateSliceVisual(
    ColorType colorType,
    NoteCutDirection cutDirection,
    int lineIndex,
    int noteLineLayer,
    float cutDirectionAngleOffset,
    float cutDirDeviation,
    float cutDistanceToCenter
) {
    if (!mainGO)
        return;

    int noteLinesCount = 4;
    if (spawnController) {
        if (auto* movementData = spawnController->get_beatmapObjectSpawnMovementData())
            noteLinesCount = movementData->get_noteLinesCount();
    }

    Sprite* bgSprite;
    Sprite* fgSprite;
    if (cutDirection == NoteCutDirection::Any) {
        bgSprite = dotBackgroundSprite;
        fgSprite = dotSprite;
    } else {
        bgSprite = arrowBackgroundSprite;
        fgSprite = arrowSprite;
    }

    UnityEngine::Transform* parent = GameObject::New_ctor("SliceGraphics")->get_transform();
    parent->SetParent(mainGO, false);
    float rot = NoteCutDirectionExtensions::RotationAngle(cutDirection) + cutDirectionAngleOffset;
    parent->set_localEulerAngles({0, 0, rot});
    auto newPos = Get2DNoteOffset(noteLinesCount, lineIndex, NoteLineLayer(noteLineLayer));
    float canvasScale = GetCanvasScale();
    parent->set_localPosition({newPos.x / canvasScale, newPos.y / canvasScale, 0});
    parent->set_localScale({SpriteSize, SpriteSize, SpriteSize});

    auto* background = CreateImage(parent, bgSprite, "SpriteImage");
    if (colorType == ColorType::ColorA) {
        background->set_color(leftColor);
    } else {
        background->set_color(rightColor);
    }
    background->get_gameObject()->AddComponent<UI::Mask*>()->set_showMaskGraphic(true);

    auto* arrow = CreateImage(background->get_transform(), fgSprite, "SpriteArrowImage");

    auto* line = CreateImage(background->get_transform(), nullptr, "CutLine");
    line->set_color(Color::get_black());
    auto* lineRect = line->GetComponent<RectTransform*>();
    if (lineRect)
        lineRect->set_sizeDelta({5, 100});
    UnityEngine::Transform* trans = line->get_transform();
    trans->set_localScale({1 / SpriteSize, 1 / SpriteSize, 1 / SpriteSize});
    trans->set_localEulerAngles({0, 0, cutDirDeviation});
    trans->set_localPosition({(cutDistanceToCenter * 120 / SpriteSize) - (2.3f / SpriteSize), -2.3f / SpriteSize, 0});

    cuts.push_back(Slice{
        .parent = parent->get_gameObject(),
        .typeImage = arrow,
        .backgroundImage = background,
        .line = line,
        .colorType = colorType
    });

    auto* bgRect = background->GetComponent<RectTransform*>();
    auto bgWorldPos = background->get_transform()->get_position();
    SLOG_INFO("CreateSliceVisual: line=%d layer=%d color=%d dir=%d total=%zu bgRect=%.0fx%.0f worldPos=(%.2f,%.2f,%.2f)",
              lineIndex, noteLineLayer, colorType.value__, cutDirection.value__,
              cuts.size(), bgRect ? bgRect->get_sizeDelta().x : -1.0f, bgRect ? bgRect->get_sizeDelta().y : -1.0f,
              bgWorldPos.x, bgWorldPos.y, bgWorldPos.z);
}

void CreateSlice(NoteCutInfo& cutInfo) {
    LOG_INFO("Creating slice");

    if (!cutInfo.noteData || !mainGO) {
        LOG_INFO("Missing note data or main object, skipping slice");
        return;
    }

    if (!spawnController)
        spawnController = FindSpawnController();

    auto* noteData = cutInfo.noteData;

    // Keep a single slice per color: the newest cut replaces the previous one of the same color.
    RemoveSlicesOfColor(noteData->colorType);

    CreateSliceVisual(
        noteData->colorType,
        noteData->cutDirection,
        noteData->lineIndex,
        noteData->noteLineLayer.value__,
        noteData->cutDirectionAngleOffset,
        cutInfo.cutDirDeviation,
        cutInfo.cutDistanceToCenter
    );

    LOG_INFO("Created slice, total {}", cuts.size());
}

void ShowPreview() {
    if (!getModConfig().Enabled.GetValue())
        return;

    if (!EnsureCanvas())
        return;
    if (!MakeSprites())
        SLOG_INFO("ShowPreview: sprites not ready");

    for (auto& cut : cuts) {
        if (cut.parent)
            Object::Destroy(cut.parent);
    }
    cuts.clear();

    ApplyVisualizerConfig();

    // Sample notes so position and scale can be tuned while the game is paused.
    // Colors follow the active color scheme.
    CreateSliceVisual(ColorType::ColorA, NoteCutDirection::Down, 0, 0, 0, 30, 0);
    CreateSliceVisual(ColorType::ColorA, NoteCutDirection::Any, 1, 0, 0, 0, 0);
    CreateSliceVisual(ColorType::ColorB, NoteCutDirection::Any, 2, 0, 0, 0, 0);
    CreateSliceVisual(ColorType::ColorB, NoteCutDirection::Down, 3, 0, 0, -30, 0);

    CreateSliceVisual(ColorType::ColorA, NoteCutDirection::Up, 0, 1, 0, 45, 0);
    CreateSliceVisual(ColorType::ColorA, NoteCutDirection::Down, 1, 1, 0, -45, 0);
    CreateSliceVisual(ColorType::ColorB, NoteCutDirection::Up, 2, 1, 0, 45, 0);
    CreateSliceVisual(ColorType::ColorB, NoteCutDirection::Down, 3, 1, 0, -45, 0);

    SLOG_INFO("ShowPreview: notes=%zu pos=(%.2f,%.2f,%.2f) scale=%.3f",
              cuts.size(),
              mainGO->get_position().x, mainGO->get_position().y, mainGO->get_position().z,
              GetCanvasScale());
}

void ResetVisualizerSettings() {
    getModConfig().PositionX.SetValue(0.0f);
    getModConfig().PositionY.SetValue(3.0f);
    getModConfig().PositionZ.SetValue(15.0f);
    getModConfig().Scale.SetValue(100.0f);
    ApplyVisualizerConfig();
    ShowPreview();
    SLOG_INFO("ResetVisualizerSettings: default position and scale restored");
}
