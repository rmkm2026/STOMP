#include "PluginEditor.h"

namespace rmkm::stompui
{
// =========================================================================
//  SlotCard
// =========================================================================
SlotCard::SlotCard (StompProcessor& p, int idx)
    : proc (p), slotIndex (idx)
{
    setMouseCursor (juce::MouseCursor::NormalCursor);

    btnPedal.setFontSize (10.5f, true);
    btnPedal.onClick = [this]() { openPresetMenu (&btnPedal); };
    btnPedal.onRightClick = [this]() { openPresetMenu (&btnPedal); };
    addChildComponent (btnPedal);
   
    btnClear.setFontSize (10.5f, true);
    btnClear.onClick = [this]()
    {
        proc.setSlotPedal (slotIndex, stomp::PedalId::Empty);
    };
    addChildComponent (btnClear);

    btnEmptyLoad.setFontSize (11.0f, true);
    btnEmptyLoad.onClick = [this]() { openPedalMenu (&btnEmptyLoad); };
    addChildComponent (btnEmptyLoad);

    wahView = std::make_unique<WahModuleView> (proc.apvts, slotIndex);
    wahView->onResetInPk = [this]() { proc.resetSlotInPk (slotIndex); };
    addChildComponent (*wahView);

    updateFromState (proc.getCurrentSampleRate());
}
void SlotCard::updateFromState (double sampleRate)
{
    const auto idStr = stomp::slotParamId (slotIndex, stomp::masterIds::pedalKey);
    const int rawPid = static_cast<int> (std::lround (stomp::loadParamRaw (proc.apvts, idStr, 0.0f)));
    const auto pid   = stomp::pedalIdFromInt (rawPid);

    const bool isWah = (pid == stomp::PedalId::Wah);
    if (pid != currentPedal)
    {
        currentPedal = pid;
        if (!isWah && presetSaveEditor != nullptr)
            closePresetSaveBox();
        repaint();
    }

    if (wahView != nullptr)
        wahView->setVisible (isWah);
    btnClear.setVisible (isWah);
    btnPedal.setVisible (isWah);
    btnEmptyLoad.setVisible (!isWah);

    if (isWah)
    {
        btnPedal.setText (proc.getSlotPresetName (slotIndex) + " v");
        btnPedal.setActive (true);
        if (wahView != nullptr)
            wahView->updateTelemetry (proc.getSlotEnvPos (slotIndex), proc.getSlotInPkDb (slotIndex), sampleRate);
    }
}

void SlotCard::paint (juce::Graphics& g)
{
    auto card = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (kCard);
    g.fillRoundedRectangle (card, 6.0f);
    g.setColour (kBorder);
    g.drawRoundedRectangle (card, 6.0f, 1.0f);

    // Header strip background (drag handle)
    auto hdr = juce::Rectangle<float> (1.0f, 1.0f, static_cast<float> (getWidth() - 2), static_cast<float> (stomp::kSlotHeaderH - 1));
    g.setColour (kBox.withAlpha (0.75f));
    g.fillRoundedRectangle (hdr, 5.0f);
    g.fillRect (1.0f, static_cast<float> (stomp::kSlotHeaderH - 6), static_cast<float> (getWidth() - 2), 6.0f);

    // 2x3 grip dots (pure vector)
    g.setColour (kMuted.withAlpha (0.65f));
    for (int col = 0; col < 2; ++col)
    {
        for (int row = 0; row < 3; ++row)
        {
            g.fillRect (8.0f + static_cast<float> (col) * 4.0f,
                        9.0f + static_cast<float> (row) * 4.0f,
                        2.0f, 2.0f);
        }
    }

    // Slot index label S1..S5
    g.setColour (currentPedal == stomp::PedalId::Empty ? kMuted : kAccent);
    g.setFont (monoFont (10.5f, true));
    g.drawText ("S" + juce::String (slotIndex + 1), 19, 4, 24, 22, juce::Justification::centredLeft, false);

    g.setColour (kBorder);
    g.drawHorizontalLine (stomp::kSlotHeaderH - 1, 1.0f, static_cast<float> (getWidth() - 1));

    // Empty slot visual frame
    if (currentPedal == stomp::PedalId::Empty)
    {
        auto body = juce::Rectangle<float> (14.0f, static_cast<float> (stomp::kSlotHeaderH + 22),
                                            static_cast<float> (getWidth() - 28),
                                            static_cast<float> (getHeight() - stomp::kSlotHeaderH - 44));
        const float dashes[2] = { 5.0f, 5.0f };
        juce::Path rectPath;
        rectPath.addRoundedRectangle (body, 6.0f);
        juce::Path dashed;
        juce::PathStrokeType (1.2f).createDashedStroke (dashed, rectPath, dashes, 2);
        g.setColour (kBorder.brighter (0.12f));
        g.strokePath (dashed, juce::PathStrokeType (1.2f));

        g.setColour (kMuted.withAlpha (0.65f));
        g.setFont (monoFont (10.0f, true));
        g.drawText ("EMPTY SLOT " + juce::String (slotIndex + 1),
                    0, getHeight() / 2 - 44, getWidth(), 18, juce::Justification::centred, false);

        g.setColour (kMuted.withAlpha (0.45f));
        g.setFont (uiFont (10.0f));
        g.drawText ("Drag header to swap slots",
                    16, getHeight() / 2 + 22, getWidth() - 32, 18, juce::Justification::centred, false);
    }
}

void SlotCard::paintOverChildren (juce::Graphics& g)
{
    if (dragHover)
    {
        auto r = getLocalBounds().toFloat().reduced (1.5f);
        g.setColour (kAccent.withAlpha (0.10f));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (kAccent);
        g.drawRoundedRectangle (r, 6.0f, 2.0f);
    }
}

void SlotCard::resized()
{
    btnPedal.setBounds (46, 4, 140, 22);
    if (presetSaveEditor != nullptr)
        presetSaveEditor->setBounds (btnPedal.getBounds());
    btnClear.setBounds (getWidth() - 28, 4, 20, 22);

    const int bodyH = std::max (0, getHeight() - stomp::kSlotHeaderH);
    if (wahView != nullptr)
        wahView->setBounds (0, stomp::kSlotHeaderH, getWidth(), bodyH);

    const int bw = 126;
    const int bh = 30;
    btnEmptyLoad.setBounds ((getWidth() - bw) / 2, getHeight() / 2 - 16, bw, bh);
}

void SlotCard::mouseDown (const juce::MouseEvent& e)
{
    dragStarted = false;
    if (e.mods.isPopupMenu() && e.y < stomp::kSlotHeaderH)
        openPedalMenu (this);
}

void SlotCard::mouseDrag (const juce::MouseEvent& e)
{
    if (dragStarted || e.mods.isPopupMenu())
        return;

    if (e.getMouseDownY() < stomp::kSlotHeaderH && e.getDistanceFromDragStart() >= 5)
    {
        if (auto* dnd = juce::DragAndDropContainer::findParentDragContainerFor (this))
        {
            dragStarted = true;
            auto snap = createComponentSnapshot (juce::Rectangle<int> (0, 0, getWidth(), stomp::kSlotHeaderH));
            dnd->startDragging (juce::var (slotIndex), this, juce::ScaledImage (snap), false);
        }
    }
}

void SlotCard::mouseUp (const juce::MouseEvent&)
{
    dragStarted = false;
}

bool SlotCard::isInterestedInDragSource (const SourceDetails& d)
{
    if (!d.description.isInt())
        return false;
    const int src = static_cast<int> (d.description);
    return src >= 0 && src < stomp::kNumSlots && src != slotIndex;
}

void SlotCard::itemDragEnter (const SourceDetails&)
{
    dragHover = true;
    repaint();
}

void SlotCard::itemDragExit (const SourceDetails&)
{
    dragHover = false;
    repaint();
}

void SlotCard::itemDropped (const SourceDetails& d)
{
    dragHover = false;
    repaint();
    if (!d.description.isInt())
        return;
    const int src = static_cast<int> (d.description);
    if (src >= 0 && src < stomp::kNumSlots && src != slotIndex && onSwapRequested)
        onSwapRequested (src, slotIndex);
}

void SlotCard::openPedalMenu (juce::Component* target)
{
    juce::PopupMenu menu;
    menu.addItem (1, "Empty", true, currentPedal == stomp::PedalId::Empty);
    menu.addItem (2, "WAH",   true, currentPedal == stomp::PedalId::Wah);

    menu.addSeparator();
    menu.addItem (10, "Move Left",  slotIndex > 0);
    menu.addItem (11, "Move Right", slotIndex < stomp::kNumSlots - 1);

    menu.showMenuAsync (
        juce::PopupMenu::Options().withTargetComponent (target),
        [sp = juce::Component::SafePointer<SlotCard> (this)] (int r)
        {
            if (sp == nullptr || r == 0) return;
            if (r == 1)      sp->proc.setSlotPedal (sp->slotIndex, stomp::PedalId::Empty);
            else if (r == 2) sp->proc.setSlotPedal (sp->slotIndex, stomp::PedalId::Wah);
            else if (r == 10 && sp->slotIndex > 0)
                sp->proc.swapSlots (sp->slotIndex, sp->slotIndex - 1);
            else if (r == 11 && sp->slotIndex < stomp::kNumSlots - 1)
                sp->proc.swapSlots (sp->slotIndex, sp->slotIndex + 1);
        });
}
void SlotCard::openPresetMenu (juce::Component* target)
{
    if (currentPedal == stomp::PedalId::Empty)
        return;

    const auto curName = proc.getSlotPresetName (slotIndex);
    const auto users   = proc.getSlotPresetList (slotIndex);

    juce::PopupMenu menu;
    menu.addItem (1, "Default", true, curName.equalsIgnoreCase ("Default"));

    if (users.size() > 0)
    {
        menu.addSeparator();
        for (int i = 0; i < users.size(); ++i)
            menu.addItem (100 + i, users[i], true, curName == users[i]);
    }

    const bool canOverwrite = !curName.equalsIgnoreCase ("Default") && users.contains (curName);
    menu.addSeparator();
    menu.addItem (2, "Save Preset", canOverwrite);
    menu.addItem (3, "Save Preset As...");

    if (users.size() > 0)
    {
        juce::PopupMenu delMenu;
        for (int i = 0; i < users.size(); ++i)
            delMenu.addItem (500 + i, users[i]);
        menu.addSubMenu ("Delete Preset", delMenu);
    }

    menu.showMenuAsync (
        juce::PopupMenu::Options().withTargetComponent (target),
        [sp = juce::Component::SafePointer<SlotCard> (this), users, curName] (int r)
        {
            if (sp == nullptr || r == 0) return;
            if (r == 1)
                sp->proc.loadSlotPreset (sp->slotIndex, "Default");
            else if (r == 2)
                sp->proc.saveSlotPreset (sp->slotIndex, curName);
            else if (r == 3)
                sp->openPresetSaveBox();
            else if (r >= 100 && r < 500 && (r - 100) < users.size())
                sp->proc.loadSlotPreset (sp->slotIndex, users[r - 100]);
            else if (r >= 500 && (r - 500) < users.size())
                sp->proc.deleteSlotPreset (sp->slotIndex, users[r - 500]);
        });
}

void SlotCard::openPresetSaveBox()
{
    if (presetSaveEditor != nullptr)
    {
        presetSaveEditor->grabKeyboardFocus();
        return;
    }

    presetSaveEditor = std::make_unique<juce::TextEditor>();
    presetSaveEditor->setBounds (btnPedal.getBounds());
    presetSaveEditor->setFont (uiFont (10.5f));
    presetSaveEditor->setWantsKeyboardFocus (true);
    presetSaveEditor->setSelectAllWhenFocused (true);
    presetSaveEditor->setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0c0f14));
    presetSaveEditor->setColour (juce::TextEditor::textColourId, kText);
    presetSaveEditor->setColour (juce::TextEditor::outlineColourId, kAccent);
    presetSaveEditor->setColour (juce::TextEditor::focusedOutlineColourId, kAccent);
    const auto cur = proc.getSlotPresetName (slotIndex);
    presetSaveEditor->setText (cur.equalsIgnoreCase ("Default") ? "" : cur, false);

    presetSaveEditor->onReturnKey = [this]()
    {
        if (presetSaveEditor != nullptr)
        {
            const auto name = presetSaveEditor->getText();
            presetSaveEditor->onReturnKey = nullptr;
            presetSaveEditor->onEscapeKey = nullptr;
            proc.saveSlotPreset (slotIndex, name);
        }
        closePresetSaveBox();
    };
    presetSaveEditor->onEscapeKey = [this]() { closePresetSaveBox(); };

    addAndMakeVisible (*presetSaveEditor);
    presetSaveEditor->grabKeyboardFocus();
    presetSaveEditor->selectAll();
}

