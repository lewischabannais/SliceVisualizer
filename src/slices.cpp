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
#include "UnityEngine/Texture2D.hpp"
#include "UnityEngine/UI/Image.hpp"
#include "UnityEngine/UI/Mask.hpp"

#include "bsml/shared/BSML-Lite.hpp"
#include "bsml/shared/Helpers/getters.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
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
std::vector<Slice> previewCuts;
bool previewBuilt = false;

// Notes stacked on the same beat share the same chart time. Keep every cut from
// the same stack, then replace the old stack when the next note of that color comes.
float lastCutTime[2] = {-1000.0f, -1000.0f};
constexpr float StackTimeEpsilon = 0.005f;

Transform* mainGO;
Transform* decorGO;

Sprite* arrowSprite;
Sprite* dotSprite;
Sprite* arrowBackgroundSprite;
Sprite* dotBackgroundSprite;
Sprite* whiteSprite;
Material* spriteMaterial;

BeatmapObjectSpawnController* spawnController;

Color leftColor{0.85f, 0.12f, 0.12f, 1.0f};
Color rightColor{0.12f, 0.35f, 0.9f, 1.0f};

GameObject* backgroundGO = nullptr;
GameObject* gridGO = nullptr;
bool decorationsBuilt = false;
float decorationsScale = -1.0f;
float decorationsArea = -1.0f;
bool decorationsShowBackground = false;
bool decorationsShowGrid = false;
Color decorationsBackgroundColor{};
Color decorationsGridColor{};

namespace {
    constexpr float BaseCanvasScale = 0.01f;
    constexpr float SpriteSize = 0.6f;
    constexpr float LaneDistance = 0.6f;
    constexpr float LayerHeight = 0.6f;
    constexpr float BaseLayerY = 0.25f;
    // Approximate world height of the middle note row. Used only when a note
    // uses Mapping/Noodle Extensions coordinates instead of a normal lane.
    constexpr float WorldMiddleLayerY = 0.85f;

    bool IsAlive(UnityEngine::Object* object) {
        return object && UnityEngine::Object::IsNativeObjectAlive(object);
    }

    float GetCanvasScale() {
        float percent = std::clamp(getModConfig().Scale.GetValue(), 10.0f, 400.0f);
        return BaseCanvasScale * percent / 100.0f;
    }

    float GetAreaScale() {
        return std::clamp(getModConfig().AreaScale.GetValue(), 25.0f, 300.0f) / 100.0f;
    }

    int ColorIndex(ColorType colorType) {
        return colorType.value__ == ColorType::ColorB.value__ ? 1 : 0;
    }

