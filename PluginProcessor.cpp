#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
using namespace rmkm::stomp;
namespace wah = rmkm::wah;

static juce::NormalisableRange<float> makeLinRange (float lo, float hi, float step)
{
    return juce::NormalisableRange<float> (lo, hi, step);
}

static juce::NormalisableRange<float> makeLogRange (float lo, float hi, float step)
{
    const float safeLo = std::max (1.0e-4f, lo);
    const float safeHi = std::max (safeLo * 1.01f, hi);
    const float ratio  = safeHi / safeLo;
    const float logR   = std::log (ratio);

    return juce::NormalisableRange<float> (
        safeLo, safeHi,
        [safeLo, safeHi, ratio] (float, float, float norm) noexcept
        {
            return clampf (safeLo * std::pow (ratio, clampf (norm, 0.0f, 1.0f)), safeLo, safeHi);
        },
        [safeLo, safeHi, logR] (float, float, float val) noexcept
        {
            return clampf (std::log (clampf (val, safeLo, safeHi) / safeLo) / logR, 0.0f, 1.0f);
        },
        [safeLo, safeHi, step] (float, float, float val) noexcept
        {
            const float snapped = (step > 0.0f) ? (std::round (val / step) * step) : val;
            return clampf (snapped, safeLo, safeHi);
        });
}

static juce::ParameterID makeParamId (const juce::String& id)
{
    return juce::ParameterID (id, kStateVersion);
}

static const std::array<const char*, 17> kWahBaseIds =
{
    wah::ids::on, wah::ids::mode, wah::ids::pos, wah::ids::tempo,
    wah::ids::sync, wah::ids::div,
    wah::ids::thr, wah::ids::atk, wah::ids::rel,
    wah::ids::lowFreq, wah::ids::lowQ, wah::ids::lowGain,
    wah::ids::highFreq, wah::ids::highQ, wah::ids::highGain,
    wah::ids::out, wah::ids::mix
};

} // namespace

// =========================================================================
//  Parameter Layout (4 master + 5 x [pedalId + 15 WAH params])
// =========================================================================
juce::AudioProcessorValueTreeState::ParameterLayout StompProcessor::createParameterLayout()
{
    using namespace rmkm::stomp;
    namespace wah = rmkm::wah;

    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // Master board parameters
    layout.add (std::make_unique<juce::AudioParameterBool> (
        makeParamId (masterIds::bypass), "Bypass", false));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        makeParamId (masterIds::delta), "Delta", false));

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        makeParamId (masterIds::deltaMode), "Delta Mode",
        juce::StringArray { "RMS", "LUFS-M" }, 0));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        makeParamId (masterIds::masterMix), "Master Dry/Wet",
        makeLinRange (0.0f, 100.0f, 0.5f), 100.0f));

    // Per-slot parameters (s0_..s4_)
    for (int i = 0; i < kNumSlots; ++i)
    {
        auto pId = [i] (const char* base) { return makeParamId (slotParamId (i, base)); };
        auto lbl = [i] (const char* name) { return "S" + juce::String (i + 1) + " " + name; };

        // Slot 0 starts with neutral WAH (0 dB gains / 0 dB output); Slots 1..4 start Empty
        const int defPedal = static_cast<int> (PedalId::Empty);

        layout.add (std::make_unique<juce::AudioParameterChoice> (
            pId (masterIds::pedalKey), lbl ("Pedal"),
            juce::StringArray { "Empty", "WAH" }, defPedal));

        layout.add (std::make_unique<juce::AudioParameterBool> (
            pId (wah::ids::on), lbl ("WAH ON"), true));

        layout.add (std::make_unique<juce::AudioParameterChoice> (
            pId (wah::ids::mode), lbl ("WAH Mode"),
            juce::StringArray { "MAN", "AUTO", "TRIG" }, 0));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            pId (wah::ids::pos), lbl ("WAH Pos"),
            makeLinRange (wah::kMinPos, wah::kMaxPos, 0.1f), wah::kDefPos));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            pId (wah::ids::tempo), lbl ("WAH Tempo"),
            makeLogRange (wah::kMinTempoBpm, wah::kMaxTempoBpm, 0.5f), wah::kDefTempoBpm));
