#pragma once

#include <JuceHeader.h>
#include "StompCommon.h"
#include "WahDsp.h"

#include <array>
#include <atomic>

namespace rmkm::stomp
{
// =========================================================================
//  Lightweight K-weighted Momentary LUFS meter (BS.1770 coeffs, from MB5)
// =========================================================================
struct BiquadK
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0;
    double a1 = 0.0, a2 = 0.0;
    double z1 = 0.0, z2 = 0.0;

    void reset() noexcept { z1 = 0.0; z2 = 0.0; }

    void setHighShelf (double sr, double fcHz, double q, double gainDb) noexcept
    {
        const double safeSr = std::max (8000.0, sr);
        const double A  = std::pow (10.0, gainDb / 40.0);
        const double w0 = 2.0 * 3.14159265358979323846 * std::min (fcHz, safeSr * 0.45) / safeSr;
        const double cw = std::cos (w0);
        const double sw = std::sin (w0);
        const double alpha = sw / (2.0 * std::max (0.1, q));
        const double sa = 2.0 * std::sqrt (A) * alpha;

        const double a0 = (A + 1.0) - (A - 1.0) * cw + sa;
        b0 = (A * ((A + 1.0) + (A - 1.0) * cw + sa)) / a0;
        b1 = (-2.0 * A * ((A - 1.0) + (A + 1.0) * cw)) / a0;
        b2 = (A * ((A + 1.0) + (A - 1.0) * cw - sa)) / a0;
        a1 = (2.0 * ((A - 1.0) - (A + 1.0) * cw)) / a0;
        a2 = ((A + 1.0) - (A - 1.0) * cw - sa) / a0;
    }

    void setHighPass (double sr, double fcHz, double q) noexcept
    {
        const double safeSr = std::max (8000.0, sr);
        const double w0 = 2.0 * 3.14159265358979323846 * std::min (fcHz, safeSr * 0.45) / safeSr;
        const double cw = std::cos (w0);
        const double sw = std::sin (w0);
        const double alpha = sw / (2.0 * std::max (0.1, q));

        const double a0 = 1.0 + alpha;
        b0 = ((1.0 + cw) * 0.5) / a0;
        b1 = (-(1.0 + cw)) / a0;
        b2 = ((1.0 + cw) * 0.5) / a0;
        a1 = (-2.0 * cw) / a0;
        a2 = (1.0 - alpha) / a0;
    }

    inline float process (float x) noexcept
    {
        const double xd = static_cast<double> (x);
        const double y  = b0 * xd + z1;
        z1 = b1 * xd - a1 * y + z2;
        z2 = b2 * xd - a2 * y;
        if (std::abs (z1) < 1.0e-20) z1 = 0.0;
        if (std::abs (z2) < 1.0e-20) z2 = 0.0;
        return static_cast<float> (y);
    }
};

struct MomentaryLufsMeter
{
    BiquadK hsL, hpL, hsR, hpR;
    double alphaM = 0.001;
    double powM   = 0.0;

    void prepare (double sr) noexcept
    {
        const double safeSr = std::max (8000.0, sr);
        hsL.setHighShelf (safeSr, 1681.97445, 0.7071752, 3.9998438);
        hpL.setHighPass  (safeSr, 38.1354709, 0.5003270);
        hsR.setHighShelf (safeSr, 1681.97445, 0.7071752, 3.9998438);
        hpR.setHighPass  (safeSr, 38.1354709, 0.5003270);
        alphaM = 1.0 - std::exp (-1.0 / (safeSr * 0.400));
        reset();
    }

    void reset() noexcept
    {
        hsL.reset(); hpL.reset();
        hsR.reset(); hpR.reset();
        powM = 0.0;
    }

    inline void push (float l, float r) noexcept
    {
        const float kl = hpL.process (hsL.process (l));
        const float kr = hpR.process (hsR.process (r));
        const double p = static_cast<double> (kl) * static_cast<double> (kl)
                       + static_cast<double> (kr) * static_cast<double> (kr);
        powM += alphaM * (p - powM);
        if (powM < 1.0e-20) powM = 0.0;
    }

    float getM() const noexcept
    {
        return static_cast<float> (-0.691 + 10.0 * std::log10 (std::max (1.0e-10, powM)));
    }
};

} // namespace rmkm::stomp

// =========================================================================
//  StompProcessor - 5-slot pedalboard container with isolated WahDsp
// =========================================================================
class StompProcessor : public juce::AudioProcessor
{
public:
    StompProcessor();
    ~StompProcessor() override = default;

    // AudioProcessor interface
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "STOMP"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Board & Slot control (Message thread)
    void setSlotPedal (int slotIdx, rmkm::stomp::PedalId pedalId);
    void swapSlots (int slotA, int slotB);
    void resetAllParams();

    // A / B / C / D compare slots (from MB5)
    int  getActiveCompareSlot() const noexcept { return activeCompareSlot; }
    void switchCompareSlot (int slotIdx);
    void copyCurrentToCompareSlot (int slotIdx);