void SlotCard::closePresetSaveBox()
{
    if (presetSaveEditor != nullptr)
    {
        presetSaveEditor->onReturnKey = nullptr;
        presetSaveEditor->onEscapeKey = nullptr;
    }
    juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<SlotCard> (this)]()
    {
        if (sp != nullptr)
        {
            sp->presetSaveEditor.reset();
            sp->repaint();
        }
    });
}
// =========================================================================
//  StompHelpOverlay
// =========================================================================
StompHelpOverlay::StompHelpOverlay()
{
    closeBtn.setFontSize (10.5f, true);
    closeBtn.onClick = [this]() { if (onClose) onClose(); };
    addAndMakeVisible (closeBtn);
}

void StompHelpOverlay::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xb80a0d12));
    auto card = getCardBounds();
    g.setColour (kCard);
    g.fillRoundedRectangle (card, 8.0f);
    g.setColour (kBorder.brighter (0.25f));
    g.drawRoundedRectangle (card, 8.0f, 1.4f);

    const float x = card.getX() + 26.0f;
    const float w = card.getWidth() - 52.0f;

    g.setColour (kText);
    g.setFont (uiFont (20.0f, true));
    g.drawText ("STOMP  -  HELP & SIGNAL FLOW", static_cast<int> (x), static_cast<int> (card.getY() + 18),
                static_cast<int> (w - 80), 26, juce::Justification::centredLeft, false);

    g.setColour (kMuted);
    g.setFont (uiFont (11.5f));
    g.drawText ("5-slot pedalboard host  |  Press ESC or click outside to close",
                static_cast<int> (x), static_cast<int> (card.getY() + 44),
                static_cast<int> (w - 80), 18, juce::Justification::centredLeft, false);

    // Signal flow diagram
    const float flowY = card.getY() + 74.0f;
    g.setColour (kAccent);
    g.setFont (uiFont (11.5f, true));
    g.drawText ("SIGNAL FLOW", static_cast<int> (x), static_cast<int> (flowY), 200, 16, juce::Justification::centredLeft, false);

    auto boxArea = juce::Rectangle<float> (x, flowY + 20.0f, w, 74.0f);
    g.setColour (kBox);
    g.fillRoundedRectangle (boxArea, 5.0f);
    g.setColour (kBorder);
    g.drawRoundedRectangle (boxArea, 5.0f, 1.0f);

    const char* nodes[7] = { "INPUT\nStereo", "SLOT 1\n+ Mix", "SLOT 2\n+ Mix", "SLOT 3\n+ Mix", "SLOT 4\n+ Mix", "SLOT 5\n+ Mix", "MASTER\nMix / Delta" };
    const int n = 7;
    const float gap = 14.0f;
    const float bw = (w - 28.0f - gap * static_cast<float> (n - 1)) / static_cast<float> (n);
    for (int i = 0; i < n; ++i)
    {
        const float bx = boxArea.getX() + 14.0f + static_cast<float> (i) * (bw + gap);
        const float by = boxArea.getY() + 14.0f;
        const auto nr  = juce::Rectangle<float> (bx, by, bw, 46.0f);
        g.setColour (i == 6 ? kOutputDim : kCard);
        g.fillRoundedRectangle (nr, 4.0f);
        g.setColour (i == 6 ? kOutput : kAccent.withAlpha (0.7f));
        g.drawRoundedRectangle (nr, 4.0f, 1.0f);
        g.setColour (kText);
        g.setFont (uiFont (10.0f, true));
        g.drawFittedText (nodes[i], nr.toNearestInt().reduced (4), juce::Justification::centred, 2);

        if (i < n - 1)
        {
            const float ax0 = nr.getRight() + 2.0f;
            const float ax1 = nr.getRight() + gap - 2.0f;
            const float ay  = nr.getCentreY();
            g.setColour (kMuted);
            g.drawArrow (juce::Line<float> (ax0, ay, ax1, ay), 1.4f, 5.0f, 5.0f);
        }
    }

    // 3 Reference columns
    const float colY = flowY + 114.0f;
    const float cw   = (w - 32.0f) / 3.0f;
    g.setColour (kAccent);
    g.setFont (uiFont (11.5f, true));
    g.drawText ("BOARD & SLOTS",  static_cast<int> (x),                static_cast<int> (colY), static_cast<int> (cw), 16, juce::Justification::centredLeft, false);
    g.drawText ("WAH MODULE",     static_cast<int> (x + cw + 16),      static_cast<int> (colY), static_cast<int> (cw), 16, juce::Justification::centredLeft, false);
    g.drawText ("CONTROLS & I/O", static_cast<int> (x + 2 * (cw + 16)),static_cast<int> (colY), static_cast<int> (cw), 16, juce::Justification::centredLeft, false);

    const juce::String c1 =
        "- Drag slot header (S1..S5 grip) onto another slot to swap pedalId and all parameters.\n"
        "- Host automation stays bound to slot numbers s0_..s4_.\n"
        "- A / B / C / D: Instant compare slots (RMB copies current state into slot).\n"
        "- Presets: Default + user XML. S overwrites current, + creates new.\n"
        "- DELTA: Auditions Processed minus Dry with RMS or LUFS-M diff readout.";

    const juce::String c2 =
        "- True stereo TPT/ZDF SVF Peaking filter, 0-sample latency.\n"
        "- MAN: Manual pedal sweep (0..100).\n"
        "- AUTO: Cosine LFO synced to TEMPO (1..300 BPM); WAH sets start phase.\n"
        "- TRIG: One-shot envelope (THR, ATK, REL, 3 dB hysteresis). IN PK resets on click.\n"
        "- OUTPUT (0..+30 dB) acts strictly pre DRY / WET (0% passes pure dry).";

    const juce::String c3 =
        "- NumBox: LMB drag up/down, Shift fine drag, Double-click default, Mouse wheel step.\n"
        "- Exact input: RMB on NumBox (accepts comma/dot, k, dB, Hz, ms, BPM, %). Confirm with Enter, cancel with Esc.\n"
        "- Bottom IN / OUT readouts: click to reset held peak values.\n"
        "- Default state is acoustically neutral (LOW/HIGH GAIN = 0 dB, OUTPUT = 0 dB).";

    g.setColour (kText.withAlpha (0.88f));
    g.setFont (uiFont (11.2f));
    const int colH = static_cast<int> (card.getBottom() - colY - 56.0f);
    g.drawFittedText (c1, static_cast<int> (x),                 static_cast<int> (colY + 22), static_cast<int> (cw), colH, juce::Justification::topLeft, 30);
    g.drawFittedText (c2, static_cast<int> (x + cw + 16),       static_cast<int> (colY + 22), static_cast<int> (cw), colH, juce::Justification::topLeft, 30);
    g.drawFittedText (c3, static_cast<int> (x + 2 * (cw + 16)), static_cast<int> (colY + 22), static_cast<int> (cw), colH, juce::Justification::topLeft, 30);

    g.setColour (kBorder);
    g.drawHorizontalLine (static_cast<int> (card.getBottom() - 34), x, x + w);
    g.setColour (kMuted);
    g.setFont (monoFont (10.5f));
    g.drawText ("Inspired by Sonitus:wahwah  |  0-sample latency  |  GPL-3.0-or-later",
                static_cast<int> (x), static_cast<int> (card.getBottom() - 28),
                static_cast<int> (w * 0.65f), 20, juce::Justification::centredLeft, false);
    g.drawText ("STOMP v1.0.0  |  RMK Mykolaiv",
                static_cast<int> (x + w * 0.65f), static_cast<int> (card.getBottom() - 28),
                static_cast<int> (w * 0.35f), 20, juce::Justification::centredRight, false);
}

