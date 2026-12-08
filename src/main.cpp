#include "main.hpp"
#include "config.hpp"
#include "slices.hpp"

#include "GlobalNamespace/AudioTimeSyncController.hpp"
#include "GlobalNamespace/BeatmapObjectSpawnController.hpp"
#include "GlobalNamespace/ColorScheme.hpp"
#include "GlobalNamespace/GameplayCoreSceneSetupData.hpp"
#include "GlobalNamespace/LevelScenesTransitionSetupDataSO.hpp"
#include "GlobalNamespace/NoteController.hpp"
#include "GlobalNamespace/NoteData.hpp"
#include "GlobalNamespace/MainMenuViewController.hpp"
#include "System/Threading/Tasks/Task.hpp"
#include "beatsaber-hook/shared/utils/hooking.hpp"
#include "bsml/shared/BSML.hpp"
#include "bsml/shared/BSML-Lite.hpp"

using namespace GlobalNamespace;

static modloader::ModInfo modInfo = {MOD_ID, VERSION, 0};

bool successfulInit = true;

MAKE_HOOK_MATCH(AudioTimeSyncController_Start, &AudioTimeSyncController::Start, void, AudioTimeSyncController* self) {
    AudioTimeSyncController_Start(self);

    if (getModConfig().Enabled.GetValue() && successfulInit) {
        successfulInit = Init();
        SLOG_INFO("AudioTimeSyncController_Start: enabled=%d init=%d", getModConfig().Enabled.GetValue(), successfulInit);
    }
}

MAKE_HOOK_MATCH(AudioTimeSyncController_StartSong, &AudioTimeSyncController::StartSong, void, AudioTimeSyncController* self, float startTimeOffset) {
    if (getModConfig().Enabled.GetValue() && successfulInit) {
        bool sprites = MakeSprites();
        SLOG_INFO("AudioTimeSyncController_StartSong: sprites=%d", sprites);
    }

    AudioTimeSyncController_StartSong(self, startTimeOffset);
}

MAKE_HOOK_MATCH(
    BeatmapObjectSpawnController_Start,
    &BeatmapObjectSpawnController::Start,
    void,
    BeatmapObjectSpawnController* self
) {
    BeatmapObjectSpawnController_Start(self);

    SetSpawnController(self);
}

MAKE_HOOK_MATCH(
    MainMenuViewController_DidActivate,
    &MainMenuViewController::DidActivate,
    void,
    MainMenuViewController* self,
    bool firstActivation,
    bool addedToHierarchy,
    bool screenSystemEnabling
) {
    MainMenuViewController_DidActivate(self, firstActivation, addedToHierarchy, screenSystemEnabling);

    HideVisuals();
    SLOG_INFO("MainMenuViewController_DidActivate: visuals hidden");
}

MAKE_HOOK_MATCH(
    NoteController_SendNoteWasCutEvent,
    &NoteController::SendNoteWasCutEvent,
    void,
    NoteController* self,
    ByRef<NoteCutInfo> noteCutInfo
) {
    auto* noteData = noteCutInfo->noteData ? noteCutInfo->noteData : (self ? self->noteData : nullptr);
    float normSq = noteCutInfo->cutNormal.x * noteCutInfo->cutNormal.x +
                   noteCutInfo->cutNormal.y * noteCutInfo->cutNormal.y +
                   noteCutInfo->cutNormal.z * noteCutInfo->cutNormal.z;

    SLOG_INFO("NoteCut: enabled=%d init=%d allOK=%d noteData=%p gameplayType=%d normSq=%.3f",
              getModConfig().Enabled.GetValue(), successfulInit, noteCutInfo->get_allIsOK(), (void*) noteData,
              noteData ? noteData->gameplayType.value__ : -1, normSq);

    if (getModConfig().Enabled.GetValue() && successfulInit && noteCutInfo->get_allIsOK() && noteData &&
        noteData->gameplayType != NoteData::GameplayType::BurstSliderElement && normSq >= 0.01f) {
        CreateSlice(noteCutInfo.heldRef);
    }

    NoteController_SendNoteWasCutEvent(self, noteCutInfo);
}

MAKE_HOOK_MATCH(
    LevelScenesTransitionSetupDataSO_BeforeScenesWillBeActivatedAsync,
    &LevelScenesTransitionSetupDataSO::BeforeScenesWillBeActivatedAsync,
    System::Threading::Tasks::Task*,
    LevelScenesTransitionSetupDataSO* self
) {
    ResetSlices();
    successfulInit = false;

    auto* setupData = self->gameplayCoreSceneSetupData;
    if (setupData) {
        auto* colorScheme = setupData->colorScheme;
        if (colorScheme) {
            SetColors(colorScheme->get_saberAColor(), colorScheme->get_saberBColor());
            successfulInit = true;
            auto left = colorScheme->get_saberAColor();
            auto right = colorScheme->get_saberBColor();
            SLOG_INFO("Scene transition: colors left=(%.2f,%.2f,%.2f) right=(%.2f,%.2f,%.2f)",
                      left.r, left.g, left.b, right.r, right.g, right.b);
        } else {
            SLOG_INFO("Scene transition: no color scheme");
        }
    } else {
        SLOG_INFO("Scene transition: no setup data");
    }

    return LevelScenesTransitionSetupDataSO_BeforeScenesWillBeActivatedAsync(self);
}

