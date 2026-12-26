#pragma once

#include <JuceHeader.h>
#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>

namespace rmkm::stomp
{
// =========================================================================
//  Board Contract & Layout Constants
// =========================================================================
static constexpr int kNumSlots      = 5;
static constexpr int kNumCompare    = 4; // A / B / C / D
static constexpr int kStateVersion  = 1;

static constexpr int kWinWidth      = 1160;
static constexpr int kWinHeight     = 680;
static constexpr int kOuterPadX     = 14;
static constexpr int kSlotGap       = 8;
static constexpr int kSlotWidth     = 220; // 14 + 5*220 + 4*8 + 14 = 1160
static constexpr int kSlotHeight    = 572;
static constexpr int kSlotHeaderH   = 30;

enum class PedalId : int
{
    Empty = 0,
    Wah   = 1
};

inline juce::String slotPrefix (int slot)
{
    return "s" + juce::String (slot) + "_";
}

inline juce::String slotParamId (int slot, const char* baseId)
{
    return slotPrefix (slot) + baseId;
}

inline const char* pedalDisplayName (PedalId id) noexcept
{
    switch (id)
    {
        case PedalId::Wah:   return "WAH";
        case PedalId::Empty:
        default:             return "Empty";
    }
}

inline PedalId pedalIdFromInt (int v) noexcept
{
    return (v == static_cast<int> (PedalId::Wah)) ? PedalId::Wah : PedalId::Empty;
}

namespace masterIds
{
    static constexpr const char* bypass    = "bypass";
    static constexpr const char* delta     = "delta";
    static constexpr const char* deltaMode = "deltaMode"; // 0=RMS, 1=LUFS-M
    static constexpr const char* masterMix = "masterMix"; // 0..100 %
    static constexpr const char* pedalKey  = "pedalId";   // mounted as s{i}_pedalId
}

// =========================================================================
//  Math & Formatting Helpers
// =========================================================================
inline float clampf (float v, float lo, float hi) noexcept
{
    return std::max (lo, std::min (hi, v));
}

inline double clampd (double v, double lo, double hi) noexcept
{
    return std::max (lo, std::min (hi, v));
}

inline float dbToLin (float db) noexcept
{
    return db <= -96.0f ? 0.0f : std::pow (10.0f, db * 0.05f);
}

inline float linToDb (float lin) noexcept
{
    return lin <= 1.0e-5f ? -100.0f : 20.0f * std::log10 (lin);
}

inline juce::String fmtDb (float v, bool showSign = false)
{
    if (!std::isfinite (v) || v <= -95.0f) return "-Inf";
    if (std::abs (v) < 0.05f) v = 0.0f;
    return (showSign && v > 0.0f ? "+" : "") + juce::String (v, 1) + " dB";
}

inline juce::String fmtFreq (float hz)
{
    return juce::String (static_cast<int> (std::lround (hz))) + " Hz";
}

inline juce::String fmtQ (float q)
{
    return juce::String (q, 1);
}

inline juce::String fmtMs (float ms)
{
    return juce::String (static_cast<int> (std::lround (ms))) + " ms";
}

inline juce::String fmtBpm (float bpm)
{
    return juce::String (bpm, 1) + " BPM";
}

inline juce::String fmtPct (float pct)
{
    return juce::String (pct, 1) + " %";
}

inline juce::String fmtPos (float pos)
{
    return juce::String (pos, 1);
}

// Accepts comma/dot decimal separator and suffixes: dB, Hz, kHz, k, ms, BPM, %
inline bool parseNumberText (const juce::String& raw, float& outVal)
{
    auto s = raw.trim().toLowerCase().replaceCharacter (',', '.');
    if (s.isEmpty())
        return false;

    if (s == "-inf" || s == "-infinity")
    {
        outVal = -100.0f;
        return true;
    }

    float mult = 1.0f;
    if (s.endsWith ("khz"))
    {
        mult = 1000.0f;
        s = s.dropLastCharacters (3).trim();
    }
    else if (s.endsWith ("hz"))
    {
        s = s.dropLastCharacters (2).trim();
    }
    else if (s.endsWith ("db"))
    {
        s = s.dropLastCharacters (2).trim();
    }
    else if (s.endsWith ("ms"))
    {
        s = s.dropLastCharacters (2).trim();
    }
    else if (s.endsWith ("bpm"))
    {
        s = s.dropLastCharacters (3).trim();
    }
    else if (s.endsWithChar ('%'))
    {
        s = s.dropLastCharacters (1).trim();
    }

    if (s.endsWithChar ('k'))
    {
        mult = 1000.0f;
        s = s.dropLastCharacters (1).trim();
    }

    if (s.isEmpty())
        return false;

    bool hasDigit = false;
    int dotCount = 0;
    for (int i = 0; i < s.length(); ++i)
    {
        const juce::juce_wchar c = s[i];
        if (c >= '0' && c <= '9')
            hasDigit = true;
        else if (c == '.' && ++dotCount == 1)
            continue;
        else if ((c == '+' || c == '-') && i == 0)
            continue;
        else
            return false;
    }

    if (!hasDigit)
        return false;

    const double v = s.getDoubleValue() * static_cast<double> (mult);
    if (!std::isfinite (v))
        return false;

    outVal = static_cast<float> (v);
    return true;
}

inline void setParamPlain (juce::AudioProcessorValueTreeState& apvts,
                           const juce::String& id,
                           float plainValue,
                           bool wrapGesture = true)
{
    if (auto* p = apvts.getParameter (id))
    {
        const float norm = clampf (p->convertTo0to1 (plainValue), 0.0f, 1.0f);
        if (wrapGesture) p->beginChangeGesture();
        p->setValueNotifyingHost (norm);
        if (wrapGesture) p->endChangeGesture();
    }
}

inline float loadParamRaw (juce::AudioProcessorValueTreeState& apvts,
                           const juce::String& id,
                           float defVal) noexcept
{
    if (auto* ptr = apvts.getRawParameterValue (id))
        return ptr->load (std::memory_order_relaxed);
    return defVal;
}

} // namespace rmkm::stomp

