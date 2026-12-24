#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"

#include "UiTheme.h"
#include "ui/ExplanationTooltip.h"
#include "ui/PolyWidgets.h"
#include "ui/PresetDialog.h"
#include "ui/UiSectionBuilder.h"
#include "ui/BrowserPopup.h"
#include "MasterFxOverlay.h"
#include "TutorialOverlay.h"
#include "FilterResponseGraph.h"
#include "EnvelopeGraph.h"
#include "ui/MonitorEffect.h"

// The GPU CRT path needs the patched juce_opengl component-render hook. The
// option is only defined for the KLANG target; treat it as off elsewhere.
#ifndef KLANG_CRT_GPU
 #define KLANG_CRT_GPU 0
#endif

#if KLANG_CRT_GPU
 #include "ui/MonitorEffectGL.h"
#endif

#if KLANG_VIDEO_THEME
#include "VideoBackdrop.h"
#endif

using namespace polyui;

#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <vector>

// Chevron between the master FX chain stages. Painted rather than set as a
// ">" label so it stays legible at the small height of the title row.
class FxChainArrow : public juce::Component
{
public:
    FxChainArrow()
    {
        setInterceptsMouseClicks(true, false);
        polyui::interaction::declare(*this, polyui::interaction::Cursor::Hand,
                                     polyui::interaction::Hover::None);
    }

    std::function<void()> onClick;

    void mouseUp(const juce::MouseEvent&) override
    {
        if (onClick != nullptr)
            onClick();
    }

    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }

    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const float halfHeight = juce::jmin(5.0f, r.getHeight() * 0.32f);
        const float halfWidth = juce::jmin(3.0f, r.getWidth() * 0.32f);
        const auto centre = r.getCentre();

        juce::Path chevron;
        chevron.startNewSubPath(centre.x - halfWidth, centre.y - halfHeight);
        chevron.lineTo(centre.x + halfWidth, centre.y);
        chevron.lineTo(centre.x - halfWidth, centre.y + halfHeight);

        g.setColour(polytheme::text);
        g.strokePath(chevron, juce::PathStrokeType(
                                   1.6f, juce::PathStrokeType::curved,
                                   juce::PathStrokeType::rounded));
    }
};

// Translucent wash over the master FX controls while the chain is bypassed.
// Never takes mouse clicks, so the master bar below it stays clickable.
class MasterFxDimOverlay : public juce::Component
{
public:
    MasterFxDimOverlay() { setInterceptsMouseClicks(false, false); }

    void paint(juce::Graphics& g) override
    {
        g.setColour(polytheme::roles::backdropWash());
if (editorUsesNewTheme()) {
        g.fillRoundedRectangle(getLocalBounds().toFloat(),
                               klangtheme::geometry::radiusControl);
} else {
        g.fillRect(getLocalBounds());
}
    }
};

class MacroSixEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MacroSixEditor(MacroSixAudioProcessor&);
    ~MacroSixEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
#if KLANG_VIDEO_THEME
    void visibilityChanged() override;
#endif
    void toggleTheme();
    // Applies a theme without touching the saved global GUI state. Used by
    // offline snapshots so they can render every theme independently of the
    // user's gui-state.json.
    void setThemeForSnapshot(int index);
    // Polls the level meter once so offline snapshots show a live level.
    void refreshLevelMeterForSnapshot();
    // Refreshes the live graph displays (filter spectrum, envelope playheads)
    // once for offline snapshots without a running message loop.
    void refreshGraphDisplaysForSnapshot();
    // Applies the globally stored animation toggles to the graph components.
    void applyGraphAnimationSettings();

    juce::String selectedPresetName() const;
    void syncPresetSelection();
    void syncTutorialOverlayFromState();
    void showTutorialOverlay(const juce::String& tutorialId);
    void bringTutorialOverlayToFront();
    void toggleTutorialDocked();
    void setTutorialDocked(bool shouldDock);
    void updateTutorialDockBounds();
    juce::Rectangle<int> overlayAreaBounds() const;
    float contentScale() const;
    void rememberLoadedPresetFile(const juce::File& file);
    bool presetFileChangedSinceLoad(const juce::File& file) const;
    void savePresetToFile(const juce::File& file);
    void loadPresetFromFile(const juce::File& file);

    // Machine-readable geometry of the current layout. Used by KLANGRender
    // --dump-layout / --verify-layout and by the spacing acceptance protocol.
    juce::var dumpLayout() const;
    juce::var dumpInteraction() const;

