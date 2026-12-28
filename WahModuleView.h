#pragma once

#include "StompCommon.h"
#include "WahDsp.h"

namespace rmkm::stompui
{
class WahModuleView : public juce::Component
{
public:
    WahModuleView (juce::AudioProcessorValueTreeState& state, int slotIdx)
        : apvts (state), slotIndex (slotIdx)
    {
        auto id = [slotIdx] (const char* base) { return stomp::slotParamId (slotIdx, base); };

        // ON / OFF
        btnOn.setFontSize (10.0f, true);
        btnOn.onClick = [this, id]()
        {
            if (auto* p = apvts.getParameter (id (wah::ids::on)))
            {
                const bool cur = p->getValue() > 0.5f;
                p->beginChangeGesture();
                p->setValueNotifyingHost (cur ? 0.0f : 1.0f);
                p->endChangeGesture();
            }
        };
        addAndMakeVisible (btnOn);

        // Mode segment: MAN | AUTO | TRIG
        const char* modeNames[3] = { "MAN", "AUTO", "TRIG" };
        for (int m = 0; m < 3; ++m)
        {
            btnMode[m] = std::make_unique<FlatBtn> (modeNames[m], kAccentDim, kAccent, kText);
            btnMode[m]->setFontSize (10.0f, true);
            btnMode[m]->onClick = [this, id, m]()
            {
                stomp::setParamPlain (apvts, id (wah::ids::mode), static_cast<float> (m), true);
            };
            addAndMakeVisible (*btnMode[m]);
        }

        // WAH position
        posBox.setFormatter (stomp::fmtPos);
        posBox.bindParam (apvts, id (wah::ids::pos));
        posSld.bindParam (apvts, id (wah::ids::pos));
        addAndMakeVisible (posBox);
        addAndMakeVisible (posSld);

        // AUTO context
        tempoBox.setFormatter (stomp::fmtBpm);
        tempoBox.bindParam (apvts, id (wah::ids::tempo));
        tempoSld.bindParam (apvts, id (wah::ids::tempo));
        addChildComponent (tempoBox);
        addChildComponent (tempoSld);
btnSync.setFontSize (9.5f, true);
        btnSync.onClick = [this, id]()
        {
            if (auto* p = apvts.getParameter (id (wah::ids::sync)))
            {
                const bool cur = p->getValue() > 0.5f;
                p->beginChangeGesture();
                p->setValueNotifyingHost (cur ? 0.0f : 1.0f);
                p->endChangeGesture();
            }
        };
        addChildComponent (btnSync);

        btnDiv.setFontSize (9.5f, true);
        btnDiv.onClick = [self = juce::Component::SafePointer<WahModuleView> (this), id]()
        {
           if (self == nullptr) return;
            const int curDiv = juce::jlimit (0, 10, static_cast<int> (std::lround (self->rawVal (wah::ids::div, static_cast<float> (wah::kDefSyncDiv)))));
            juce::PopupMenu menu;
            const char* divs[11] = { "1/1", "1/2", "1/2.", "1/2T", "1/4", "1/4.", "1/4T", "1/8", "1/8.", "1/8T", "1/16" };
            for (int d = 0; d < 11; ++d)
                menu.addItem (d + 1, divs[d], true, d == curDiv);
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&self->btnDiv),
                                [sp = juce::Component::SafePointer<WahModuleView> (self), id] (int res)
            {
                if (sp != nullptr && res >= 1 && res <= 11)
                    stomp::setParamPlain (sp->apvts, id (wah::ids::div), static_cast<float> (res - 1), true);
            });
        };
        addChildComponent (btnDiv);
        // TRIG context
        thrBox.setFormatter ([] (float v) { return stomp::fmtDb (v, false); });
        atkBox.setFormatter (stomp::fmtMs);
        relBox.setFormatter (stomp::fmtMs);
        thrBox.bindParam (apvts, id (wah::ids::thr));
        atkBox.bindParam (apvts, id (wah::ids::atk));
        relBox.bindParam (apvts, id (wah::ids::rel));
        addChildComponent (thrBox);
        thrSld.bindParam (apvts, id (wah::ids::thr));
        addChildComponent (thrSld);
        addChildComponent (atkBox);
        addChildComponent (relBox);