void StompHelpOverlay::resized()
{
    auto c = getCardBounds();
    closeBtn.setBounds (static_cast<int> (c.getRight()) - 76, static_cast<int> (c.getY()) + 18, 52, 26);
}

void StompHelpOverlay::mouseDown (const juce::MouseEvent& e)
{
    if (!getCardBounds().contains (e.position) && onClose)
        onClose();
}

} // namespace rmkm::stompui

// =========================================================================
//  StompEditor
// =========================================================================
StompEditor::StompEditor (StompProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    using namespace rmkm::stomp;
    using namespace rmkm::stompui;

    setWantsKeyboardFocus (true);
    proc.uiActive.store (true, std::memory_order_release);

    // Header toggles
    btnBypass.setFontSize (10.5f, true);
    btnBypass.onClick = [this]()
    {
        const bool cur = loadParamRaw (proc.apvts, masterIds::bypass, 0.0f) > 0.5f;
        setParamPlain (proc.apvts, masterIds::bypass, cur ? 0.0f : 1.0f, true);
    };
    addAndMakeVisible (btnBypass);

    btnUndo.onClick  = [this]() { proc.undoManager.undo(); };
    btnRedo.onClick  = [this]() { proc.undoManager.redo(); };
    btnReset.onClick = [this]() { proc.resetAllParams(); };
    addAndMakeVisible (btnUndo);
    addAndMakeVisible (btnRedo);
    addAndMakeVisible (btnReset);

    // A / B / C / D compare slots
    for (int c = 0; c < kNumCompare; ++c)
    {
        const auto lbl = juce::String::charToString (static_cast<juce::juce_wchar> ('A' + c));
        compareBtns[static_cast<size_t> (c)] = std::make_unique<FlatBtn> (lbl, kAccentDim, kAccent, kText);
        compareBtns[static_cast<size_t> (c)]->setFontSize (10.5f, true);
        compareBtns[static_cast<size_t> (c)]->onClick      = [this, c]() { proc.switchCompareSlot (c); };
        compareBtns[static_cast<size_t> (c)]->onRightClick = [this, c]() { proc.copyCurrentToCompareSlot (c); };
        addAndMakeVisible (*compareBtns[static_cast<size_t> (c)]);
    }

    // Presets
    btnPreset.onClick = [this]() { showPresetMenu(); };
    btnSave.onClick = [this]()
    {
        auto users = proc.getUserPresetNames();
        if (users.contains (proc.currentPresetName))
            proc.saveUserPreset (proc.currentPresetName);
        else
            openSaveAsBox();
    };
    btnAdd.onClick = [this]() { openSaveAsBox(); };
    addAndMakeVisible (btnPreset);
    addAndMakeVisible (btnSave);
    addAndMakeVisible (btnAdd);

    // Delta & Help
    btnDelta.setFontSize (10.5f, true);
    btnDelta.onClick = [this]()
    {
        const bool cur = loadParamRaw (proc.apvts, masterIds::delta, 0.0f) > 0.5f;
        setParamPlain (proc.apvts, masterIds::delta, cur ? 0.0f : 1.0f, true);
    };
    btnDeltaMode.setFontSize (10.0f, true);
    btnDeltaMode.onClick = [this]()
    {
        const bool cur = loadParamRaw (proc.apvts, masterIds::deltaMode, 0.0f) > 0.5f;
        setParamPlain (proc.apvts, masterIds::deltaMode, cur ? 0.0f : 1.0f, true);
    };
    btnHelp.setFontSize (10.5f, true);
    btnHelp.onClick = [this]() { toggleHelp(); };
    addAndMakeVisible (btnDelta);
    addAndMakeVisible (btnDeltaMode);
    addAndMakeVisible (btnHelp);

    // 5 Fixed Pedalboard Slots
    for (int i = 0; i < kNumSlots; ++i)
    {
        auto card = std::make_unique<SlotCard> (proc, i);
        card->onSwapRequested = [this] (int a, int b) { proc.swapSlots (a, b); };
        addAndMakeVisible (*card);
        slotCards[static_cast<size_t> (i)] = std::move (card);
    }

    // Bottom Master Mix
    masterMixSld.setAccent (kAccent);
    masterMixSld.bindParam (proc.apvts, masterIds::masterMix);
    masterMixBox.accentColour = kAccent;
    masterMixBox.setFormatter (rmkm::stomp::fmtPct);
    masterMixBox.bindParam (proc.apvts, masterIds::masterMix);
    addAndMakeVisible (masterMixSld);
    addAndMakeVisible (masterMixBox);

    // Help Overlay
    helpOverlay.onClose = [this]() { helpOverlay.setVisible (false); repaint(); };
    addChildComponent (helpOverlay);

    // Async timer start (SafePointer prevents dangling callback)
    juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<StompEditor> (this)]()
    {
        if (sp != nullptr)
        {
            sp->timerCallback();
            sp->startTimerHz (12);
        }
    });

    // Strictly at the end of constructor (spec / MB5 standard)
    setSize (kWinWidth, kWinHeight);
}