    float LayerY(float layer) {
        return BaseLayerY + layer * LayerHeight;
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

    bool ColorsEqual(Color const& a, Color const& b) {
        return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
    }

    void DestroySlices(std::vector<Slice>& list) {
        for (auto& cut : list) {
            if (IsAlive(cut.parent))
                Object::Destroy(cut.parent);
        }
        list.clear();
    }

    // Mapping Extensions stores precision lanes/layers in thousandths.
    // 1000 is lane 0, 2000 is lane 1, -1000 is lane 0 going the other way.
    float DecodePreciseValue(int value) {
        if (value >= 1000 || value <= -1000)
            return value < 0 ? static_cast<float>(value) / 1000.0f + 1.0f
                             : static_cast<float>(value) / 1000.0f - 1.0f;
        return static_cast<float>(value);
    }

    // Returns the on-screen lane/layer for a note. Normal notes use their grid
    // position. Mapping Extensions precision values are decoded, and the huge
    // placeholder values used by Noodle Extensions fall back to the note's real
    // position at cut time so they no longer pile up in one corner.
    Vector2 GetDisplayPosition(NoteCutInfo& cutInfo) {
        auto* noteData = cutInfo.noteData;
        int rawLine = noteData->lineIndex;
        int rawLayer = noteData->noteLineLayer.value__;

        bool needsPreciseHandling = std::abs(rawLine) >= 1000 || std::abs(rawLayer) >= 1000;
        if (!needsPreciseHandling)
            return {static_cast<float>(rawLine), static_cast<float>(rawLayer)};

        float lane = DecodePreciseValue(rawLine);
        float layer = DecodePreciseValue(rawLayer);

        // Values this large are placeholders, not real thousandth positions.
        if (std::abs(lane) > 8.0f || std::abs(layer) > 8.0f) {
            Vector3 const& notePosition = cutInfo.notePosition;
            bool hasPosition = notePosition.x != 0.0f || notePosition.y != 0.0f || notePosition.z != 0.0f;
            if (hasPosition) {
                lane = notePosition.x / LaneDistance + 1.5f;
                layer = (notePosition.y - WorldMiddleLayerY) / LayerHeight + 1.0f;
                SLOG_INFO("GetDisplayPosition: NE/ME note raw=(%d,%d) world=(%.2f,%.2f,%.2f) -> lane=%.2f layer=%.2f",
                          rawLine, rawLayer, notePosition.x, notePosition.y, notePosition.z, lane, layer);
            }
        }

        // Keep truly extreme custom coordinates from flying off into space, but
        // leave ordinary extended-lane notes where the mapper put them.
        lane = std::clamp(lane, -6.0f, 9.0f);
        layer = std::clamp(layer, -3.0f, 6.0f);
        return {lane, layer};
    }
}

BeatmapObjectSpawnController* FindSpawnController() {
    auto controllers = Resources::FindObjectsOfTypeAll<BeatmapObjectSpawnController*>();
    for (auto* controller : controllers) {
        if (IsAlive(controller) && controller->get_beatmapObjectSpawnMovementData())
            return controller;
    }
    return nullptr;
}

void SetSpawnController(BeatmapObjectSpawnController* controller) {
    spawnController = controller;
}

Sprite* GetWhiteSprite() {
    if (IsAlive(whiteSprite))
        return whiteSprite;

    auto* texture = Texture2D::New_ctor(4, 4);
    if (!texture)
        return nullptr;

    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 4; x++)
            texture->SetPixel(x, y, Color::get_white());
    }
    texture->Apply();

    whiteSprite = BSML::Lite::TextureToSprite(texture);
    return whiteSprite;
}

bool MakeSprites() {
    LOG_INFO("Initializing sprites");
    if (!IsAlive(arrowSprite) || !IsAlive(dotSprite) || !IsAlive(arrowBackgroundSprite) || !IsAlive(dotBackgroundSprite)) {
        arrowSprite = BSML::Lite::Base64ToSprite(arrowBase64);
        dotSprite = BSML::Lite::Base64ToSprite(dotBase64);
        arrowBackgroundSprite = BSML::Lite::Base64ToSprite(arrowBackgroundBase64);
        dotBackgroundSprite = BSML::Lite::Base64ToSprite(dotBackgroundBase64);
    }

    // Optional: without it Unity's default UI material is used.
    if (!IsAlive(spriteMaterial))
        spriteMaterial = BSML::Helpers::GetUINoGlowMat();

    if (!IsAlive(spawnController))
        spawnController = FindSpawnController();

    SLOG_INFO("MakeSprites: arrow=%p dot=%p arrowBg=%p dotBg=%p white=%p mat=%p spawn=%p",
              (void*) arrowSprite, (void*) dotSprite, (void*) arrowBackgroundSprite,
              (void*) dotBackgroundSprite, (void*) whiteSprite, (void*) spriteMaterial, (void*) spawnController);
    return IsAlive(arrowSprite) && IsAlive(dotSprite) && IsAlive(arrowBackgroundSprite) && IsAlive(dotBackgroundSprite);
}

bool EnsureCanvas() {
    if (mainGO && !IsAlive(mainGO))
        mainGO = nullptr;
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

    // Created first so the background and grid always render behind the notes.
    decorGO = GameObject::New_ctor("SliceVisualizerDecor")->get_transform();
    decorGO->SetParent(mainGO, false);
    backgroundGO = nullptr;
    gridGO = nullptr;
    decorationsBuilt = false;
    SLOG_INFO("EnsureCanvas: created canvas=%p decor=%p", (void*) canvasGO, (void*) decorGO);
    return true;
}