        // LOW / HIGH columns
        lowFreqBox.setFormatter  (stomp::fmtFreq);
        lowQBox.setFormatter     (stomp::fmtQ);
        lowGainBox.setFormatter  ([] (float v) { return stomp::fmtDb (v, true); });
        highFreqBox.setFormatter (stomp::fmtFreq);
        highQBox.setFormatter    (stomp::fmtQ);
        highGainBox.setFormatter ([] (float v) { return stomp::fmtDb (v, true); });

        lowFreqBox.bindParam  (apvts, id (wah::ids::lowFreq));
        lowQBox.bindParam     (apvts, id (wah::ids::lowQ));
        lowGainBox.bindParam  (apvts, id (wah::ids::lowGain));
        highFreqBox.bindParam (apvts, id (wah::ids::highFreq));
        highQBox.bindParam    (apvts, id (wah::ids::highQ));
        highGainBox.bindParam (apvts, id (wah::ids::highGain));

        addAndMakeVisible (lowFreqBox);
        addAndMakeVisible (lowQBox);
        addAndMakeVisible (lowGainBox);
        addAndMakeVisible (highFreqBox);
        addAndMakeVisible (highQBox);
        addAndMakeVisible (highGainBox);

        // OUTPUT (#F08C32) & DRY / WET (#2ED8C6)
        outBox.accentColour = kOutput;
        outSld.setAccent (kOutput);
        outBox.setFormatter ([] (float v) { return stomp::fmtDb (v, v > 0.05f); });
        outBox.bindParam (apvts, id (wah::ids::out));
        outSld.bindParam (apvts, id (wah::ids::out));

        mixBox.accentColour = kAccent;
        mixSld.setAccent (kAccent);
        mixBox.setFormatter (stomp::fmtPct);
        mixBox.bindParam (apvts, id (wah::ids::mix));
        mixSld.bindParam (apvts, id (wah::ids::mix));