StompEditor::~StompEditor()
{
    stopTimer();
    proc.uiActive.store (false, std::memory_order_release);
}

void StompEditor::paint (juce::Graphics& g)
{
    using namespace rmkm::stomp;
    using namespace rmkm::stompui;

    g.fillAll (kBg);

    // Header bar card
    g.setColour (kCard);
    g.fillRoundedRectangle (headerRect.toFloat(), 6.0f);
    g.setColour (kBorder);
    g.drawRoundedRectangle (headerRect.toFloat().reduced (0.5f), 6.0f, 1.0f);

    // Brand title
    g.setColour (kText);
    g.setFont (uiFont (16.5f, true));
    g.drawText ("STOMP", 24, headerRect.getY() + 6, 70, 28, juce::Justification::centredLeft, false);
    g.setColour (kMuted);
    g.setFont (monoFont (9.5f));
    g.drawText ("v1.0.0", 90, headerRect.getY() + 10, 46, 22, juce::Justification::centredLeft, false);

    // Delta dB readout pill
    const bool deltaOn = loadParamRaw (proc.apvts, masterIds::delta, 0.0f) > 0.5f;
    g.setColour (kBox);
    g.fillRoundedRectangle (deltaPillRect.toFloat(), 3.0f);
    g.setColour (deltaOn ? kOutput : kBorder);
    g.drawRoundedRectangle (deltaPillRect.toFloat().reduced (0.5f), 3.0f, 1.0f);
    g.setColour (deltaOn ? kOutput : kText.withAlpha (0.85f));
    g.setFont (monoFont (10.5f, deltaOn));
    g.drawText (fmtDb (proc.getDeltaDb(), true), deltaPillRect, juce::Justification::centred, true);

    // Sample rate badge
    const double srHz = proc.getCurrentSampleRate();
    g.setColour (kBox);
    g.fillRoundedRectangle (srBadgeRect.toFloat(), 3.0f);
    g.setColour (kBorder);
    g.drawRoundedRectangle (srBadgeRect.toFloat().reduced (0.5f), 3.0f, 1.0f);
    g.setColour (kMuted);
    g.setFont (monoFont (10.0f));
    g.drawText (juce::String (srHz * 0.001, 1) + " kHz", srBadgeRect, juce::Justification::centred, false);

    // Bottom master bar card
    g.setColour (kCard);
    g.fillRoundedRectangle (bottomRect.toFloat(), 6.0f);
    g.setColour (kBorder);
    g.drawRoundedRectangle (bottomRect.toFloat().reduced (0.5f), 6.0f, 1.0f);

    // IN readout (click to reset peaks)
    const float inPk  = proc.getInPkDb();
    const float inRms = proc.getInRmsDb();
    const bool  inClip = inPk > 0.0f;
    g.setColour (kBox);
    g.fillRoundedRectangle (inReadoutRect.toFloat(), 3.0f);
    g.setColour (inClip ? kRed : kBorder);
    g.drawRoundedRectangle (inReadoutRect.toFloat().reduced (0.5f), 3.0f, inClip ? 1.3f : 1.0f);
    g.setColour (inClip ? kRed : kText);
    g.setFont (monoFont (10.0f, inClip));
    g.drawText ("IN PK " + fmtDb (inPk) + " | RMS " + fmtDb (inRms),
                inReadoutRect.reduced (6, 0), juce::Justification::centredLeft, true);

    // Mini slot routing indicator (S1 > S2 > S3 > S4 > S5)
    const int pillW = 34;
    const int arrowGap = 12;
    const int totalChainW = kNumSlots * pillW + (kNumSlots - 1) * arrowGap;
    int cx = chainRect.getX() + (chainRect.getWidth() - totalChainW) / 2;
    const int cy = chainRect.getY() + 4;
    const int ch = chainRect.getHeight() - 8;

    for (int i = 0; i < kNumSlots; ++i)
    {
        const bool filled = (slotCards[static_cast<size_t> (i)] != nullptr
                             && slotCards[static_cast<size_t> (i)]->getCurrentPedal() != PedalId::Empty);
        const bool slotOn = filled && (loadParamRaw (proc.apvts, slotParamId (i, rmkm::wah::ids::on), 1.0f) > 0.5f);
        auto pr = juce::Rectangle<float> (static_cast<float> (cx), static_cast<float> (cy), static_cast<float> (pillW), static_cast<float> (ch));

        g.setColour (slotOn ? kAccentDim : kBox);
        g.fillRoundedRectangle (pr, 3.0f);
        g.setColour (slotOn ? kAccent : (filled ? kMuted : kBorder));
        g.drawRoundedRectangle (pr.reduced (0.5f), 3.0f, 1.0f);
        g.setColour (slotOn ? kText : kMuted);
        g.setFont (monoFont (9.2f, slotOn));
        g.drawText ("S" + juce::String (i + 1), pr.toNearestInt(), juce::Justification::centred, false);

        if (i < kNumSlots - 1)
        {
            const float ax0 = pr.getRight() + 2.0f;
            const float ax1 = pr.getRight() + static_cast<float> (arrowGap - 2);
            const float ay  = pr.getCentreY();
            g.setColour (kMuted.withAlpha (0.7f));
            g.drawArrow (juce::Line<float> (ax0, ay, ax1, ay), 1.1f, 4.0f, 4.0f);
        }
        cx += pillW + arrowGap;
    }

    // Master Mix label
    g.setColour (kAccent);
    g.setFont (uiFont (9.8f, true));
    g.drawText ("MASTER MIX", 486, bottomRect.getY() + 4, 76, 28, juce::Justification::centredRight, false);

    // OUT readout (click to reset peaks)
    const float outPk  = proc.getOutPkDb();
    const float outRms = proc.getOutRmsDb();
    const float outM   = proc.getOutLufsM();
    const bool  outClip = outPk > 0.0f;
    g.setColour (kBox);
    g.fillRoundedRectangle (outReadoutRect.toFloat(), 3.0f);
    g.setColour (outClip ? kRed : kBorder);
    g.drawRoundedRectangle (outReadoutRect.toFloat().reduced (0.5f), 3.0f, outClip ? 1.3f : 1.0f);
    g.setColour (outClip ? kRed : kText);
    g.setFont (monoFont (9.8f, outClip));
    const juce::String lufsStr = (outM <= -69.5f) ? "-Inf" : juce::String (outM, 1);
    g.drawText ("OUT PK " + fmtDb (outPk) + " | RMS " + fmtDb (outRms) + " | M " + lufsStr,
                outReadoutRect.reduced (6, 0), juce::Justification::centredLeft, true);

    // Subtle author badge
    g.setColour (kMuted.withAlpha (0.55f));
    g.setFont (monoFont (9.5f, true));
    g.drawText ("RMKm", 1096, bottomRect.getY() + 4, 44, 28, juce::Justification::centred, false);
}