// =========================================================================
//  Shared UI Palette, Fonts & Widgets (RMK Mykolaiv standard)
// =========================================================================
namespace rmkm::stompui
{
static const juce::Colour kBg         (0xff181a1e);
static const juce::Colour kCard       (0xff21242a);
static const juce::Colour kBox        (0xff13161b);
static const juce::Colour kBorder     (0xff323740);
static const juce::Colour kAccent     (0xff2ed8c6);
static const juce::Colour kAccentDim  (0xff163f3d);
static const juce::Colour kOutput     (0xfff08c32);
static const juce::Colour kOutputDim  (0xff472d15);
static const juce::Colour kText       (0xffe6eaf0);
static const juce::Colour kMuted      (0xff8993a1);
static const juce::Colour kRed        (0xffd94436);
static const juce::Colour kRedDim     (0xff4f211e);

inline const juce::String& resolvedUiFontName()
{
    static const juce::String name = []() -> juce::String
    {
        auto names = juce::Font::findAllTypefaceNames();
        if (names.contains ("Inter", true))
            return "Inter";
        return juce::Font::getDefaultSansSerifFontName();
    }();
    return name;
}

inline const juce::String& resolvedMonoFontName()
{
    static const juce::String name = []() -> juce::String
    {
        auto names = juce::Font::findAllTypefaceNames();
        if (names.contains ("JetBrains Mono", true))
            return "JetBrains Mono";
        return juce::Font::getDefaultMonospacedFontName();
    }();
    return name;
}

inline juce::Font uiFont (float sz, bool bold = false)
{
    return juce::Font (resolvedUiFontName(), sz, bold ? juce::Font::bold : juce::Font::plain);
}

inline juce::Font monoFont (float sz, bool bold = false)
{
    return juce::Font (resolvedMonoFontName(), sz, bold ? juce::Font::bold : juce::Font::plain);
}

// ---------- Flat toggle / action button ----------
class FlatBtn : public juce::Component
{
public:
    FlatBtn (const juce::String& label,
             juce::Colour onBg   = kAccentDim,
             juce::Colour onEdge = kAccent,
             juce::Colour onTxt  = kText)
        : text (label), activeBg (onBg), activeEdge (onEdge), activeTxt (onTxt)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void setText (const juce::String& t) { if (text != t) { text = t; repaint(); } }
    void setActive (bool a)              { if (active != a) { active = a; repaint(); } }
    bool isActive() const noexcept       { return active; }
    void setFontSize (float sz, bool bold = false) { fontSize = sz; isBold = bold; repaint(); }
    void setActiveColours (juce::Colour onBg, juce::Colour onEdge, juce::Colour onTxt)
    {
        activeBg = onBg;
        activeEdge = onEdge;
        activeTxt = onTxt;
        repaint();
    }