layout.add (std::make_unique<juce::AudioParameterBool> (
            pId (wah::ids::sync), lbl ("WAH Sync"), false));

        layout.add (std::make_unique<juce::AudioParameterChoice> (
            pId (wah::ids::div), lbl ("WAH Div"),
            juce::StringArray { "1/1", "1/2", "1/2.", "1/2T", "1/4", "1/4.", "1/4T", "1/8", "1/8.", "1/8T", "1/16" },
            wah::kDefSyncDiv));
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            pId (wah::ids::thr), lbl ("WAH Thr"),
            makeLinRange (wah::kMinThrDb, wah::kMaxThrDb, 0.1f), wah::kDefThrDb));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            pId (wah::ids::atk), lbl ("WAH Atk"),
            makeLogRange (wah::kMinAtkMs, wah::kMaxAtkMs, 1.0f), wah::kDefAtkMs));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            pId (wah::ids::rel), lbl ("WAH Rel"),
            makeLogRange (wah::kMinRelMs, wah::kMaxRelMs, 1.0f), wah::kDefRelMs));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            pId (wah::ids::lowFreq), lbl ("WAH Low Freq"),
            makeLogRange (wah::kMinFreqHz, wah::kMaxFreqHz, 1.0f), wah::kDefLowFreqHz));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            pId (wah::ids::lowQ), lbl ("WAH Low Q"),
            makeLogRange (wah::kMinQ, wah::kMaxQ, 0.1f), wah::kDefLowQ));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            pId (wah::ids::lowGain), lbl ("WAH Low Gain"),
            makeLinRange (wah::kMinGainDb, wah::kMaxGainDb, 0.1f), wah::kDefGainDb));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            pId (wah::ids::highFreq), lbl ("WAH High Freq"),
            makeLogRange (wah::kMinFreqHz, wah::kMaxFreqHz, 1.0f), wah::kDefHighFreqHz));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            pId (wah::ids::highQ), lbl ("WAH High Q"),
            makeLogRange (wah::kMinQ, wah::kMaxQ, 0.1f), wah::kDefHighQ));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            pId (wah::ids::highGain), lbl ("WAH High Gain"),
            makeLinRange (wah::kMinGainDb, wah::kMaxGainDb, 0.1f), wah::kDefGainDb));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            pId (wah::ids::out), lbl ("WAH Output"),
            makeLinRange (wah::kMinOutDb, wah::kMaxOutDb, 0.1f), wah::kDefOutDb));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            pId (wah::ids::mix), lbl ("WAH Dry/Wet"),
            makeLinRange (wah::kMinMixPct, wah::kMaxMixPct, 0.5f), wah::kDefMixPct));
    }

    return layout;
}

// =========================================================================
//  Constructor & Lifecycle
// =========================================================================
StompProcessor::StompProcessor()
    : AudioProcessor (BusesProperties()
        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undoManager, "STOMP_PARAMS", createParameterLayout())
{
    cacheParameterPointers();

    for (int i = 0; i < rmkm::stomp::kNumSlots; ++i)
    {
        lastPedalId[static_cast<size_t> (i)] = rmkm::stomp::PedalId::Empty;
        slotResetPending[static_cast<size_t> (i)].store (false, std::memory_order_relaxed);
        slotPresetNames[static_cast<size_t> (i)] = "Default";
    }

    dryBuf.setSize (2, kDefaultScratchCap, false, true, false);
    wetBuf.setSize (2, kDefaultScratchCap, false, true, false);

    // Initialize A/B/C/D compare slots with neutral Default
    const juce::ValueTree initState = apvts.copyState();
    for (int c = 0; c < rmkm::stomp::kNumCompare; ++c)
        compareSlots[static_cast<size_t> (c)] = initState.createCopy();

    setLatencySamples (0);
}

void StompProcessor::cacheParameterPointers() noexcept
{
    using namespace rmkm::stomp;
    namespace wah = rmkm::wah;

    ptrBypass    = apvts.getRawParameterValue (masterIds::bypass);
    ptrDelta     = apvts.getRawParameterValue (masterIds::delta);
    ptrDeltaMode = apvts.getRawParameterValue (masterIds::deltaMode);
    ptrMasterMix = apvts.getRawParameterValue (masterIds::masterMix);

    for (int i = 0; i < kNumSlots; ++i)
    {
        auto& s = slotPtrs[static_cast<size_t> (i)];
        auto get = [this, i] (const char* base) noexcept -> const std::atomic<float>*
        {
            return apvts.getRawParameterValue (slotParamId (i, base));
        };

        s.pedalId      = get (masterIds::pedalKey);
        s.wah.on       = get (wah::ids::on);
        s.wah.mode     = get (wah::ids::mode);
        s.wah.pos      = get (wah::ids::pos);
        s.wah.tempo    = get (wah::ids::tempo);
        s.wah.sync     = get (wah::ids::sync);
        s.wah.div      = get (wah::ids::div);
        s.wah.thr      = get (wah::ids::thr);
        s.wah.atk      = get (wah::ids::atk);
        s.wah.rel      = get (wah::ids::rel);
        s.wah.lowFreq  = get (wah::ids::lowFreq);
        s.wah.lowQ     = get (wah::ids::lowQ);
        s.wah.lowGain  = get (wah::ids::lowGain);
        s.wah.highFreq = get (wah::ids::highFreq);
        s.wah.highQ    = get (wah::ids::highQ);
        s.wah.highGain = get (wah::ids::highGain);
        s.wah.out      = get (wah::ids::out);
        s.wah.mix      = get (wah::ids::mix);
    }
}

void StompProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = (std::isfinite (sampleRate) && sampleRate >= 8000.0) ? sampleRate : 48000.0;
    currentSrHz.store (sr, std::memory_order_relaxed);

    mixAlpha  = 1.0 - std::exp (-1.0 / (sr * 0.007)); // 7 ms one-pole
    gateAlpha = 1.0 - std::exp (-1.0 / (sr * 0.005)); // 5 ms click-free bypass / delta
    rmsAlpha  = 1.0 - std::exp (-1.0 / (sr * 0.300)); // 300 ms RMS window

    const int cap = std::max (kDefaultScratchCap, samplesPerBlock);
    dryBuf.setSize (2, cap, false, true, false);
    wetBuf.setSize (2, cap, false, true, false);

    for (int i = 0; i < rmkm::stomp::kNumSlots; ++i)
    {
        auto& dsp = wahDsp[static_cast<size_t> (i)];
        dsp.prepare (sr);
        const auto* ptr = slotPtrs[static_cast<size_t> (i)].pedalId;
        const int idx = (ptr != nullptr) ? static_cast<int> (std::lround (ptr->load (std::memory_order_relaxed))) : 0;
        lastPedalId[static_cast<size_t> (i)] = rmkm::stomp::pedalIdFromInt (idx);
        slotResetPending[static_cast<size_t> (i)].store (false, std::memory_order_relaxed);
    }

    lufsDry.prepare (sr);
    lufsProc.prepare (sr);

    dryRmsSq = procRmsSq = inRmsSq = outRmsSq = 0.0;
    inPkHoldLin = outPkHoldLin = 0.0f;
    masterSnapped = false;

    setLatencySamples (0);
}

bool StompProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainIn == juce::AudioChannelSet::mono()
        || mainIn == juce::AudioChannelSet::stereo();
}

// =========================================================================
//  Audio Thread (0-sample latency, allocation-free, lock-free)
// =========================================================================
void StompProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;

    const int numInCh  = getTotalNumInputChannels();
    const int numOutCh = getTotalNumOutputChannels();
    const int totalSamples = buffer.getNumSamples();

    for (int ch = numInCh; ch < numOutCh; ++ch)
        buffer.clear (ch, 0, totalSamples);

    if (numOutCh <= 0 || numInCh <= 0 || totalSamples <= 0)
        return;

    if (globalPkResetPending.exchange (false, std::memory_order_acq_rel))
    {
        inPkHoldLin  = 0.0f;
        outPkHoldLin = 0.0f;
    }

    const bool isStereo = (numInCh >= 2 && numOutCh >= 2);
    const double tgtBypass = (ptrBypass != nullptr && ptrBypass->load (std::memory_order_relaxed) > 0.5f) ? 1.0 : 0.0;
    const double tgtDelta  = (ptrDelta  != nullptr && ptrDelta->load  (std::memory_order_relaxed) > 0.5f) ? 1.0 : 0.0;
    const int    deltaMode = (ptrDeltaMode != nullptr && ptrDeltaMode->load (std::memory_order_relaxed) > 0.5f) ? 1 : 0;
    const double tgtMix    = (ptrMasterMix != nullptr)
        ? static_cast<double> (rmkm::stomp::clampf (ptrMasterMix->load (std::memory_order_relaxed), 0.0f, 100.0f)) * 0.01
        : 1.0;

    if (!masterSnapped)
    {
        smBypass      = tgtBypass;
        smDelta       = tgtDelta;
        smMasterMix   = tgtMix;
        masterSnapped = true;
    }