void StompEditor::resized()
{
    using namespace rmkm::stomp;

    headerRect = juce::Rectangle<int> (kOuterPadX, 6, kWinWidth - kOuterPadX * 2, 42);
    const int hy = headerRect.getY() + 7;
    const int bh = 28;

    btnBypass.setBounds (140, hy, 64, bh);
    btnUndo.setBounds   (214, hy, 48, bh);
    btnRedo.setBounds   (265, hy, 48, bh);
    btnReset.setBounds  (316, hy, 50, bh);

    for (int c = 0; c < kNumCompare; ++c)
        compareBtns[static_cast<size_t> (c)]->setBounds (378 + c * 29, hy, 26, bh);

    btnPreset.setBounds (503, hy, 188, bh);
    btnSave.setBounds   (694, hy, 28, bh);
    btnAdd.setBounds    (725, hy, 28, bh);
    if (saveAsEditor != nullptr)
        saveAsEditor->setBounds (btnPreset.getBounds());

    btnDelta.setBounds     (765, hy, 58, bh);
    btnDeltaMode.setBounds (826, hy, 62, bh);
    deltaPillRect = juce::Rectangle<int> (892, hy, 74, bh);
    srBadgeRect   = juce::Rectangle<int> (978, hy, 74, bh);
    btnHelp.setBounds      (1068, hy, 70, bh);

    // 5 Equal-width slots (14 + 5*220 + 4*8 + 14 = 1160)
    const int slotsY = 56;
    for (int i = 0; i < kNumSlots; ++i)
    {
        const int sx = kOuterPadX + i * (kSlotWidth + kSlotGap);
        slotCards[static_cast<size_t> (i)]->setBounds (sx, slotsY, kSlotWidth, kSlotHeight);
    }

    // Bottom master bar (56 + 572 + 8 = 636; 636 + 36 + 8 = 680)
    bottomRect     = juce::Rectangle<int> (kOuterPadX, 636, kWinWidth - kOuterPadX * 2, 36);
    inReadoutRect  = juce::Rectangle<int> (22, 640, 216, 28);
    chainRect      = juce::Rectangle<int> (246, 640, 230, 28);
    masterMixSld.setBounds (566, 644, 152, 20);
    masterMixBox.setBounds (724, 642, 82, 24);
    outReadoutRect = juce::Rectangle<int> (816, 640, 274, 28);

    helpOverlay.setBounds (getLocalBounds());
}

