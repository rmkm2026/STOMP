#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "StompCommon.h"
#include "WahModuleView.h"

#include <array>
#include <functional>
#include <memory>

namespace rmkm::stompui
{
// =========================================================================
//  Single fixed-size pedalboard slot (220 x 572): drag header + module view
// =========================================================================
class SlotCard : public juce::Component,
                 public juce::DragAndDropTarget
{
public:
    SlotCard (StompProcessor& p, int idx);

    void updateFromState (double sampleRate);
    stomp::PedalId getCurrentPedal() const noexcept { return currentPedal; }

    std::function<void (int, int)> onSwapRequested;

    void paint (juce::Graphics& g) override;
    void paintOverChildren (juce::Graphics& g) override;
    void resized() override;

    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp   (const juce::MouseEvent& e) override;

    // DragAndDropTarget
    bool isInterestedInDragSource (const SourceDetails& dragSourceDetails) override;
    void itemDragEnter (const SourceDetails& dragSourceDetails) override;
    void itemDragExit  (const SourceDetails& dragSourceDetails) override;
    void itemDropped   (const SourceDetails& dragSourceDetails) override;

private:
    void openPedalMenu (juce::Component* target);
void openPresetMenu (juce::Component* target);
    void openPresetSaveBox();
    void closePresetSaveBox();
    StompProcessor& proc;
    int slotIndex = 0;
    stomp::PedalId currentPedal = stomp::PedalId::Empty;
    bool dragStarted = false;
    bool dragHover   = false;

    FlatBtn btnPedal     { "Empty v", kAccentDim, kAccent, kText };
    FlatBtn btnClear     { "x", kRedDim, kRed, kText };
    FlatBtn btnEmptyLoad { "+ LOAD WAH", kAccentDim, kAccent, kText };

    std::unique_ptr<WahModuleView> wahView;
std::unique_ptr<juce::TextEditor> presetSaveEditor;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SlotCard)
};

// =========================================================================
//  Help & Signal Flow Overlay (based on MB5)
// =========================================================================
class StompHelpOverlay : public juce::Component
{
public:
    StompHelpOverlay();

    std::function<void()> onClose;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;

private:
    juce::Rectangle<float> getCardBounds() const
    {
        return getLocalBounds().toFloat().reduced (80.0f, 56.0f);
    }

    FlatBtn closeBtn { "[X]", kOutputDim, kOutput, kOutput };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StompHelpOverlay)
};

} // namespace rmkm::stompui

// =========================================================================
//  StompEditor - Main 1160 x 680 pedalboard window
// =========================================================================
class StompEditor : public juce::AudioProcessorEditor,
                    public juce::DragAndDropContainer,
                    private juce::Timer
{
public:
    explicit StompEditor (StompProcessor& p);
    ~StompEditor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    bool keyPressed (const juce::KeyPress& key) override;

private:
    void timerCallback() override;
    void toggleHelp();
    void showPresetMenu();
    void openSaveAsBox();
    void closeSaveAsBox();

    StompProcessor& proc;

    // Layout rects painted by StompEditor
    juce::Rectangle<int> headerRect;
    juce::Rectangle<int> bottomRect;
    juce::Rectangle<int> deltaPillRect;
    juce::Rectangle<int> srBadgeRect;
    juce::Rectangle<int> inReadoutRect;
    juce::Rectangle<int> chainRect;
    juce::Rectangle<int> outReadoutRect;

    // Header bar
    rmkm::stompui::FlatBtn btnBypass    { "BYPASS", rmkm::stompui::kRedDim, rmkm::stompui::kRed, rmkm::stompui::kText };
    rmkm::stompui::FlatBtn btnUndo      { "Undo",   rmkm::stompui::kAccentDim, rmkm::stompui::kAccent, rmkm::stompui::kText };
    rmkm::stompui::FlatBtn btnRedo      { "Redo",   rmkm::stompui::kAccentDim, rmkm::stompui::kAccent, rmkm::stompui::kText };
    rmkm::stompui::FlatBtn btnReset     { "Reset",  rmkm::stompui::kAccentDim, rmkm::stompui::kAccent, rmkm::stompui::kText };
    std::array<std::unique_ptr<rmkm::stompui::FlatBtn>, rmkm::stomp::kNumCompare> compareBtns;
    rmkm::stompui::FlatBtn btnPreset    { "Default v", rmkm::stompui::kCard, rmkm::stompui::kBorder, rmkm::stompui::kText };
    rmkm::stompui::FlatBtn btnSave      { "S", rmkm::stompui::kAccentDim, rmkm::stompui::kAccent, rmkm::stompui::kText };
    rmkm::stompui::FlatBtn btnAdd       { "+", rmkm::stompui::kAccentDim, rmkm::stompui::kAccent, rmkm::stompui::kText };
    rmkm::stompui::FlatBtn btnDelta     { "DELTA", rmkm::stompui::kOutputDim, rmkm::stompui::kOutput, rmkm::stompui::kOutput };
    rmkm::stompui::FlatBtn btnDeltaMode { "RMS", rmkm::stompui::kCard, rmkm::stompui::kBorder, rmkm::stompui::kMuted };
    rmkm::stompui::FlatBtn btnHelp      { "? HELP", rmkm::stompui::kOutputDim, rmkm::stompui::kOutput, rmkm::stompui::kOutput };
    std::unique_ptr<juce::TextEditor> saveAsEditor;

    // 5 Pedalboard slots
    std::array<std::unique_ptr<rmkm::stompui::SlotCard>, rmkm::stomp::kNumSlots> slotCards;

    // Bottom master bar
    rmkm::stompui::FlatSlider masterMixSld { rmkm::stompui::kAccent };
    rmkm::stompui::NumBox     masterMixBox { 0.0f, 100.0f, 100.0f };

    // Help overlay
    rmkm::stompui::StompHelpOverlay helpOverlay;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StompEditor)
};

// Author: RMK Mykolaiv | Code assistance: Gemini | Inspired by Sonitus:wahwah | License: GPL-3.0-or-later