    std::function<void()> onClick;
    std::function<void()> onRightClick;

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        const bool enabled = isEnabled();
        auto bg = active ? activeBg : (hovered && enabled ? juce::Colour (0xff2b3038) : kBox);
        auto bd = active ? activeEdge : (hovered && enabled ? juce::Colour (0xff4e5664) : kBorder);
        auto tx = active ? activeTxt : kText.withAlpha (enabled ? 0.86f : 0.35f);

        g.setColour (bg.withAlpha (enabled ? 1.0f : 0.5f));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (bd.withAlpha (enabled ? 1.0f : 0.45f));
        g.drawRoundedRectangle (r, 3.0f, active ? 1.2f : 1.0f);
        g.setColour (tx);
        g.setFont (uiFont (fontSize, isBold || active));
        g.drawText (text, getLocalBounds(), juce::Justification::centred, true);
    }

    void mouseEnter (const juce::MouseEvent&) override { hovered = true; repaint(); }
    void mouseExit  (const juce::MouseEvent&) override { hovered = false; repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (!isEnabled()) return;
        if (e.mods.isPopupMenu())
        {
            if (onRightClick) onRightClick();
        }
        else if (onClick)
        {
            onClick();
        }
    }

private:
    juce::String text;
    juce::Colour activeBg, activeEdge, activeTxt;
    float fontSize = 10.5f;
    bool isBold = false;
    bool active = false;
    bool hovered = false;
};

// ---------- Flat horizontal slider ----------
class FlatSlider : public juce::Component
{
public:
    explicit FlatSlider (juce::Colour accentCol = kAccent) : accent (accentCol)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    std::function<float()>      getNorm;
    std::function<void (float)> setNorm;
    std::function<float()>      getDefaultNorm;
    std::function<void()>       beginGesture;
    std::function<void()>       endGesture;

    void setAccent (juce::Colour c) { accent = c; repaint(); }

    void bindParam (juce::AudioProcessorValueTreeState& apvts, const juce::String& id)
    {
        auto* p = apvts.getParameter (id);
        if (p == nullptr)
        {
            clearBinding();
            return;
        }
        getNorm        = [p]() { return p->getValue(); };
        setNorm        = [p] (float n) { p->setValueNotifyingHost (stomp::clampf (n, 0.0f, 1.0f)); };
        getDefaultNorm = [p]() { return p->getDefaultValue(); };
        beginGesture   = [p]() { p->beginChangeGesture(); };
        endGesture     = [p]() { p->endChangeGesture(); };
        repaint();
    }

    void clearBinding()
    {
        getNorm = nullptr;
        setNorm = nullptr;
        getDefaultNorm = nullptr;
        beginGesture = nullptr;
        endGesture = nullptr;
    }