bool   hostValid   = false;
    double hostBpm     = 120.0;
    bool   hostPlaying = false;
    double hostPpq     = 0.0;
    if (auto* ph = getPlayHead())
    {
        if (const auto pos = ph->getPosition())
        {
            if (const auto bpmOpt = pos->getBpm())
            {
                if (std::isfinite (*bpmOpt) && *bpmOpt >= 1.0)
                {
                    hostValid = true;
                    hostBpm   = *bpmOpt;
                }
            }
            bool hasPpq = false;
            if (const auto ppqOpt = pos->getPpqPosition())
            {
                if (std::isfinite (*ppqOpt))
                {
                    hostPpq = *ppqOpt;
                    hasPpq  = true;
                }
            }
            hostPlaying = hasPpq && pos->getIsPlaying();
        }
    }
    const int scratchCap = std::max (1, dryBuf.getNumSamples());

    // Process in chunks <= scratchCap to guarantee 0 allocations even on unexpected host block sizes
    for (int offset = 0; offset < totalSamples; offset += scratchCap)
    {
        const int n = std::min (scratchCap, totalSamples - offset);

        float* ioL = buffer.getWritePointer (0, offset);
        float* ioR = isStereo ? buffer.getWritePointer (1, offset) : nullptr;
        float* dryL = dryBuf.getWritePointer (0);
        float* dryR = dryBuf.getWritePointer (1);
        float* wetL = wetBuf.getWritePointer (0);
        float* wetR = wetBuf.getWritePointer (1);

        for (int s = 0; s < n; ++s)
        {
            const float inL = std::isfinite (ioL[s]) ? ioL[s] : 0.0f;
            const float inR = isStereo ? (std::isfinite (ioR[s]) ? ioR[s] : 0.0f) : inL;
            dryL[s] = inL;
            wetL[s] = inL;
            if (isStereo)
            {
                dryR[s] = inR;
                wetR[s] = inR;
            }
        }

        // Skip slot DSP only when fully bypassed and smoothed bypass ramp has settled
        const bool fullyBypassed = (tgtBypass >= 0.9999 && smBypass >= 0.9999);
        if (!fullyBypassed)
        {
            for (int i = 0; i < rmkm::stomp::kNumSlots; ++i)
            {
                const auto& sp = slotPtrs[static_cast<size_t> (i)];
                const int rawPid = (sp.pedalId != nullptr)
                    ? static_cast<int> (std::lround (sp.pedalId->load (std::memory_order_relaxed)))
                    : 0;
                const auto curPid = rmkm::stomp::pedalIdFromInt (rawPid);
                auto& prevPid = lastPedalId[static_cast<size_t> (i)];
                auto& dsp = wahDsp[static_cast<size_t> (i)];

                const bool forceReset = slotResetPending[static_cast<size_t> (i)].exchange (false, std::memory_order_acq_rel);
                if (forceReset || curPid != prevPid)
                {
                    if (curPid == rmkm::stomp::PedalId::Wah)
                        dsp.reset();
                    prevPid = curPid;
                }

                if (curPid == rmkm::stomp::PedalId::Wah)
                {
                    const double chunkPpq = (hostValid && hostPlaying && offset > 0)
                    ? (hostPpq + (static_cast<double> (offset) / sr) * (hostBpm / 60.0))
                    : hostPpq;
                dsp.processBlock (wetL, isStereo ? wetR : nullptr, n, sp.wah,
                                  hostValid, hostBpm, hostPlaying, chunkPpq);
                }
            }
        }

        // Master DRY/WET, Bypass, DELTA & Metering
        for (int s = 0; s < n; ++s)
        {
            smMasterMix += mixAlpha  * (tgtMix    - smMasterMix);
            smBypass    += gateAlpha * (tgtBypass - smBypass);
            smDelta     += gateAlpha * (tgtDelta  - smDelta);

            if (std::abs (tgtMix    - smMasterMix) < 1.0e-7) smMasterMix = tgtMix;
            if (std::abs (tgtBypass - smBypass)    < 1.0e-7) smBypass    = tgtBypass;
            if (std::abs (tgtDelta  - smDelta)     < 1.0e-7) smDelta     = tgtDelta;

            const float dL = dryL[s];
            const float dR = isStereo ? dryR[s] : dL;
            const float wL = wetL[s];
            const float wR = isStereo ? wetR[s] : wL;

            const float m = static_cast<float> (smMasterMix);
            const float pL = dL + (wL - dL) * m;
            const float pR = dR + (wR - dR) * m;

            const float dlt = static_cast<float> (smDelta);
            const float effL = pL - dL * dlt;
            const float effR = pR - dR * dlt;

            const float byp = static_cast<float> (smBypass);
            const float outL = effL + (dL - effL) * byp;
            const float outR = effR + (dR - effR) * byp;

            ioL[s] = std::isfinite (outL) ? outL : 0.0f;
            if (isStereo)
                ioR[s] = std::isfinite (outR) ? outR : 0.0f;

            // Global Peak & RMS metering
            const float inPk  = isStereo ? std::max (std::abs (dL), std::abs (dR)) : std::abs (dL);
            const float outPk = isStereo ? std::max (std::abs (ioL[s]), std::abs (ioR[s])) : std::abs (ioL[s]);
            if (inPk  > inPkHoldLin)  inPkHoldLin  = inPk;
            if (outPk > outPkHoldLin) outPkHoldLin = outPk;

            const double inSq   = 0.5 * (static_cast<double> (dL) * dL + static_cast<double> (dR) * dR);
            const double procSq = 0.5 * (static_cast<double> (pL) * pL + static_cast<double> (pR) * pR);
            const double outSq  = 0.5 * (static_cast<double> (ioL[s]) * ioL[s] + static_cast<double> (outR) * outR);

            inRmsSq   += rmsAlpha * (inSq   - inRmsSq);
            dryRmsSq  += rmsAlpha * (inSq   - dryRmsSq);
            procRmsSq += rmsAlpha * (procSq - procRmsSq);
            outRmsSq  += rmsAlpha * (outSq  - outRmsSq);

            if (inRmsSq   < 1.0e-20) inRmsSq   = 0.0;
            if (dryRmsSq  < 1.0e-20) dryRmsSq  = 0.0;
            if (procRmsSq < 1.0e-20) procRmsSq = 0.0;
            if (outRmsSq  < 1.0e-20) outRmsSq  = 0.0;

            lufsDry.push (dL, dR);
            lufsProc.push (pL, pR);
        }
    }

    if (!globalPkResetPending.load (std::memory_order_acquire))
    {
        inPkDbAtom.store  (rmkm::stomp::clampf (rmkm::stomp::linToDb (inPkHoldLin),  -100.0f, 24.0f), std::memory_order_relaxed);
        outPkDbAtom.store (rmkm::stomp::clampf (rmkm::stomp::linToDb (outPkHoldLin), -100.0f, 24.0f), std::memory_order_relaxed);
    }

    inRmsDbAtom.store  (rmkm::stomp::linToDb (static_cast<float> (std::sqrt (inRmsSq))),  std::memory_order_relaxed);
    outRmsDbAtom.store (rmkm::stomp::linToDb (static_cast<float> (std::sqrt (outRmsSq))), std::memory_order_relaxed);
    outLufsMAtom.store (lufsProc.getM(), std::memory_order_relaxed);

    float diffDb = 0.0f;
    if (deltaMode == 1)
    {
        diffDb = lufsProc.getM() - lufsDry.getM();
    }
    else
    {
        const float pDb = rmkm::stomp::linToDb (static_cast<float> (std::sqrt (procRmsSq)));
        const float dDb = rmkm::stomp::linToDb (static_cast<float> (std::sqrt (dryRmsSq)));
        diffDb = pDb - dDb;
    }
    if (!std::isfinite (diffDb))
        diffDb = 0.0f;
    deltaDbAtom.store (rmkm::stomp::clampf (diffDb, -99.9f, 99.9f), std::memory_order_relaxed);
}