void StompEditor::mouseDown (const juce::MouseEvent& e)
{
    if (inReadoutRect.contains (e.getPosition()) || outReadoutRect.contains (e.getPosition()))
    {
        proc.resetGlobalPeaks();
        repaint();
    }
}

bool StompEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey && helpOverlay.isVisible())
    {
        helpOverlay.setVisible (false);
        repaint();
        return true;
    }
    return false;
}

void StompEditor::timerCallback()
{
    using namespace rmkm::stomp;

    btnBypass.setActive (loadParamRaw (proc.apvts, masterIds::bypass, 0.0f) > 0.5f);
    btnUndo.setEnabled (proc.undoManager.canUndo());
    btnRedo.setEnabled (proc.undoManager.canRedo());

    const int activeCmp = proc.getActiveCompareSlot();
    for (int c = 0; c < kNumCompare; ++c)
        compareBtns[static_cast<size_t> (c)]->setActive (c == activeCmp);

    btnPreset.setText (proc.currentPresetName + " v");

    const bool deltaOn = loadParamRaw (proc.apvts, masterIds::delta, 0.0f) > 0.5f;
    const bool deltaLufs = loadParamRaw (proc.apvts, masterIds::deltaMode, 0.0f) > 0.5f;
    btnDelta.setActive (deltaOn);
    btnDeltaMode.setText (deltaLufs ? "LUFS-M" : "RMS");
    btnDeltaMode.setActive (deltaLufs);

    const double srHz = proc.getCurrentSampleRate();
    for (int i = 0; i < kNumSlots; ++i)
        slotCards[static_cast<size_t> (i)]->updateFromState (srHz);

    masterMixSld.repaint();
    masterMixBox.repaint();
    repaint();
}