UI::Image* CreateImage(Transform* parent, Sprite* sprite, std::string name) {
    auto* object = GameObject::New_ctor(name);
    auto* image = object->AddComponent<UI::Image*>();
    image->set_sprite(sprite);
    if (IsAlive(spriteMaterial))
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

UI::Image* CreateRectImage(Transform* parent, Color color, Vector2 size, Vector2 position, std::string name) {
    auto* sprite = GetWhiteSprite();
    if (!sprite)
        return nullptr;

    auto* image = CreateImage(parent, sprite, name);
    if (!image)
        return nullptr;

    auto* rect = image->GetComponent<RectTransform*>();
    if (rect)
        rect->set_sizeDelta(size);
    image->get_transform()->set_localPosition({position.x, position.y, 0});
    image->set_color(color);
    return image;
}

void ClearDecorations() {
    if (IsAlive(backgroundGO))
        Object::Destroy(backgroundGO);
    if (IsAlive(gridGO))
        Object::Destroy(gridGO);
    backgroundGO = nullptr;
    gridGO = nullptr;
    decorationsBuilt = false;
}

void EnsureDecorations() {
    if (!mainGO)
        return;

    if (!IsAlive(decorGO)) {
        decorGO = GameObject::New_ctor("SliceVisualizerDecor")->get_transform();
        decorGO->SetParent(mainGO, false);
        decorationsBuilt = false;
    }

    bool showBackground = getModConfig().ShowBackground.GetValue();
    bool showGrid = getModConfig().ShowGrid.GetValue();
    float scale = GetCanvasScale();
    float area = GetAreaScale();
    Color backgroundColor = getModConfig().BackgroundColor.GetValue();
    Color gridColor = getModConfig().GridColor.GetValue();

    if (decorationsBuilt && decorationsShowBackground == showBackground && decorationsShowGrid == showGrid &&
        decorationsScale == scale && decorationsArea == area &&
        ColorsEqual(decorationsBackgroundColor, backgroundColor) && ColorsEqual(decorationsGridColor, gridColor)) {
        return;
    }

    ClearDecorations();

    bool builtOk = true;
    float noteScalePercent = std::clamp(getModConfig().Scale.GetValue(), 10.0f, 400.0f);
    float noteWorldSize = SpriteSize * noteScalePercent / 100.0f;
    float centerYWorld = LayerY(1.0f);

    if (showBackground) {
        // Span of the 4x3 grid plus one note of padding.
        float widthWorld = LaneDistance * 3.0f * area + noteWorldSize + 0.24f;
        float heightWorld = (LayerY(2.0f) - LayerY(0.0f)) * area + noteWorldSize + 0.24f;
        auto* background = CreateRectImage(
            decorGO,
            backgroundColor,
            {widthWorld / scale, heightWorld / scale},
            {0.0f, centerYWorld / scale},
            "SliceVisualizerBackground"
        );
        if (background)
            backgroundGO = background->get_gameObject();
        else
            builtOk = false;
    }

    if (showGrid) {
        gridGO = GameObject::New_ctor("SliceVisualizerSpawnGrid");
        UnityEngine::Transform* gridTransform = gridGO->get_transform();
        gridTransform->SetParent(decorGO, false);

        // One cell per note spawn location: 4 lanes by 3 layers.
        for (int layer = 0; layer < 3; layer++) {
            for (int line = 0; line < 4; line++) {
                float xWorld = (static_cast<float>(line) - 1.5f) * LaneDistance * area;
                float yWorld = (LayerY(static_cast<float>(layer)) - centerYWorld) * area + centerYWorld;
                if (!CreateRectImage(
                        gridTransform,
                        gridColor,
                        {100.0f * SpriteSize, 100.0f * SpriteSize},
                        {xWorld / scale, yWorld / scale},
                        "SliceVisualizerSpawnCell"))
                    builtOk = false;
            }
        }
    }

    decorationsBuilt = builtOk;
    decorationsScale = scale;
    decorationsArea = area;
    decorationsShowBackground = showBackground;
    decorationsShowGrid = showGrid;
    decorationsBackgroundColor = backgroundColor;
    decorationsGridColor = gridColor;

    SLOG_INFO("EnsureDecorations: bg=%d grid=%d scale=%.3f area=%.2f ok=%d",
              showBackground, showGrid, scale, area, builtOk);
}

void ApplyVisualizerConfig() {
    if (!mainGO)
        return;

    auto position = GetConfiguredPosition();
    float scale = GetCanvasScale();
    mainGO->get_gameObject()->SetActive(true);
    mainGO->set_position(position);
    mainGO->set_localScale({scale, scale, scale});
    EnsureDecorations();

    SLOG_INFO("ApplyVisualizerConfig: pos=(%.2f,%.2f,%.2f) scale=%.3f area=%.2f",
              position.x, position.y, position.z, scale, GetAreaScale());
}

void ClearPreview() {
    DestroySlices(previewCuts);
    previewBuilt = false;
}

void ResetSlices() {
    DestroySlices(cuts);
    ClearPreview();
    lastCutTime[0] = -1000.0f;
    lastCutTime[1] = -1000.0f;
    if (mainGO && IsAlive(mainGO))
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
Vector2 Get2DNoteOffset(int noteLinesCount, float noteLineIndex, float noteLineLayer) {
    float x = (noteLineIndex - (static_cast<float>(noteLinesCount) - 1.0f) * 0.5f) *
              StaticBeatmapObjectSpawnMovementData::kNoteLinesDistance;
    float y = BaseLayerY + noteLineLayer * LayerHeight;
    return {x, y};
}

void RemoveSlicesOfColor(ColorType colorType) {
    for (auto iter = cuts.begin(); iter != cuts.end();) {
        if (iter->colorType.value__ == colorType.value__) {
            if (IsAlive(iter->parent))
                Object::Destroy(iter->parent);
            iter = cuts.erase(iter);
        } else {
            ++iter;
        }
    }
}

void CreateSliceVisual(
    std::vector<Slice>& target,
    ColorType colorType,
    NoteCutDirection cutDirection,
    float lineIndex,
    float noteLineLayer,
    float cutDirectionAngleOffset,
    float cutDirDeviation,
    float cutDistanceToCenter
) {
    if (!mainGO)
        return;

    int noteLinesCount = 4;
    if (IsAlive(spawnController)) {
        if (auto* movementData = spawnController->get_beatmapObjectSpawnMovementData())
            noteLinesCount = std::max(1, movementData->get_noteLinesCount());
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

    float canvasScale = GetCanvasScale();
    float areaScale = GetAreaScale();
    auto newPos = Get2DNoteOffset(noteLinesCount, lineIndex, noteLineLayer);
    float centerY = LayerY(1.0f);

    UnityEngine::Transform* parent = GameObject::New_ctor("SliceGraphics")->get_transform();
    parent->SetParent(mainGO, false);
    float rot = NoteCutDirectionExtensions::RotationAngle(cutDirection) + cutDirectionAngleOffset;
    parent->set_localEulerAngles({0, 0, rot});
    parent->set_localPosition({
        newPos.x * areaScale / canvasScale,
        ((newPos.y - centerY) * areaScale + centerY) / canvasScale,
        0
    });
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

    target.push_back(Slice{
        .parent = parent->get_gameObject(),
        .typeImage = arrow,
        .backgroundImage = background,
        .line = line,
        .colorType = colorType
    });

    SLOG_INFO("CreateSliceVisual: line=%.2f layer=%.2f color=%d dir=%d total=%zu area=%.2f",
              lineIndex, noteLineLayer, colorType.value__, cutDirection.value__, target.size(), areaScale);
}

void CreateSlice(NoteCutInfo& cutInfo) {
    LOG_INFO("Creating slice");

    if (!cutInfo.noteData || !mainGO) {
        LOG_INFO("Missing note data or main object, skipping slice");
        return;
    }

    if (!IsAlive(spawnController))
        spawnController = FindSpawnController();

    auto* noteData = cutInfo.noteData;

    // A real cut replaces the preview and any older stack of the same color.
    ClearPreview();

    int colorIndex = ColorIndex(noteData->colorType);
    bool sameStack = std::abs(noteData->time - lastCutTime[colorIndex]) <= StackTimeEpsilon;
    if (!sameStack)
        RemoveSlicesOfColor(noteData->colorType);
    lastCutTime[colorIndex] = noteData->time;

    Vector2 display = GetDisplayPosition(cutInfo);
    SLOG_INFO("CreateSlice: color=%d time=%.3f sameStack=%d raw=(%d,%d) display=(%.2f,%.2f) total=%zu",
              noteData->colorType.value__, noteData->time, sameStack,
              noteData->lineIndex, noteData->noteLineLayer.value__, display.x, display.y, cuts.size());

    CreateSliceVisual(
        cuts,
        noteData->colorType,
        noteData->cutDirection,
        display.x,
        display.y,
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
    MakeSprites();

    // Preview replaces the live cuts so the two do not overlap.
    DestroySlices(cuts);
    lastCutTime[0] = -1000.0f;
    lastCutTime[1] = -1000.0f;

    ApplyVisualizerConfig();

    // Always rebuild. Reusing old sprites/images was the cause of the preview
    // disappearing after changing settings and opening the tab again.
    ClearPreview();

    CreateSliceVisual(previewCuts, ColorType::ColorA, NoteCutDirection::Down, 0, 0, 0, 30, 0);
    CreateSliceVisual(previewCuts, ColorType::ColorA, NoteCutDirection::Any, 1, 0, 0, 0, 0);
    CreateSliceVisual(previewCuts, ColorType::ColorB, NoteCutDirection::Any, 2, 0, 0, 0, 0);
    CreateSliceVisual(previewCuts, ColorType::ColorB, NoteCutDirection::Down, 3, 0, 0, -30, 0);

    CreateSliceVisual(previewCuts, ColorType::ColorA, NoteCutDirection::Up, 0, 1, 0, 45, 0);
    CreateSliceVisual(previewCuts, ColorType::ColorA, NoteCutDirection::Down, 1, 1, 0, -45, 0);
    CreateSliceVisual(previewCuts, ColorType::ColorB, NoteCutDirection::Up, 2, 1, 0, 45, 0);
    CreateSliceVisual(previewCuts, ColorType::ColorB, NoteCutDirection::Down, 3, 1, 0, -45, 0);

    previewBuilt = true;

    SLOG_INFO("ShowPreview: notes=%zu built=%d pos=(%.2f,%.2f,%.2f) scale=%.3f area=%.2f",
              previewCuts.size(), previewBuilt,
              mainGO->get_position().x, mainGO->get_position().y, mainGO->get_position().z,
              GetCanvasScale(), GetAreaScale());
}

void ResetVisualizerSettings() {
    getModConfig().PositionX.SetValue(0.0f);
    getModConfig().PositionY.SetValue(3.0f);
    getModConfig().PositionZ.SetValue(15.0f);
    getModConfig().Scale.SetValue(100.0f);
    getModConfig().AreaScale.SetValue(100.0f);
    getModConfig().ShowBackground.SetValue(true);
    getModConfig().ShowGrid.SetValue(true);
    getModConfig().BackgroundColor.SetValue(Color(0.02f, 0.02f, 0.05f, 0.65f));
    getModConfig().GridColor.SetValue(Color(0.2f, 0.8f, 1.0f, 0.22f));
    ApplyVisualizerConfig();
    ShowPreview();
    SLOG_INFO("ResetVisualizerSettings: default position and scale restored");
}