    void paint (juce::Graphics& g) override
    {
        const float n  = stomp::clampf (getNorm ? getNorm() : 0.0f, 0.0f, 1.0f);
        const float cy = getHeight() * 0.5f;
        const float x0 = 6.0f;
        const float x1 = static_cast<float> (getWidth()) - 6.0f;
        const float w  = std::max (1.0f, x1 - x0);
        const float tx = x0 + n * w;
        const bool enabled = isEnabled();

        g.setColour (kBox);
        g.fillRoundedRectangle (x0, cy - 2.0f, w, 4.0f, 2.0f);
        g.setColour (kBorder.withAlpha (enabled ? 0.7f : 0.35f));
        g.drawRoundedRectangle (x0, cy - 2.0f, w, 4.0f, 2.0f, 0.8f);

        g.setColour (accent.withAlpha (enabled ? 0.90f : 0.35f));
        g.fillRoundedRectangle (x0, cy - 2.0f, std::max (0.0f, tx - x0), 4.0f, 2.0f);

        const float r = hovered && enabled ? 5.8f : 5.0f;
        g.setColour (enabled ? accent : kMuted);
        g.fillEllipse (tx - r, cy - r, r * 2.0f, r * 2.0f);
        g.setColour (kBg);
        g.drawEllipse (tx - r, cy - r, r * 2.0f, r * 2.0f, 1.1f);
    }

    void mouseEnter (const juce::MouseEvent&) override { hovered = true; repaint(); }
    void mouseExit  (const juce::MouseEvent&) override { hovered = false; repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (!isEnabled() || !setNorm) return;
        dragStartNorm = getNorm ? getNorm() : 0.0f;
        dragStartX    = e.x;
        gestureOpen   = true;
        if (beginGesture) beginGesture();
        if (!e.mods.isShiftDown())
            updateAbsolute (e.x);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (!isEnabled() || !setNorm) return;
        if (e.mods.isShiftDown())
        {
            const float span = std::max (40.0f, static_cast<float> (getWidth()) - 12.0f) * 6.0f;
            const float delta = static_cast<float> (e.x - dragStartX) / span;
            setNorm (stomp::clampf (dragStartNorm + delta, 0.0f, 1.0f));
            repaint();
        }
        else
        {
            updateAbsolute (e.x);
        }
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (gestureOpen)
        {
            gestureOpen = false;
            if (endGesture) endGesture();
        }
    }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (!isEnabled() || !setNorm || !getDefaultNorm) return;
        if (beginGesture) beginGesture();
        setNorm (stomp::clampf (getDefaultNorm(), 0.0f, 1.0f));
        if (endGesture) endGesture();
        repaint();
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (!isEnabled() || !getNorm || !setNorm) return;
        const float step = e.mods.isShiftDown() ? 0.002f : 0.01f;
        const float dir  = wheel.deltaY > 0.0f ? 1.0f : (wheel.deltaY < 0.0f ? -1.0f : 0.0f);
        if (dir == 0.0f) return;
        if (beginGesture) beginGesture();
        setNorm (stomp::clampf (getNorm() + dir * step, 0.0f, 1.0f));
        if (endGesture) endGesture();
        repaint();
    }

private:
    void updateAbsolute (int x)
    {
        const float x0 = 6.0f;
        const float x1 = static_cast<float> (getWidth()) - 6.0f;
        setNorm (stomp::clampf ((static_cast<float> (x) - x0) / std::max (1.0f, x1 - x0), 0.0f, 1.0f));
        repaint();
    }

    juce::Colour accent;
    float dragStartNorm = 0.0f;
    int   dragStartX    = 0;
    bool  hovered       = false;
    bool  gestureOpen   = false;
};

// ---------- Numeric box: LMB drag, Shift fine, DblClick default, RMB inline edit (Enter/Esc ONLY) ----------
class NumBox : public juce::Component
{
public:
    NumBox (float minVal = 0.0f,
            float maxVal = 1.0f,
            float defVal = 0.0f,
            std::function<juce::String (float)> fmtFn = nullptr)
        : minV (minVal), maxV (maxVal), defV (defVal), formatter (std::move (fmtFn))
    {
        setWantsKeyboardFocus (true);
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    }