// =========================================================================
//  Board & Slot Operations (Message thread)
// =========================================================================
void StompProcessor::setSlotPedal (int slotIdx, rmkm::stomp::PedalId pedalId)
{
    if (slotIdx < 0 || slotIdx >= rmkm::stomp::kNumSlots)
        return;

    undoManager.beginNewTransaction ("Change Slot Pedal");
    rmkm::stomp::setParamPlain (
        apvts,
        rmkm::stomp::slotParamId (slotIdx, rmkm::stomp::masterIds::pedalKey),
        static_cast<float> (static_cast<int> (pedalId)),
        true);

    if (pedalId == rmkm::stomp::PedalId::Wah)
        slotResetPending[static_cast<size_t> (slotIdx)].store (true, std::memory_order_release);
    slotPresetNames[static_cast<size_t> (slotIdx)] = "Default";
}

void StompProcessor::swapSlots (int slotA, int slotB)
{
    using namespace rmkm::stomp;
    if (slotA < 0 || slotA >= kNumSlots || slotB < 0 || slotB >= kNumSlots || slotA == slotB)
        return;

    struct SlotSnapshot
    {
        float pedalId = 0.0f;
        std::array<float, 17> wahVals {};
    };

    auto capture = [this] (int idx) -> SlotSnapshot
    {
        SlotSnapshot snap;
        snap.pedalId = loadParamRaw (apvts, slotParamId (idx, masterIds::pedalKey), 0.0f);
        for (size_t k = 0; k < kWahBaseIds.size(); ++k)
            snap.wahVals[k] = loadParamRaw (apvts, slotParamId (idx, kWahBaseIds[k]), 0.0f);
        return snap;
    };

    auto apply = [this] (int idx, const SlotSnapshot& snap)
    {
        setParamPlain (apvts, slotParamId (idx, masterIds::pedalKey), snap.pedalId, true);
        for (size_t k = 0; k < kWahBaseIds.size(); ++k)
            setParamPlain (apvts, slotParamId (idx, kWahBaseIds[k]), snap.wahVals[k], true);
    };

    const SlotSnapshot snapA = capture (slotA);
    const SlotSnapshot snapB = capture (slotB);
    const bool typesChanged = (std::lround (snapA.pedalId) != std::lround (snapB.pedalId));

    undoManager.beginNewTransaction ("Swap Slots");
    apply (slotA, snapB);
    apply (slotB, snapA);
std::swap (slotPresetNames[static_cast<size_t> (slotA)], slotPresetNames[static_cast<size_t> (slotB)]);
    if (typesChanged)
    {
        slotResetPending[static_cast<size_t> (slotA)].store (true, std::memory_order_release);
        slotResetPending[static_cast<size_t> (slotB)].store (true, std::memory_order_release);
    }
}