void StompEditor::toggleHelp()
{
    helpOverlay.setVisible (!helpOverlay.isVisible());
    if (helpOverlay.isVisible())
        helpOverlay.toFront (true);
    repaint();
}

void StompEditor::showPresetMenu()
{
    juce::PopupMenu menu;
    menu.addItem (1, "Default", true, proc.currentPresetName.equalsIgnoreCase ("Default"));

    auto users = proc.getUserPresetNames();
    if (users.size() > 0)
    {
        menu.addSeparator();
        for (int i = 0; i < users.size(); ++i)
            menu.addItem (100 + i, users[i], true, proc.currentPresetName == users[i]);

        juce::PopupMenu delMenu;
        for (int i = 0; i < users.size(); ++i)
            delMenu.addItem (500 + i, users[i]);
        menu.addSeparator();
        menu.addSubMenu ("Delete User Preset", delMenu);
    }

    menu.showMenuAsync (
        juce::PopupMenu::Options().withTargetComponent (&btnPreset),
        [sp = juce::Component::SafePointer<StompEditor> (this), users] (int r)
        {
            if (sp == nullptr || r == 0) return;
            if (r == 1)
                sp->proc.loadPreset ("Default");
            else if (r >= 100 && r < 500)
                sp->proc.loadPreset (users[r - 100]);
            else if (r >= 500)
                sp->proc.deleteUserPreset (users[r - 500]);
        });
}