private:
    static constexpr int kModSlotCount = 10;
    static constexpr int kModPageSize = 5;

    void timerCallback() override;
    void setTheme(int index, bool saveToState);
    void updateModelText();
    juce::String modelTextFor(const juce::String& source) const;
    void updateHistoryButtons();
    void applyTheme();
    void applyMonitorSettings(bool saveState);
#if KLANG_CRT_GPU
    void ensureGpuMonitorEffect();
#endif
    void setNumbersMode(int mode, bool saveToState);
    void applyNumbersMode();
    void registerExplanationAnchor(juce::Component* anchor,
                                   const juce::String& text,
                                   std::function<int()> maxWidthProvider = {},
                                   const juce::String& tooltipKey = {});
    void registerDynamicExplanationAnchor(
        juce::Component* anchor, std::function<juce::String()> textProvider,
        std::function<int()> maxWidthProvider = {},
        const juce::String& tooltipKey = {});
    void registerControlTooltipAnchors();
    void registerTooltipKey(juce::Component& component,
                            const juce::String& key);
    int explanationSectionWidthFor(juce::Component* component);
    juce::File controlTooltipsFile() const;
    void loadControlTooltips();
    void installControlTooltipsTemplate();
    juce::String controlTooltipText(const juce::String& key) const;
    juce::File openSourceCreditsFile() const;
    void loadOpenSourceCredits();
    void installOpenSourceCreditsTemplate(const juce::String& heading,
                                          const juce::StringArray& left,
                                          const juce::StringArray& right);

    juce::File presetDirectory() const;
    juce::File presetFolderFor(const juce::String& folderKey) const;
    juce::String presetFolderKey(const juce::File& folder) const;
    juce::String presetFolderKeyFor(const juce::File& file) const;
    bool isTutorialPresetFolder(const juce::File& folder) const;
    bool isTutorialPresetLocation(const juce::File& file) const;
    std::vector<PresetFolderOption> collectPresetFolderOptions() const;
    void collectPresetFolders(const juce::File& folder,
                              const juce::String& key,
                              const juce::String& label,
                              std::vector<PresetFolderOption>& out) const;
    juce::File selectedPresetFile() const;
    juce::File guiStateFile() const;
    void loadGuiState();
    void saveGuiState();
    void loadThemePaletteOverrides();
    juce::File themeDirectory() const;
    juce::File themeDefaultFile(int themeIndex) const;
    std::unique_ptr<juce::XmlElement> createThemeXml(int themeIndex);
    void applyThemeXml(int themeIndex, const juce::XmlElement& xml);
    void resetThemeStyle();
    void showLoadThemeDialog();
    void showSaveThemeDialog();
    void loadThemeFromFile(int themeIndex, const juce::File& file);
    void saveThemeToFile(int themeIndex, const juce::File& file);
    void refreshPresetList();
    bool selectPresetByName(const juce::String& fileName);
    juce::String presetKey(const juce::File& file) const;
    void collectPresetFiles(const juce::File& folder);
    void showPresetMenu();
    void showFilterMenu();
    void showModelMenu();
    void showChoiceMenu(ModelComboBox& box);
    void showModMenu(PresetComboBox& box, const juce::String& parameterId);
    void showIrMenu();
    void closeBrowserPopups();
    void stepFilterType(int delta);
    void selectFilterTypeEdge(bool last);
    bool loadPreset(const juce::File& file);
    void applyPresetLoad(const juce::File& file, const juce::ValueTree& state,
                         int theme);
    void syncAfterHistoryChange();
    void requestHistoryStep(bool redo);
    void writePreset(const juce::File& file);
    void writePreset(const juce::File& file, const juce::String& description,
                     bool detachTutorial = false);
    void updatePresetSaveButtonState();
    void showSavePresetDialog(bool saveAs, bool restoringFromState = false);
    void persistSaveDialogState();
    void clearSaveDialogState();
    void restoreSaveDialogFromState();
    juce::String readPresetDescription(const juce::File& file) const;
    void showPresetContextMenu(int presetId, juce::Point<int> screenPosition);
    void showRenamePresetDialog(const juce::File& file);
    void renamePresetFile(const juce::File& file, const juce::File& target);
    void showDeletePresetDialog(const juce::File& file);
    void deletePresetFile(const juce::File& file);
    void showPresetFolderContextMenu(const juce::String& folderKey,
                                     juce::Point<int> screenPosition);
    void showRenamePresetFolderDialog(const juce::File& folder);
    void renamePresetFolder(const juce::File& folder, const juce::File& target);
    void showDeletePresetFolderDialog(const juce::File& folder);
    void deletePresetFolder(const juce::File& folder);
    void revealPresetFolder(const juce::File& folder);
    void revealPresetFile(const juce::File& file);
    void showPresetDialog(const juce::String& title,
                          const juce::String& message,
                          const juce::String& initialName,
                          const juce::String& acceptText,
                          std::function<void(const juce::String&)> onAccept);

    MacroSixAudioProcessor& processor;

    // Must outlive `content`: content holds a pointer to it while enabled.
    polyui::MonitorEffect monitorEffect;