void StompProcessor::applyDefaultParams (bool wrapTransaction)
{
    if (wrapTransaction)
        undoManager.beginNewTransaction ("Reset");

    for (auto* p : getParameters())
    {
        if (p == nullptr) continue;
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getDefaultValue());
        p->endChangeGesture();
    }
    currentPresetName = "Default";
    slotPresetNames.fill ("Default");
}

void StompProcessor::resetAllParams()
{
    applyDefaultParams (true);
    resetGlobalPeaks();
    for (int i = 0; i < rmkm::stomp::kNumSlots; ++i)
        resetSlotInPk (i);
}

// =========================================================================
//  A / B / C / D Compare Slots
// =========================================================================
void StompProcessor::switchCompareSlot (int slotIdx)
{
    if (slotIdx < 0 || slotIdx >= rmkm::stomp::kNumCompare || slotIdx == activeCompareSlot)
        return;

    compareSlots[static_cast<size_t> (activeCompareSlot)] = apvts.copyState();
    activeCompareSlot = slotIdx;

    if (compareSlots[static_cast<size_t> (activeCompareSlot)].isValid())
        apvts.replaceState (compareSlots[static_cast<size_t> (activeCompareSlot)].createCopy());
}

void StompProcessor::copyCurrentToCompareSlot (int slotIdx)
{
    if (slotIdx < 0 || slotIdx >= rmkm::stomp::kNumCompare)
        return;

    compareSlots[static_cast<size_t> (slotIdx)] = apvts.copyState();
}

// =========================================================================
//  Presets (Default + User XML)
// =========================================================================
juce::File StompProcessor::getPresetDirectory() const
{
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("RMK Mykolaiv")
        .getChildFile ("STOMP")
        .getChildFile ("Presets");
    if (!dir.exists())
        dir.createDirectory();
    return dir;
}

juce::StringArray StompProcessor::getUserPresetNames() const
{
    juce::StringArray names;
    auto dir = getPresetDirectory();
    for (const auto& entry : juce::RangedDirectoryIterator (dir, false, "*.xml"))
        names.add (entry.getFile().getFileNameWithoutExtension());
    names.sort (true);
    return names;
}

bool StompProcessor::saveUserPreset (const juce::String& name)
{
    const auto cleanName = juce::File::createLegalFileName (name.trim());
    if (cleanName.isEmpty() || cleanName.equalsIgnoreCase ("Default"))
        return false;

    auto state = apvts.copyState();
    if (auto xml = state.createXml())
    {
        xml->setAttribute ("stateVersion", rmkm::stomp::kStateVersion);
        xml->setAttribute ("presetName", cleanName);
        const auto file = getPresetDirectory().getChildFile (cleanName + ".xml");
        if (file.replaceWithText (xml->toString()))
        {
            currentPresetName = cleanName;
            return true;
        }
    }
    return false;
}

bool StompProcessor::loadPreset (const juce::String& name)
{
    if (name.equalsIgnoreCase ("Default"))
    {
        applyDefaultParams (true);
        return true;
    }

    const auto cleanName = juce::File::createLegalFileName (name.trim());
    const auto file = getPresetDirectory().getChildFile (cleanName + ".xml");
    if (!file.existsAsFile())
        return false;

    if (auto xml = juce::XmlDocument::parse (file))
    {
        const auto vt = juce::ValueTree::fromXml (*xml);
        if (vt.isValid() && vt.hasType (apvts.state.getType()))
        {
            undoManager.beginNewTransaction ("Load Preset");
            apvts.replaceState (vt);
            currentPresetName = cleanName;
            return true;
        }
    }
    return false;
}

bool StompProcessor::deleteUserPreset (const juce::String& name)
{
    const auto cleanName = juce::File::createLegalFileName (name.trim());
    const auto file = getPresetDirectory().getChildFile (cleanName + ".xml");
    if (!file.existsAsFile())
        return false;

    const bool ok = file.deleteFile();
    if (ok && currentPresetName.equalsIgnoreCase (cleanName))
        currentPresetName = "Default";
    return ok;
}
// =========================================================================
//  Per-slot Pedal Presets (Default + User XML per pedal type)
// =========================================================================
rmkm::stomp::PedalId StompProcessor::getSlotPedal (int slotIdx) const noexcept
{
    if (slotIdx < 0 || slotIdx >= rmkm::stomp::kNumSlots)
        return rmkm::stomp::PedalId::Empty;
    const auto* ptr = slotPtrs[static_cast<size_t> (slotIdx)].pedalId;
    const int raw = (ptr != nullptr) ? static_cast<int> (std::lround (ptr->load (std::memory_order_relaxed))) : 0;
    return rmkm::stomp::pedalIdFromInt (raw);
}

juce::File StompProcessor::getPedalPresetDirectory (rmkm::stomp::PedalId pedalId) const
{
    if (pedalId != rmkm::stomp::PedalId::Wah)
        return {};

    auto dir = getPresetDirectory().getChildFile ("WAH");
    if (!dir.exists())
        dir.createDirectory();
    return dir;
}