void StompEditor::openSaveAsBox()
{
    using namespace rmkm::stompui;

    if (saveAsEditor != nullptr)
    {
        saveAsEditor->grabKeyboardFocus();
        return;
    }

    saveAsEditor = std::make_unique<juce::TextEditor>();
    saveAsEditor->setBounds (btnPreset.getBounds());
    saveAsEditor->setFont (uiFont (11.0f));
    saveAsEditor->setWantsKeyboardFocus (true);
    saveAsEditor->setSelectAllWhenFocused (true);
    saveAsEditor->setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0c0f14));
    saveAsEditor->setColour (juce::TextEditor::textColourId, kText);
    saveAsEditor->setColour (juce::TextEditor::outlineColourId, kAccent);
    saveAsEditor->setColour (juce::TextEditor::focusedOutlineColourId, kAccent);
    saveAsEditor->setText (proc.currentPresetName == "Default" ? "" : proc.currentPresetName, false);

    // Strictly Enter / Esc only (no onFocusLost - closed MB5 Cakewalk bug)
    saveAsEditor->onReturnKey = [this]()
    {
        if (saveAsEditor != nullptr)
        {
            const auto name = saveAsEditor->getText();
            saveAsEditor->onReturnKey = nullptr;
            saveAsEditor->onEscapeKey = nullptr;
            proc.saveUserPreset (name);
        }
        closeSaveAsBox();
    };
    saveAsEditor->onEscapeKey = [this]() { closeSaveAsBox(); };

    addAndMakeVisible (*saveAsEditor);
    saveAsEditor->grabKeyboardFocus();
    saveAsEditor->selectAll();
}

void StompEditor::closeSaveAsBox()
{
    if (saveAsEditor != nullptr)
    {
        saveAsEditor->onReturnKey = nullptr;
        saveAsEditor->onEscapeKey = nullptr;
    }
    juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<StompEditor> (this)]()
    {
        if (sp != nullptr)
        {
            sp->saveAsEditor.reset();
            sp->repaint();
        }
    });
}

// Author: RMK Mykolaiv | Code assistance: Gemini | Inspired by Sonitus:wahwah | License: GPL-3.0-or-later