        addAndMakeVisible (outBox);
        addAndMakeVisible (outSld);
        addAndMakeVisible (mixBox);
        addAndMakeVisible (mixSld);
    }

    std::function<void()> onResetInPk;

    void updateTelemetry (float newEnvPos, float newInPkDb, double sampleRate)
    {
        envPos = stomp::clampf (newEnvPos, 0.0f, 1.0f);
        inPkDb = newInPkDb;
        sr     = std::max (8000.0, sampleRate);

        const bool isOn = rawVal (wah::ids::on, 1.0f) > 0.5f;
        btnOn.setActive (isOn);
        btnOn.setText (isOn ? "ON" : "OFF");

        const int nextMode = juce::jlimit (0, 2, static_cast<int> (std::lround (rawVal (wah::ids::mode, 0.0f))));
        if (nextMode != activeMode)
        {
            activeMode = nextMode;
            syncModeVisibility();
            resized();
        }
        for (int m = 0; m < 3; ++m)
            btnMode[m]->setActive (m == activeMode);

        posBox.repaint();
        posSld.repaint();
        if (activeMode == 1)
        {
            const bool isSync = rawVal (wah::ids::sync, 0.0f) > 0.5f;
            const int curDiv  = juce::jlimit (0, 10, static_cast<int> (std::lround (rawVal (wah::ids::div, static_cast<float> (wah::kDefSyncDiv)))));
            static constexpr const char* kDivLabels[11] = { "1/1", "1/2", "1/2.", "1/2T", "1/4", "1/4.", "1/4T", "1/8", "1/8.", "1/8T", "1/16" };
            btnSync.setActive (isSync);
            btnDiv.setText (juce::String (kDivLabels[curDiv]) + " v");
            btnDiv.setActive (isSync);
            tempoBox.repaint();
            tempoSld.repaint();
        }
        else if (activeMode == 2)
        {
            thrBox.repaint();
            thrSld.repaint();
            atkBox.repaint();
            relBox.repaint();
        }

        lowFreqBox.repaint();
        lowQBox.repaint();
        lowGainBox.repaint();
        highFreqBox.repaint();
        highQBox.repaint();
        highGainBox.repaint();
        outBox.repaint();
        outSld.repaint();
        mixBox.repaint();
        mixSld.repaint();

        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const bool isOn = rawVal (wah::ids::on, 1.0f) > 0.5f;

        // 1. Header title
        g.setColour (isOn ? kText : kMuted);
        g.setFont (uiFont (14.0f, true));
        g.drawText ("WAH", 10, 4, 90, 24, juce::Justification::centredLeft, false);

        // 3. Mini frequency response graph
        paintFreqGraph (g, graphRect, isOn);

        // 4. WAH label + LOW .. HIGH indicator track
        if (activeMode != 1)
        {
            g.setColour (kMuted);
            g.setFont (uiFont (10.0f, true));
            g.drawText ("WAH", 10, posLabelY, 60, 20, juce::Justification::centredLeft, false);
        }
        if (activeMode != 0)
            paintEnvTrack (g, envTrackRect, isOn);

        // 5. Contextual mode panel (hidden in MAN)
        if (activeMode == 1)
        {
            g.setColour (kBox.withAlpha (0.55f));
            g.fillRoundedRectangle (ctxRect.toFloat(), 4.0f);
            g.setColour (kBorder);
            g.drawRoundedRectangle (ctxRect.toFloat().reduced (0.5f), 4.0f, 1.0f);

            g.setColour (kMuted);
            g.setFont (uiFont (10.0f, true));
            g.drawText ("TEMPO", ctxRect.getX() + 8, ctxRect.getY() + 8, 60, 22, juce::Justification::centredLeft, false);
        }
        else if (activeMode == 2)
        {
            g.setColour (kBox.withAlpha (0.55f));
            g.fillRoundedRectangle (ctxRect.toFloat(), 4.0f);
            g.setColour (kBorder);
            g.drawRoundedRectangle (ctxRect.toFloat().reduced (0.5f), 4.0f, 1.0f);

            // Digital IN peak readout (no LED bars; click to reset; red > 0.0 dBFS)
            const bool clipped = inPkDb > 0.0f;
            g.setColour (kBox);
            g.fillRoundedRectangle (inReadoutRect.toFloat(), 3.0f);
            g.setColour (clipped ? kRed : kBorder);
            g.drawRoundedRectangle (inReadoutRect.toFloat().reduced (0.5f), 3.0f, clipped ? 1.3f : 1.0f);

            g.setColour (clipped ? kRed : kMuted);
            g.setFont (uiFont (8.5f, true));
            g.drawText ("IN PK (CLR)", inReadoutRect.getX() + 4, inReadoutRect.getY() + 2,
                        inReadoutRect.getWidth() - 8, 12, juce::Justification::centred, false);

            g.setColour (clipped ? kRed : kText);
            g.setFont (monoFont (11.5f, clipped));
            g.drawText (stomp::fmtDb (inPkDb, false), inReadoutRect.getX() + 2, inReadoutRect.getY() + 14,
                        inReadoutRect.getWidth() - 4, 18, juce::Justification::centred, true);

            g.setColour (kMuted);
            g.setFont (uiFont (9.0f, true));
            g.drawText ("THR",  thrBox.getX(), thrBox.getY() - 12, thrBox.getWidth(), 12, juce::Justification::centredLeft, false);
            g.drawText ("ATK",  atkBox.getX(), atkBox.getY() - 12, atkBox.getWidth(), 12, juce::Justification::centredLeft, false);
            g.drawText ("REL",  relBox.getX(), relBox.getY() - 12, relBox.getWidth(), 12, juce::Justification::centredLeft, false);
        }

        // 6. LOW / HIGH headers & micro labels
        g.setColour (kBorder);
        g.drawHorizontalLine (lowHighTopY - 4, 8.0f, static_cast<float> (getWidth() - 8));

        g.setColour (kText.withAlpha (0.85f));
        g.setFont (uiFont (10.0f, true));
        g.drawText ("LOW",  lowFreqBox.getX(),  lowHighTopY, lowFreqBox.getWidth(),  15, juce::Justification::centred, false);
        g.drawText ("HIGH", highFreqBox.getX(), lowHighTopY, highFreqBox.getWidth(), 15, juce::Justification::centred, false);

        g.setColour (kBorder.withAlpha (0.7f));
        g.drawVerticalLine (getWidth() / 2, static_cast<float> (lowHighTopY + 2), static_cast<float> (lowGainBox.getBottom()));

        g.setColour (kMuted);
        g.setFont (uiFont (8.8f, true));
        auto drawColLbl = [&] (const char* txt, const NumBox& nb)
        {
            g.drawText (txt, nb.getX(), nb.getY() - 12, nb.getWidth(), 12, juce::Justification::centredLeft, false);
        };
        drawColLbl ("FREQ", lowFreqBox);
        drawColLbl ("Q",    lowQBox);
        drawColLbl ("GAIN", lowGainBox);
        drawColLbl ("FREQ", highFreqBox);
        drawColLbl ("Q",    highQBox);
        drawColLbl ("GAIN", highGainBox);

        // 7. OUTPUT + DRY / WET
        g.setColour (kBorder);
        g.drawHorizontalLine (outTopY - 5, 8.0f, static_cast<float> (getWidth() - 8));

        g.setColour (kOutput);
        g.setFont (uiFont (10.0f, true));
        g.drawText ("OUTPUT", 10, outTopY, 90, 20, juce::Justification::centredLeft, false);

        g.setColour (kAccent);
        g.drawText ("DRY / WET", 10, mixTopY, 90, 20, juce::Justification::centredLeft, false);
    }

    void resized() override
    {
        const int padX   = 8;
        const int innerW = getWidth() - padX * 2; // 204 px at 220 px slot width

        // 1. Header: WAH | ON
        btnOn.setBounds (getWidth() - padX - 48, 4, 48, 22);

        // 2. Segment: MAN | AUTO | TRIG
        const int segGap = 3;
        const int segW   = (innerW - segGap * 2) / 3;
        for (int m = 0; m < 3; ++m)
            btnMode[m]->setBounds (padX + m * (segW + segGap), 32, segW, 22);

        // 3. Mini frequency response graph
        graphRect = juce::Rectangle<int> (padX, 60, innerW, 90);

        // 4. WAH block: label + NumBox (>=76), slider, LOW..HIGH track
        posLabelY = 156;
        posBox.setBounds (getWidth() - padX - 84, posLabelY, 84, 20);
        posSld.setBounds (padX, posLabelY + 22, innerW, 18);
        envTrackRect = juce::Rectangle<int> (padX, activeMode == 1 ? 158 : (posLabelY + 42), innerW, 14);

        // 5. Context panel (collapses in MAN, moves up in AUTO)
        ctxRect = juce::Rectangle<int> (padX, activeMode == 1 ? 180 : 218, innerW, 88);
        tempoBox.setBounds (ctxRect.getRight() - 8 - 88, ctxRect.getY() + 8, 88, 22);
        tempoSld.setBounds (ctxRect.getX() + 8, ctxRect.getY() + 34, ctxRect.getWidth() - 16, 18);
        btnSync.setBounds  (ctxRect.getX() + 8, ctxRect.getY() + 58, 88, 22);
        btnDiv.setBounds   (ctxRect.getRight() - 8 - 88, ctxRect.getY() + 58, 88, 22);

        const int cPad = 6;
        const int cGap = 6;
        const int cw   = (ctxRect.getWidth() - cPad * 2 - cGap) / 2; // 93 px (>= 76)
        inReadoutRect = juce::Rectangle<int> (ctxRect.getX() + cPad, ctxRect.getY() + 4, cw, 32);
        thrBox.setBounds (ctxRect.getX() + cPad + cw + cGap, ctxRect.getY() + 14, cw, 20);
        thrSld.setBounds (ctxRect.getX() + cPad, ctxRect.getY() + 38, ctxRect.getWidth() - cPad * 2, 14);
        atkBox.setBounds (ctxRect.getX() + cPad,             ctxRect.getY() + 64, cw, 20);
        relBox.setBounds (ctxRect.getX() + cPad + cw + cGap, ctxRect.getY() + 64, cw, 20);

        // 6. LOW / HIGH two-column block
        lowHighTopY = (activeMode == 0) ? 210 : (ctxRect.getBottom() + 8);
        const int colGap = 8;
        const int colW   = (innerW - colGap) / 2; // 98 px (>= 76)
        const int lx     = padX;
        const int rx     = padX + colW + colGap;
        const int yF     = lowHighTopY + 29;
        const int yQ     = yF + 38;
        const int yG     = yQ + 38;

        lowFreqBox.setBounds  (lx, yF, colW, 22);
        lowQBox.setBounds     (lx, yQ, colW, 22);
        lowGainBox.setBounds  (lx, yG, colW, 22);
        highFreqBox.setBounds (rx, yF, colW, 22);
        highQBox.setBounds    (rx, yQ, colW, 22);
        highGainBox.setBounds (rx, yG, colW, 22);

        // 7. Bottom OUTPUT + DRY / WET
        outTopY = 454;
        outBox.setBounds (getWidth() - padX - 86, outTopY, 86, 20);
        outSld.setBounds (padX, outTopY + 21, innerW, 16);

        mixTopY = 496;
        mixBox.setBounds (getWidth() - padX - 86, mixTopY, 86, 20);
        mixSld.setBounds (padX, mixTopY + 21, innerW, 16);

        syncModeVisibility();
        
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (activeMode == 2 && inReadoutRect.contains (e.getPosition()))
        {
            if (onResetInPk) onResetInPk();
        }
    }