    // Presets (Default + user XML)
    juce::File getPresetDirectory() const;
    juce::StringArray getUserPresetNames() const;
    bool saveUserPreset (const juce::String& name);
    bool loadPreset (const juce::String& name);
    bool deleteUserPreset (const juce::String& name);
    juce::String currentPresetName { "Default" };
// Per-slot pedal presets (Default + user XML per pedal type)
    rmkm::stomp::PedalId getSlotPedal (int slotIdx) const noexcept;
    juce::File getPedalPresetDirectory (rmkm::stomp::PedalId pedalId) const;
    juce::StringArray getSlotPresetList (int slotIdx) const;
    juce::String getSlotPresetName (int slotIdx) const;
    bool saveSlotPreset (int slotIdx, const juce::String& name);
    bool loadSlotPreset (int slotIdx, const juce::String& name);
    bool deleteSlotPreset (int slotIdx, const juce::String& name);
    // Telemetry getters (lock-free, read by UI timer)
    double getCurrentSampleRate() const noexcept { return currentSrHz.load (std::memory_order_relaxed); }
    float  getSlotEnvPos (int slotIdx) const noexcept;
    float  getSlotInPkDb (int slotIdx) const noexcept;
    void   resetSlotInPk (int slotIdx) noexcept;

    float getInPkDb()    const noexcept { return inPkDbAtom.load (std::memory_order_relaxed); }
    float getOutPkDb()   const noexcept { return outPkDbAtom.load (std::memory_order_relaxed); }
    float getInRmsDb()   const noexcept { return inRmsDbAtom.load (std::memory_order_relaxed); }
    float getOutRmsDb()  const noexcept { return outRmsDbAtom.load (std::memory_order_relaxed); }
    float getOutLufsM()  const noexcept { return outLufsMAtom.load (std::memory_order_relaxed); }
    float getDeltaDb()   const noexcept { return deltaDbAtom.load (std::memory_order_relaxed); }
    void  resetGlobalPeaks() noexcept;

    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;

    std::atomic<bool> uiActive { false };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void cacheParameterPointers() noexcept;
    void applyDefaultParams (bool wrapTransaction);

    struct SlotParamPtrs
    {
        const std::atomic<float>* pedalId = nullptr;
        rmkm::wah::WahParamPtrs wah;
    };

    // Cached atomic parameter pointers (0 map lookups on audio thread)
    const std::atomic<float>* ptrBypass    = nullptr;
    const std::atomic<float>* ptrDelta     = nullptr;
    const std::atomic<float>* ptrDeltaMode = nullptr;
    const std::atomic<float>* ptrMasterMix = nullptr;
    std::array<SlotParamPtrs, rmkm::stomp::kNumSlots> slotPtrs {};

    // Per-slot DSP instances
    std::array<rmkm::wah::WahDsp, rmkm::stomp::kNumSlots> wahDsp;
    std::array<rmkm::stomp::PedalId, rmkm::stomp::kNumSlots> lastPedalId {};
    std::array<std::atomic<bool>, rmkm::stomp::kNumSlots> slotResetPending {};
std::array<juce::String, rmkm::stomp::kNumSlots> slotPresetNames {};
    // Preallocated scratch buffers (zero heap allocation in processBlock)
    static constexpr int kDefaultScratchCap = 4096;
    juce::AudioBuffer<float> dryBuf;
    juce::AudioBuffer<float> wetBuf;

    // Master smoothing & meters
    double sr            = 48000.0;
    double mixAlpha      = 0.003;
    double gateAlpha     = 0.004;
    double rmsAlpha      = 0.0001;
    double smMasterMix   = 1.0;
    double smBypass      = 0.0;
    double smDelta       = 0.0;
    bool   masterSnapped = false;

    double dryRmsSq = 0.0, procRmsSq = 0.0;
    double inRmsSq  = 0.0, outRmsSq  = 0.0;
    float  inPkHoldLin = 0.0f, outPkHoldLin = 0.0f;
    rmkm::stomp::MomentaryLufsMeter lufsDry;
    rmkm::stomp::MomentaryLufsMeter lufsProc;

    std::atomic<double> currentSrHz  { 48000.0 };
    std::atomic<float>  inPkDbAtom   { -100.0f };
    std::atomic<float>  outPkDbAtom  { -100.0f };
    std::atomic<float>  inRmsDbAtom  { -100.0f };
    std::atomic<float>  outRmsDbAtom { -100.0f };
    std::atomic<float>  outLufsMAtom { -70.0f };
    std::atomic<float>  deltaDbAtom  { 0.0f };
    std::atomic<bool>   globalPkResetPending { false };

    // A/B/C/D compare state snapshots
    std::array<juce::ValueTree, rmkm::stomp::kNumCompare> compareSlots;
    int activeCompareSlot = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StompProcessor)
};

// Author: RMK Mykolaiv | Code assistance: Gemini | Inspired by Sonitus:wahwah | License: GPL-3.0-or-later