#if KLANG_CRT_GPU
    std::unique_ptr<polyui::MonitorEffectGL> monitorGLEffect;
#endif

    MacroSixContent content;
#if KLANG_VIDEO_THEME
    // Sits behind the content and is only visible in the video theme.
    std::unique_ptr<VideoBackdrop> videoBackdrop;
#endif
    FullscreenButton fullscreenButton;
    LogoLabel titleLabel;
    LogoLabel subtitleLabel;
    int currentTheme = 2; // factory default: Mid-Dark (slots 0 Dark, 1 Cream, 2 Mid-Dark)
    int numbersMode = 1;
    int animationMode = 2; // 0 Off, 1 On, 2 Icon (hover toggle)
    bool monitorOn = true;
    bool monitorGpu = true; // internal: false after GL fallback
    double gpuStartedAt = 0.0;
    float monitorCurve = 0.0f;
    float monitorScan = 25.0f;
    float monitorGlow = 0.0f;
    bool guiStateDirty = false;
    juce::uint32 lastHostStateGeneration = 0;
    juce::String lastPresetProperty;
    juce::String currentPresetDescription;
    std::vector<juce::String> presetDescriptions;
    std::map<juce::String, juce::String> controlTooltips;
    std::set<juce::Component*> explanationAnchorComponents;
    juce::String lastLoadedPresetPath;
    juce::int64 lastLoadedPresetMtime = 0;
    juce::int64 lastLoadedPresetSize = -1;
    int presetLoadGeneration = 0;
    bool historyStepPending = false;
    MacroSixChoice* modelChoice = nullptr;
    MacroSixPushButton lfoFreeButton{ "Free" };
    MacroSixPushButton lfoModeButton{ "Mono LFO" };
    MacroSixPushButton lfoSyncButton{ "Synced" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        lfoFreeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        lfoModeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        lfoSyncAttachment;
    std::unique_ptr<MacroSixKnob> lfoDivisionKnob;
    bool lastLfoSync = false;
    MacroSixPushButton lfo2FreeButton{ "Free" };
    MacroSixPushButton lfo2ModeButton{ "Mono LFO" };
    MacroSixPushButton lfo2SyncButton{ "Synced" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        lfo2FreeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        lfo2ModeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        lfo2SyncAttachment;
    std::unique_ptr<MacroSixKnob> lfo2DivisionKnob;
    bool lastLfo2Sync = false;
    MacroSixPushButton lfo3FreeButton{ "Free" };
    MacroSixPushButton lfo3ModeButton{ "Mono LFO" };
    MacroSixPushButton lfo3SyncButton{ "Synced" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        lfo3FreeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        lfo3ModeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        lfo3SyncAttachment;
    std::unique_ptr<MacroSixKnob> lfo3DivisionKnob;
    bool lastLfo3Sync = false;
    SectionTitleSwitch lfoTitleSwitch;
    int lfoPanelMode = 0;
    void setLfoPanelMode(int mode, bool store);

    // MACRO OSC: one family-parameterised body. Braids shows TIMBRE + COLOR,
    // Plaits shows HARMONICS + TIMBRE + MORPH; the third slot stays hidden for
    // Braids so the section geometry never moves.
    SectionTitleSwitch macroOscTitleSwitch;
    std::array<juce::Label, 3> macroSlotTitle;
    std::array<juce::Label, 3> macroSlotDescription;
    std::array<juce::String, 3> macroSlotTitleText;
    std::array<int, 3> macroKnobIndex { 1, 2, -1 };
    std::array<std::unique_ptr<MacroSixKnob>, 4> macroKnobs;
    std::unique_ptr<MacroSixKnob> noiseKnob;
    std::unique_ptr<MacroSixKnob> auxOscKnob;
    std::unique_ptr<MacroSixKnob> oscTrimSlider;
    SectionTitleSwitch noiseTitleSwitch;
    juce::Label noiseOscDescription;
    enum class NoiseSliderView
    {
        AuxOsc = 0,
        Noise = 1,
        Trim = 2
    };
    NoiseSliderView noiseSliderView = NoiseSliderView::AuxOsc;
    NoiseSliderView effectiveNoiseSliderViewFor(int model) const;
    void loadNoiseSliderViewFromState();
    void setNoiseSliderView(NoiseSliderView view, bool store);
    std::unique_ptr<MacroSixKnob> noiseTiltKnob;
    juce::Label noiseTiltCaption;
    juce::Label noiseTiltValue;
    juce::Label modelDescriptionLabel;
    juce::Label macroTuningLabel;
    std::unique_ptr<MacroSixKnob> tuningKnob;
    std::unique_ptr<MacroSixKnob> fineTuningKnob;
    std::unique_ptr<MacroSixKnob> bendRangeKnob;
    // Session memory for the oscTrim slider: calibrated per-model defaults plus
    // the user's manual overrides for the running session. Model switches
    // restore the remembered value; external state restores (preset/host)
    // overwrite the memory with the stored trim.
    std::array<float, modelcatalog::count> modelTrimMemory {};
    juce::uint32 lastOscTrimStateGeneration = 0;
    int oscTrimTrackedModel = -1;
    float oscTrimTrackedValue = 0.0f;
    bool applyingModelTrim = false;
    int currentModelIndex() const;
    void initOscTrimTracking();
    void setOscTrimParameter(float trimDb);
    void reconcileOscTrimTracking();
    int macroFamily = -1;
    void layoutMacroOscBody(juce::Rectangle<int> frame);
    void selectFamily(OscFamily family);
    void applyNoiseOscControls();
    MacroSixKnob* macroKnobForSlot(int slot) const;

    FlashTextButton prevModelButton{ "<" };
    FlashTextButton nextModelButton{ ">" };
    FilterSubtypeChoice* filterSubtypeControl = nullptr;
    std::unique_ptr<FilterResponseGraph> filterResponseGraph;
    std::unique_ptr<EnvelopeGraph> filterEnvGraph;
    std::unique_ptr<EnvelopeGraph> auxEnvGraph;
    std::unique_ptr<EnvelopeGraph> ampEnvGraph;
    int lastFilterType = -1;
    PresetComboBox presetBox;
    FlashTextButton prevPresetButton{ "<" };
    FlashTextButton nextPresetButton{ ">" };
    FlashTextButton presetSaveButton{ "Save" };
    FlashTextButton presetSaveAsButton{ "Save As" };
    MacroSixPushButton glideButton{ "Glide" };
    MacroSixPushButton glideAlwaysButton{ "Always" };
    std::unique_ptr<MacroSixKnob> glideTimeKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> glideAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        glideAlwaysAttachment;
    MacroSixPushButton latchButton{ "LATCH" };
    MacroSixPushButton killButton{ "KILL" };
    // Master FX chain section in the title bar, left to right as in the
    // mockup: [bar] ER (mix) > Comp > Tape ... . The bar is the master
    // bypass in the mod-slot switch style, the "..." button opens the
    // overlay. Parameter IDs stay irEnabled/irMix/compEnabled/tapeEnabled/
    // masterFxEnabled.
    ModSlotSwitch masterFxSwitch;
    MacroSixPushButton erButton{ "ER" };
    std::unique_ptr<MacroSixKnob> erMixKnob;
    FxChainArrow fxChainArrow1;
    FxChainArrow fxChainArrow2;
    MacroSixPushButton compButton{ "COMP" };
    MacroSixPushButton tapeButton{ "TAPE" };
    MacroSixPushButton fxTitleButton{ "FX:" };
    // Frame around the whole chain plus the grey wash used while it is off.
    MacroSixSectionFrame masterFxFrame;
    MasterFxDimOverlay masterFxDim;
    bool lastMasterFxOn = true;
    void updateMasterFxDim();
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        masterFxAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> erAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        compAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        tapeAttachment;
    SettingsGearButton settingsButton{ juce::String::fromUTF8(
        "\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2") };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> latchAttachment;
    FlashTextButton undoButton{ "<" };
    FlashTextButton redoButton{ ">" };
    juce::Label undoLabel;
    juce::Label redoLabel;
    std::vector<juce::File> presetFiles;
    // Shared two-column browser used by the preset and filter menus.
    std::unique_ptr<BrowserPopup> presetBrowser;
    std::unique_ptr<BrowserPopup> filterBrowser;
    std::unique_ptr<BrowserPopup> modelBrowser;
    std::unique_ptr<BrowserPopup> choiceBrowser;
    std::unique_ptr<BrowserPopup> modBrowser;
    std::unique_ptr<BrowserPopup> irBrowser;
    // Mode-A hover tips for closed combos (content coords, scale 1).
    std::unique_ptr<polyui::HoverExplanationTipController> hoverExplanationTips;
    juce::String choiceParamId;
    juce::String modBrowserParamId;
    juce::Component::SafePointer<PresetComboBox> modBrowserCombo;
    MacroSixChoice* filterTypeChoice = nullptr;
    MacroSixKnob* masterVolume = nullptr;
    std::unique_ptr<GuiSettingsOverlay> settingsOverlay;
    std::unique_ptr<juce::FileChooser> themeFileChooser;
    std::unique_ptr<MasterFxOverlay> masterFxOverlay;
    std::unique_ptr<TutorialOverlay> tutorialOverlay;
    std::unique_ptr<TutorialImageViewer> tutorialImageViewer;
    bool tutorialDocked = false;
    int tutorialPreDockWidth = 0;
    int tutorialPreDockHeight = 0;
    static constexpr int tutorialDockBaseWidth = 390;
    std::unique_ptr<juce::Component> scope;
    std::unique_ptr<juce::Component> levelMeter;

    std::vector<std::unique_ptr<juce::Component>> controls;
    std::array<std::vector<juce::Component*>, 5> columns;
    std::array<juce::Label, 5> sectionLabels;

    // Both mod combos use a custom popup so sections appear as submenus.
    std::array<PresetComboBox, kModSlotCount> modSourceBox;
    std::array<PresetComboBox, kModSlotCount> modDestBox;
    juce::Label modSourceHeader;
    juce::Label modDestHeader;
    juce::Label modAmountHeader;
    HorizontalSeparator modSeparator;
    std::array<MacroSixSlider, kModSlotCount> modAmountSlider;
    std::array<juce::Label, kModSlotCount> modAmountValue;
    std::array<ModSlotSwitch, kModSlotCount> modSlotSwitch;
    std::array<std::unique_ptr<juce::ParameterAttachment>,
               kModSlotCount> modSlotSwitchAttachment;
    // Keeps the source/dest combos in sync with preset/automation changes. A
    // plain combo attachment cannot be used because the item text is the leaf
    // name while the item id stays the choice index + 1.
    std::array<std::unique_ptr<juce::ParameterAttachment>, kModSlotCount> modSourceAttachment;
    std::array<std::unique_ptr<juce::ParameterAttachment>, kModSlotCount> modDestAttachment;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,
               kModSlotCount> modAmountAttachment;

    // The matrix starts with one row and grows on demand. Once a page is full,
    // the title switch exposes the next page of slots.
    SectionPageSwitch modPageSwitch;
    DashedAddButton modAddButton;
    int modVisibleSlots = 1;
    int modPage = 0;
    void syncModMatrixSlots();
    void updateModSlotVisuals(int index);

    juce::Label tuningLabel;
    juce::Label harmonicsTitle;
    juce::Label timbreTitle;
    juce::Label morphTitle;
    juce::Label masterTitle;





    // Voices section built from ui/voices.json (defaults when missing).
    std::unique_ptr<UiSectionBuilder> voicesSection;
    std::unique_ptr<UiSectionBuilder> filterSection;
    std::unique_ptr<UiSectionBuilder> filterEnvSection;
    std::unique_ptr<UiSectionBuilder> auxEnvSection;
    std::unique_ptr<UiSectionBuilder> ampEnvSection;
    std::unique_ptr<UiSectionBuilder> glideSection;
    std::unique_ptr<UiSectionBuilder> voiceHoldSection;
    std::unique_ptr<UiSectionBuilder> ampSection;
    std::unique_ptr<UiSectionBuilder> lfoSection;
    std::unique_ptr<UiSectionBuilder> lfo2Section;
    std::unique_ptr<UiSectionBuilder> lfo3Section;
    std::unique_ptr<UiSectionBuilder> macroOscSection;
    std::unique_ptr<UiSectionBuilder> modMatrixSection;
    std::unique_ptr<UiSectionBuilder> scopeSection;
    std::unique_ptr<UiSectionBuilder> filterModsSection;
    std::unique_ptr<PresetNameDialog> presetDialog;

    // Sequencer panel behind the AMP ENV section.
    SectionTitleSwitch ampEnvTitleSwitch;
    SectionTitleSwitch filterEnvTitleSwitch;
    int envPanelMode = 0;
    void setEnvPanelMode(int mode, bool store);
    std::array<std::unique_ptr<MacroSixKnob>, 5> seqFaders;
    std::unique_ptr<SeqStepLight> seqLight;
    std::unique_ptr<SeqFaderStrip> seqStrip;
    std::unique_ptr<MacroSixKnob> seqRangeKnob;
    std::unique_ptr<MacroSixKnob> seqRateKnob;
    std::unique_ptr<MacroSixKnob> seqDivisionKnob;
    MacroSixPushButton seqSyncButton{ "Sync" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        seqSyncAttachment;
    int seqPanelMode = 0;
    void setSeqPanelMode(int mode, bool store);
    void layoutGlideRow(juce::Rectangle<int> frame);
    void layoutModMatrixSection(juce::Rectangle<int> frame, const UiNodeSpec& node);
    juce::File voicesSectionFile() const;
    juce::File uiSectionFile(const juce::String& fileName) const;
    void installFactoryPresets();
    void installFactoryThemes();
    void installFactoryTutorials();

    int lastModel = -1;
    juce::String lastUnisonCaption;
    // Save / Save As dialog persistence: 0 none, 1 Save, 2 Save As.
    int activeSaveDialogMode = 0;
    juce::String activeSaveDialogTargetKey;
    juce::String lastSaveDialogSignature;
};