juce::StringArray StompProcessor::getSlotPresetList (int slotIdx) const
{
    juce::StringArray names;
    const auto pid = getSlotPedal (slotIdx);
    if (pid == rmkm::stomp::PedalId::Empty)
        return names;

    const auto dir = getPedalPresetDirectory (pid);
    if (!dir.isDirectory())
        return names;

    for (const auto& entry : juce::RangedDirectoryIterator (dir, false, "*.xml"))
        names.add (entry.getFile().getFileNameWithoutExtension());
    names.sort (true);
    return names;
}

juce::String StompProcessor::getSlotPresetName (int slotIdx) const
{
    if (slotIdx < 0 || slotIdx >= rmkm::stomp::kNumSlots)
        return "Default";
    const auto& s = slotPresetNames[static_cast<size_t> (slotIdx)];
    return s.isEmpty() ? juce::String ("Default") : s;
}

bool StompProcessor::saveSlotPreset (int slotIdx, const juce::String& name)
{
    const auto pid = getSlotPedal (slotIdx);
    if (pid != rmkm::stomp::PedalId::Wah)
        return false;

    const auto cleanName = juce::File::createLegalFileName (name.trim());
    if (cleanName.isEmpty() || cleanName.equalsIgnoreCase ("Default"))
        return false;

    juce::XmlElement xml ("StompPedalPreset");
    xml.setAttribute ("stateVersion", rmkm::stomp::kStateVersion);
    xml.setAttribute ("pedalId", static_cast<int> (pid));
    xml.setAttribute ("presetName", cleanName);

    for (const char* baseId : kWahBaseIds)
    {
        const float val = rmkm::stomp::loadParamRaw (
            apvts, rmkm::stomp::slotParamId (slotIdx, baseId), 0.0f);
        auto* pEl = xml.createNewChildElement ("PARAM");
        pEl->setAttribute ("id", baseId);
        pEl->setAttribute ("value", static_cast<double> (val));
    }

    const auto file = getPedalPresetDirectory (pid).getChildFile (cleanName + ".xml");
    if (file.replaceWithText (xml.toString()))
    {
        slotPresetNames[static_cast<size_t> (slotIdx)] = cleanName;
        return true;
    }
    return false;
}

bool StompProcessor::loadSlotPreset (int slotIdx, const juce::String& name)
{
    const auto pid = getSlotPedal (slotIdx);
    if (pid != rmkm::stomp::PedalId::Wah)
        return false;

    if (name.equalsIgnoreCase ("Default"))
    {
        undoManager.beginNewTransaction ("Load Pedal Preset");
        for (const char* baseId : kWahBaseIds)
        {
            if (auto* p = apvts.getParameter (rmkm::stomp::slotParamId (slotIdx, baseId)))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (p->getDefaultValue());
                p->endChangeGesture();
            }
        }
        slotPresetNames[static_cast<size_t> (slotIdx)] = "Default";
        return true;
    }

    const auto cleanName = juce::File::createLegalFileName (name.trim());
    const auto file = getPedalPresetDirectory (pid).getChildFile (cleanName + ".xml");
    if (!file.existsAsFile())
        return false;

    if (auto xml = juce::XmlDocument::parse (file))
    {
        if (xml->hasTagName ("StompPedalPreset")
            && xml->getIntAttribute ("pedalId", -1) == static_cast<int> (pid))
        {
            undoManager.beginNewTransaction ("Load Pedal Preset");
            for (auto* pEl = xml->getFirstChildElement(); pEl != nullptr; pEl = pEl->getNextElement())
            {
                if (!pEl->hasTagName ("PARAM"))
                    continue;
                const auto baseId = pEl->getStringAttribute ("id");
                if (baseId.isEmpty())
                    continue;
                const float val = static_cast<float> (pEl->getDoubleAttribute ("value", 0.0));
                rmkm::stomp::setParamPlain (
                    apvts, rmkm::stomp::slotParamId (slotIdx, baseId.toRawUTF8()), val, true);
            }
            slotPresetNames[static_cast<size_t> (slotIdx)] = cleanName;
            return true;
        }
    }
    return false;
}

bool StompProcessor::deleteSlotPreset (int slotIdx, const juce::String& name)
{
    const auto pid = getSlotPedal (slotIdx);
    if (pid == rmkm::stomp::PedalId::Empty)
        return false;

    const auto cleanName = juce::File::createLegalFileName (name.trim());
    const auto file = getPedalPresetDirectory (pid).getChildFile (cleanName + ".xml");
    if (!file.existsAsFile())
        return false;

    const bool ok = file.deleteFile();
    if (ok)
    {
        for (int i = 0; i < rmkm::stomp::kNumSlots; ++i)
            if (getSlotPedal (i) == pid && slotPresetNames[static_cast<size_t> (i)].equalsIgnoreCase (cleanName))
                slotPresetNames[static_cast<size_t> (i)] = "Default";
    }
    return ok;
}
// =========================================================================
//  Telemetry Accessors
// =========================================================================
float StompProcessor::getSlotEnvPos (int slotIdx) const noexcept
{
    if (slotIdx < 0 || slotIdx >= rmkm::stomp::kNumSlots) return 0.0f;
    return wahDsp[static_cast<size_t> (slotIdx)].getEnvPos();
}