void SettingsDidActivate(UnityEngine::GameObject* gameObject, bool firstActivation) {
    if (firstActivation) {
        auto* vertical = BSML::Lite::CreateVerticalLayoutGroup(gameObject);
        vertical->set_childControlHeight(false);
        vertical->set_childForceExpandHeight(false);
        vertical->set_spacing(1);

        AddConfigValueToggle(vertical, getModConfig().Enabled);
        AddConfigValueIncrementFloat(vertical, getModConfig().PositionX, 1, 0.1f, -10.0f, 10.0f);
        AddConfigValueIncrementFloat(vertical, getModConfig().PositionY, 1, 0.1f, 0.0f, 10.0f);
        AddConfigValueIncrementFloat(vertical, getModConfig().PositionZ, 1, 0.25f, 1.0f, 30.0f);
        AddConfigValueIncrementFloat(vertical, getModConfig().Scale, 0, 5.0f, 10.0f, 400.0f);
        AddConfigValueIncrementFloat(vertical, getModConfig().AreaScale, 0, 5.0f, 25.0f, 300.0f);

        AddConfigValueToggle(vertical, getModConfig().ShowBackground);
        AddConfigValueColorPicker(vertical, getModConfig().BackgroundColor);
        AddConfigValueToggle(vertical, getModConfig().ShowGrid);
        AddConfigValueColorPicker(vertical, getModConfig().GridColor);

        auto* resetButton = BSML::Lite::CreateUIButton(
            vertical->get_transform(), "Reset Visualizer Settings", "PracticeButton", {0, 0}, {60, 8}, []() {
                ResetVisualizerSettings();
            }
        );
        if (resetButton)
            BSML::Lite::AddHoverHint(resetButton, "Restore the default position, scale, grid, and colors");
    }

    // The preview updates live when position or scale is changed.
    if (getModConfig().Enabled.GetValue())
        ShowPreview();
}

extern "C" void setup(CModInfo* info) {
    *info = modInfo.to_c();

    Paper::Logger::RegisterFileContextId(MOD_ID);

    getModConfig().Init(modInfo);
    SLOG_INFO("setup: version=%s id=%s", VERSION, MOD_ID);
}

extern "C" void load() {
    il2cpp_functions::Init();

    getModConfig().PositionX.AddChangeEvent([](float) { ShowPreview(); });
    getModConfig().PositionY.AddChangeEvent([](float) { ShowPreview(); });
    getModConfig().PositionZ.AddChangeEvent([](float) { ShowPreview(); });
    getModConfig().Scale.AddChangeEvent([](float) { ShowPreview(); });
    getModConfig().AreaScale.AddChangeEvent([](float) { ShowPreview(); });
    getModConfig().ShowBackground.AddChangeEvent([](bool) { ApplyVisualizerConfig(); });
    getModConfig().ShowGrid.AddChangeEvent([](bool) { ApplyVisualizerConfig(); });
    getModConfig().BackgroundColor.AddChangeEvent([](UnityEngine::Color) { ApplyVisualizerConfig(); });
    getModConfig().GridColor.AddChangeEvent([](UnityEngine::Color) { ApplyVisualizerConfig(); });
    getModConfig().Enabled.AddChangeEvent([](bool enabled) {
        if (enabled)
            ShowPreview();
        else
            HideVisuals();
    });

    BSML::Register::RegisterGameplaySetupTab("Slice Visualizer", SettingsDidActivate, BSML::MenuType::All);

    SLOG_INFO("load: installing hooks (version %s)", VERSION);
    LOG_INFO("Installing hooks...");
    INSTALL_HOOK(logger, AudioTimeSyncController_Start);
    INSTALL_HOOK(logger, AudioTimeSyncController_StartSong);
    INSTALL_HOOK(logger, BeatmapObjectSpawnController_Start);
    INSTALL_HOOK(logger, MainMenuViewController_DidActivate);
    INSTALL_HOOK(logger, NoteController_SendNoteWasCutEvent);
    INSTALL_HOOK(logger, LevelScenesTransitionSetupDataSO_BeforeScenesWillBeActivatedAsync);
    LOG_INFO("Installed all hooks!");
}