private:
    float rawVal (const char* baseId, float defVal) const noexcept
    {
        return stomp::loadParamRaw (apvts, stomp::slotParamId (slotIndex, baseId), defVal);
    }

    void syncModeVisibility()
    {
        const bool isAuto = (activeMode == 1);
        const bool isTrig = (activeMode == 2);
        tempoBox.setVisible (isAuto);
        btnSync.setVisible (isAuto);
        btnDiv.setVisible (isAuto);
        tempoSld.setVisible (isAuto);
        posBox.setVisible   (!isAuto);
        posSld.setVisible   (!isAuto);
        thrBox.setVisible   (isTrig);
        thrSld.setVisible   (isTrig);
        atkBox.setVisible   (isTrig);
        relBox.setVisible   (isTrig);
    }

    void paintFreqGraph (juce::Graphics& g, juce::Rectangle<int> bounds, bool isOn)
    {
        auto box = bounds.toFloat();
        g.setColour (kBox);
        g.fillRoundedRectangle (box, 4.0f);
        g.setColour (kBorder);
        g.drawRoundedRectangle (box.reduced (0.5f), 4.0f, 1.0f);

        auto plot = box.reduced (6.0f, 6.0f);
        plot.removeFromBottom (13.0f);

        auto fToX = [plot] (double f) -> float
        {
            const double t = std::log (stomp::clampd (f, 100.0, 4000.0) / 100.0) / std::log (40.0);
            return plot.getX() + static_cast<float> (t) * plot.getWidth();
        };

        // -14 dB .. +8 dB range gives clean headroom around [-12 .. +6 dB]
        auto dbToY = [plot] (double db) -> float
        {
            const double t = stomp::clampd ((db + 14.0) / 22.0, 0.0, 1.0);
            return plot.getBottom() - static_cast<float> (t) * plot.getHeight();
        };

        // Grid + ticks (100, 500, 1k, 2k, 4k Hz)
        const double ticks[5] = { 100.0, 500.0, 1000.0, 2000.0, 4000.0 };
        const char*  names[5] = { "100", "500", "1k", "2k", "4k" };
        g.setFont (monoFont (8.2f));
        for (int i = 0; i < 5; ++i)
        {
            const float x = fToX (ticks[i]);
            g.setColour (kBorder.withAlpha (0.55f));
            g.drawVerticalLine (static_cast<int> (x), plot.getY(), plot.getBottom());

            g.setColour (kMuted.withAlpha (0.85f));
            const int tw = 24;
            int tx = static_cast<int> (x) - tw / 2;
            tx = juce::jlimit (bounds.getX() + 2, bounds.getRight() - tw - 2, tx);
            g.drawText (names[i], tx, static_cast<int> (plot.getBottom()) + 1, tw, 12,
                        i == 0 ? juce::Justification::centredLeft
                               : (i == 4 ? juce::Justification::centredRight : juce::Justification::centred),
                        false);
        }

        // 0 dB line
        g.setColour (kMuted.withAlpha (0.4f));
        g.drawHorizontalLine (static_cast<int> (dbToY (0.0)), plot.getX(), plot.getRight());

        const double fcLow  = static_cast<double> (rawVal (wah::ids::lowFreq,  wah::kDefLowFreqHz));
        const double qLow   = static_cast<double> (rawVal (wah::ids::lowQ,     wah::kDefLowQ));
        const double gLow   = static_cast<double> (rawVal (wah::ids::lowGain,  wah::kDefGainDb));
        const double fcHigh = static_cast<double> (rawVal (wah::ids::highFreq, wah::kDefHighFreqHz));
        const double qHigh  = static_cast<double> (rawVal (wah::ids::highQ,    wah::kDefHighQ));
        const double gHigh  = static_cast<double> (rawVal (wah::ids::highGain, wah::kDefGainDb));

        const double pos    = static_cast<double> (envPos);
        const double fcCur  = std::exp (std::log (std::max (100.0, fcLow)) + pos * (std::log (std::max (100.0, fcHigh)) - std::log (std::max (100.0, fcLow))));
        const double qCur   = std::exp (std::log (std::max (1.0, qLow))    + pos * (std::log (std::max (1.0, qHigh))  - std::log (std::max (1.0, qLow))));
        const double gCur   = gLow + pos * (gHigh - gLow);

        auto buildCurve = [&] (double fc, double q, double gdb) -> juce::Path
        {
            juce::Path p;
            const int steps = std::max (40, static_cast<int> (plot.getWidth()));
            for (int px = 0; px <= steps; ++px)
            {
                const double t  = static_cast<double> (px) / static_cast<double> (steps);
                const double f  = 100.0 * std::pow (40.0, t);
                const double db = wah::evalPeakMagDb (f, sr, fc, q, gdb);
                const float  x  = plot.getX() + static_cast<float> (t) * plot.getWidth();
                const float  y  = dbToY (db);
                if (px == 0) p.startNewSubPath (x, y);
                else         p.lineTo (x, y);
            }
            return p;
        };

        g.saveState();
        g.reduceClipRegion (plot.toNearestInt().expanded (1, 1));

        const float dashes[2] = { 3.0f, 3.0f };
        juce::PathStrokeType stroke (1.0f);

        juce::Path pLow = buildCurve (fcLow, qLow, gLow);
        juce::Path pLowDashed;
        stroke.createDashedStroke (pLowDashed, pLow, dashes, 2);
        g.setColour (kMuted.withAlpha (0.55f));
        g.strokePath (pLowDashed, juce::PathStrokeType (1.0f));

        juce::Path pHigh = buildCurve (fcHigh, qHigh, gHigh);
        juce::Path pHighDashed;
        stroke.createDashedStroke (pHighDashed, pHigh, dashes, 2);
        g.setColour (kOutput.withAlpha (0.45f));
        g.strokePath (pHighDashed, juce::PathStrokeType (1.0f));

        juce::Path pCur = buildCurve (fcCur, qCur, gCur);
        g.setColour (isOn ? kAccent : kMuted);
        g.strokePath (pCur, juce::PathStrokeType (1.8f));

        // Peak marker dot
        const float px = fToX (fcCur);
        const float py = dbToY (wah::evalPeakMagDb (fcCur, sr, fcCur, qCur, gCur));
        g.setColour (isOn ? kAccent : kMuted);
        g.fillEllipse (px - 3.6f, py - 3.6f, 7.2f, 7.2f);
        g.setColour (kBg);
        g.drawEllipse (px - 3.6f, py - 3.6f, 7.2f, 7.2f, 1.0f);

        g.restoreState();
    }

    void paintEnvTrack (juce::Graphics& g, juce::Rectangle<int> bounds, bool isOn)
    {
        g.setColour (kMuted.withAlpha (0.85f));
        g.setFont (uiFont (8.2f, true));
        g.drawText ("LOW",  bounds.getX(), bounds.getY(), 26, bounds.getHeight(), juce::Justification::centredLeft, false);
        g.drawText ("HIGH", bounds.getRight() - 28, bounds.getY(), 28, bounds.getHeight(), juce::Justification::centredRight, false);

        const float tx0 = static_cast<float> (bounds.getX() + 26);
        const float tx1 = static_cast<float> (bounds.getRight() - 30);
        const float tw  = std::max (10.0f, tx1 - tx0);
        const float cy  = bounds.getCentreY();

        g.setColour (kBox);
        g.fillRoundedRectangle (tx0, cy - 2.0f, tw, 4.0f, 2.0f);
        g.setColour (kBorder);
        g.drawRoundedRectangle (tx0, cy - 2.0f, tw, 4.0f, 2.0f, 0.8f);

        const float mx = tx0 + envPos * tw;
        g.setColour (isOn ? kAccent : kMuted);
        g.fillRoundedRectangle (tx0, cy - 2.0f, std::max (0.0f, mx - tx0), 4.0f, 2.0f);
        g.fillEllipse (mx - 3.5f, cy - 3.5f, 7.0f, 7.0f);
    }

    juce::AudioProcessorValueTreeState& apvts;
    int    slotIndex  = 0;
    int    activeMode = 0;
    float  envPos     = 0.5f;
    float  inPkDb     = wah::kMinInPkDb;
    double sr         = 48000.0;

    // Layout rects
    int posLabelY    = 156;
    int lowHighTopY  = 314;
    int outTopY      = 454;
    int mixTopY      = 496;
    juce::Rectangle<int> graphRect;
    juce::Rectangle<int> envTrackRect;
    juce::Rectangle<int> ctxRect;
    juce::Rectangle<int> inReadoutRect;

    // Controls
    FlatBtn btnOn { "ON", kAccentDim, kAccent, kText };
    std::unique_ptr<FlatBtn> btnMode[3];

    NumBox     posBox { wah::kMinPos, wah::kMaxPos, wah::kDefPos };
    FlatSlider posSld { kAccent };

    NumBox     tempoBox { wah::kMinTempoBpm, wah::kMaxTempoBpm, wah::kDefTempoBpm };
    FlatSlider tempoSld { kAccent };