float StompProcessor::getSlotInPkDb (int slotIdx) const noexcept
{
    if (slotIdx < 0 || slotIdx >= rmkm::stomp::kNumSlots) return rmkm::wah::kMinInPkDb;
    return wahDsp[static_cast<size_t> (slotIdx)].getInPkDb();
}

void StompProcessor::resetSlotInPk (int slotIdx) noexcept
{
    if (slotIdx < 0 || slotIdx >= rmkm::stomp::kNumSlots) return;
    wahDsp[static_cast<size_t> (slotIdx)].resetInPk();
}

void StompProcessor::resetGlobalPeaks() noexcept
{
    globalPkResetPending.store (true, std::memory_order_release);
    inPkDbAtom.store  (-100.0f, std::memory_order_relaxed);
    outPkDbAtom.store (-100.0f, std::memory_order_relaxed);
}

// =========================================================================
//  State Save / Restore (stateVersion = 1)
// =========================================================================
void StompProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    compareSlots[static_cast<size_t> (activeCompareSlot)] = apvts.copyState();

    juce::XmlElement root ("StompState");
    root.setAttribute ("stateVersion", rmkm::stomp::kStateVersion);
    root.setAttribute ("activeCompareSlot", activeCompareSlot);
    root.setAttribute ("currentPresetName", currentPresetName);
for (int i = 0; i < rmkm::stomp::kNumSlots; ++i)
        root.setAttribute ("slotPresetName" + juce::String (i), slotPresetNames[static_cast<size_t> (i)]);
    if (auto apvtsXml = apvts.copyState().createXml())
        root.addChildElement (apvtsXml.release());

    auto* slotsEl = root.createNewChildElement ("CompareSlots");
    for (int c = 0; c < rmkm::stomp::kNumCompare; ++c)
    {
        auto* wrap = slotsEl->createNewChildElement ("Slot" + juce::String (c));
        if (compareSlots[static_cast<size_t> (c)].isValid())
        {
            if (auto sXml = compareSlots[static_cast<size_t> (c)].createXml())
                wrap->addChildElement (sXml.release());
        }
    }

    copyXmlToBinary (root, destData);
}

void StompProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr)
        return;

    const auto paramsTag = apvts.state.getType().toString();

    if (xml->hasTagName ("StompState"))
    {
        const int savedVer = xml->getIntAttribute ("stateVersion", 1);
        juce::ignoreUnused (savedVer); // Reserved for future v2+ migration

        activeCompareSlot = juce::jlimit (0, rmkm::stomp::kNumCompare - 1,
                                          xml->getIntAttribute ("activeCompareSlot", 0));
        currentPresetName = xml->getStringAttribute ("currentPresetName", "Default");
for (int i = 0; i < rmkm::stomp::kNumSlots; ++i)
            slotPresetNames[static_cast<size_t> (i)] = xml->getStringAttribute ("slotPresetName" + juce::String (i), "Default");
        if (auto* apvtsXml = xml->getChildByName (paramsTag))
        {
            const auto vt = juce::ValueTree::fromXml (*apvtsXml);
            if (vt.isValid() && vt.hasType (apvts.state.getType()))
                apvts.replaceState (vt);
        }

        if (auto* slotsEl = xml->getChildByName ("CompareSlots"))
        {
            for (int c = 0; c < rmkm::stomp::kNumCompare; ++c)
            {
                if (auto* wrap = slotsEl->getChildByName ("Slot" + juce::String (c)))
                {
                    if (auto* inner = wrap->getChildByName (paramsTag))
                    {
                        const auto vt = juce::ValueTree::fromXml (*inner);
                        if (vt.isValid() && vt.hasType (apvts.state.getType()))
                            compareSlots[static_cast<size_t> (c)] = vt;
                    }
                }
            }
        }
    }
    else if (xml->hasTagName (paramsTag))
    {
        const auto vt = juce::ValueTree::fromXml (*xml);
        if (vt.isValid() && vt.hasType (apvts.state.getType()))
            apvts.replaceState (vt);
    }

    resetGlobalPeaks();
    for (int i = 0; i < rmkm::stomp::kNumSlots; ++i)
        resetSlotInPk (i);
}

juce::AudioProcessorEditor* StompProcessor::createEditor()
{
    return new StompEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new StompProcessor();
}

// Author: RMK Mykolaiv | Code assistance: Gemini | Inspired by Sonitus:wahwah | License: GPL-3.0-or-later