    juce::Colour accentColour = kAccent;
    std::function<float()>      getValue;
    std::function<void (float)> setValue;
    std::function<float()>      getNorm;
    std::function<void (float)> setNorm;
    std::function<void()>       beginGesture;
    std::function<void()>       endGesture;

    void setFormatter (std::function<juce::String (float)> fmtFn) { formatter = std::move (fmtFn); repaint(); }

    void bindParam (juce::AudioProcessorValueTreeState& apvts, const juce::String& id)
    {
        auto* p = apvts.getParameter (id);
        if (p == nullptr)
        {
            clearBinding();
            return;
        }
        const auto range = p->getNormalisableRange();
        minV = range.start;
        maxV = range.end;
        defV = p->convertFrom0to1 (p->getDefaultValue());

        getNorm      = [p]() { return p->getValue(); };
        setNorm      = [p] (float n) { p->setValueNotifyingHost (stomp::clampf (n, 0.0f, 1.0f)); };
        getValue     = [p]() { return p->convertFrom0to1 (p->getValue()); };
        setValue     = [p] (float v) { p->setValueNotifyingHost (stomp::clampf (p->convertTo0to1 (v), 0.0f, 1.0f)); };
        beginGesture = [p]() { p->beginChangeGesture(); };
        endGesture   = [p]() { p->endChangeGesture(); };
        repaint();
    }

    void clearBinding()
    {
        getValue = nullptr;
        setValue = nullptr;
        getNorm = nullptr;
        setNorm = nullptr;
        beginGesture = nullptr;
        endGesture = nullptr;
    }

    void paint (juce::Graphics& g) override
    {
        if (editor != nullptr)
            return;

        auto r = getLocalBounds().toFloat().reduced (0.5f);
        const bool enabled = isEnabled();
        g.setColour (kBox);
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour ((dragging || hovered) && enabled ? accentColour : kBorder);
        g.drawRoundedRectangle (r, 3.0f, dragging ? 1.3f : 1.0f);

        const float val = getValue ? getValue() : defV;
        const juce::String txt = formatter ? formatter (val) : juce::String (val, 1);

        g.setColour (enabled ? kText : kMuted.withAlpha (0.45f));
        g.setFont (monoFont (11.0f, false));
        g.drawText (txt, getLocalBounds().reduced (5, 0), juce::Justification::centred, true);
    }

    void resized() override
    {
        if (editor != nullptr)
            editor->setBounds (getLocalBounds());
    }

    void mouseEnter (const juce::MouseEvent&) override { hovered = true; repaint(); }
    void mouseExit  (const juce::MouseEvent&) override { hovered = false; repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (!isEnabled()) return;
        if (e.mods.isPopupMenu())
        {
            openEditor();
            return;
        }
        dragStartY    = e.y;
        dragStartNorm = currentNorm();
        dragging      = false;
        gestureOpen   = false;
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (!isEnabled() || (!setNorm && !setValue)) return;
        if (editor != nullptr) return;

        const int dy = dragStartY - e.y;
        if (!dragging && std::abs (dy) >= 2)
        {
            dragging = true;
            if (!gestureOpen)
            {
                gestureOpen = true;
                if (beginGesture) beginGesture();
            }
        }
        if (!dragging) return;

        const float scale = e.mods.isShiftDown() ? 900.0f : 140.0f;
        const float nextNorm = stomp::clampf (dragStartNorm + static_cast<float> (dy) / scale, 0.0f, 1.0f);
        applyNorm (nextNorm);
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (gestureOpen)
        {
            gestureOpen = false;
            if (endGesture) endGesture();
        }
        if (dragging)
        {
            dragging = false;
            repaint();
        }
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (!isEnabled() || e.mods.isPopupMenu()) return;
        if (!setValue && !setNorm) return;
        if (beginGesture) beginGesture();
        if (setValue)
            setValue (stomp::clampf (defV, minV, maxV));
        else if (setNorm)
            setNorm (stomp::clampf ((defV - minV) / std::max (1.0e-6f, maxV - minV), 0.0f, 1.0f));
        if (endGesture) endGesture();
        repaint();
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (!isEnabled() || (!setNorm && !setValue) || editor != nullptr) return;
        const float dir = wheel.deltaY > 0.0f ? 1.0f : (wheel.deltaY < 0.0f ? -1.0f : 0.0f);
        if (dir == 0.0f) return;
        const float step = e.mods.isShiftDown() ? 0.002f : 0.01f;
        if (beginGesture) beginGesture();
        applyNorm (stomp::clampf (currentNorm() + dir * step, 0.0f, 1.0f));
        if (endGesture) endGesture();
        repaint();
    }

private:
    float currentNorm() const
    {
        if (getNorm)
            return stomp::clampf (getNorm(), 0.0f, 1.0f);
        const float v = getValue ? getValue() : defV;
        return stomp::clampf ((v - minV) / std::max (1.0e-6f, maxV - minV), 0.0f, 1.0f);
    }