FlatBtn btnSync { "SYNC", kAccentDim, kAccent, kText };
    FlatBtn btnDiv  { "1/4 v", kAccentDim, kAccent, kText };
    NumBox thrBox { wah::kMinThrDb, wah::kMaxThrDb, wah::kDefThrDb };
                    FlatSlider thrSld { kAccent };
    NumBox atkBox { wah::kMinAtkMs, wah::kMaxAtkMs, wah::kDefAtkMs };
    NumBox relBox { wah::kMinRelMs, wah::kMaxRelMs, wah::kDefRelMs };

    NumBox lowFreqBox  { wah::kMinFreqHz, wah::kMaxFreqHz, wah::kDefLowFreqHz };
    NumBox lowQBox     { wah::kMinQ,      wah::kMaxQ,      wah::kDefLowQ };
    NumBox lowGainBox  { wah::kMinGainDb, wah::kMaxGainDb, wah::kDefGainDb };
    NumBox highFreqBox { wah::kMinFreqHz, wah::kMaxFreqHz, wah::kDefHighFreqHz };
    NumBox highQBox    { wah::kMinQ,      wah::kMaxQ,      wah::kDefHighQ };
    NumBox highGainBox { wah::kMinGainDb, wah::kMaxGainDb, wah::kDefGainDb };

    NumBox     outBox { wah::kMinOutDb,  wah::kMaxOutDb,  wah::kDefOutDb };
    FlatSlider outSld { kOutput };
    NumBox     mixBox { wah::kMinMixPct, wah::kMaxMixPct, wah::kDefMixPct };
    FlatSlider mixSld { kAccent };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WahModuleView)
};

} // namespace rmkm::stompui

// Author: RMK Mykolaiv | Code assistance: Gemini | Inspired by Sonitus:wahwah | License: GPL-3.0-or-later