    void applyNorm (float n)
    {
        if (setNorm)
            setNorm (n);
        else if (setValue)
            setValue (minV + n * (maxV - minV));
    }

    void openEditor()
    {
        if (editor != nullptr)
        {
            editor->grabKeyboardFocus();
            return;
        }

        editor = std::make_unique<juce::TextEditor>();
        editor->setBounds (getLocalBounds());
        editor->setFont (monoFont (11.0f));
        editor->setJustification (juce::Justification::centred);
        editor->setWantsKeyboardFocus (true);
        editor->setSelectAllWhenFocused (true);
        editor->setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0c0f14));
        editor->setColour (juce::TextEditor::textColourId, kText);
        editor->setColour (juce::TextEditor::outlineColourId, accentColour);
        editor->setColour (juce::TextEditor::focusedOutlineColourId, accentColour);
        editor->setColour (juce::TextEditor::highlightColourId, accentColour.withAlpha (0.35f));

        const float cur = getValue ? getValue() : defV;
        editor->setText (juce::String (cur, (maxV - minV) > 100.0f ? 0 : 1), false);

        // Strictly Enter / Esc only (no onFocusLost - closed MB5 Cakewalk bug)
        editor->onReturnKey = [this]() { commitEditor(); };
        editor->onEscapeKey = [this]() { closeEditor(); };

        addAndMakeVisible (*editor);
        editor->grabKeyboardFocus();
        editor->selectAll();
        repaint();
    }

    void commitEditor()
    {
        if (editor == nullptr) return;
        const juce::String text = editor->getText();
        editor->onReturnKey = nullptr;
        editor->onEscapeKey = nullptr;

        float parsed = 0.0f;
        if (stomp::parseNumberText (text, parsed) && setValue)
        {
            if (beginGesture) beginGesture();
            setValue (stomp::clampf (parsed, minV, maxV));
            if (endGesture) endGesture();
        }
        closeEditor();
    }

    void closeEditor()
    {
        if (editor != nullptr)
        {
            editor->onReturnKey = nullptr;
            editor->onEscapeKey = nullptr;
        }
        juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<NumBox> (this)]()
        {
            if (sp != nullptr)
            {
                sp->editor.reset();
                sp->repaint();
            }
        });
    }

    float minV = 0.0f;
    float maxV = 1.0f;
    float defV = 0.0f;
    float dragStartNorm = 0.0f;
    int   dragStartY    = 0;
    bool  hovered       = false;
    bool  dragging      = false;
    bool  gestureOpen   = false;
    std::function<juce::String (float)> formatter;
    std::unique_ptr<juce::TextEditor> editor;
};

} // namespace rmkm::stompui

// Author: RMK Mykolaiv | Code assistance: Gemini | License: GPL-3.0-or-later