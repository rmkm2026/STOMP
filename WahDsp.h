#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace rmkm::wah
{
// =========================================================================
//  Constants & Parameter Contract (STOMP WAH v1.0.0)
// =========================================================================
static constexpr double kPi    = 3.14159265358979323846;
static constexpr double kTwoPi = 6.28318530717958647692;

static constexpr float kMinPos        = 0.0f;
static constexpr float kMaxPos        = 100.0f;
static constexpr float kDefPos        = 50.0f;

static constexpr float kMinTempoBpm   = 1.0f;
static constexpr float kMaxTempoBpm   = 300.0f;
static constexpr float kDefTempoBpm   = 120.0f;
static constexpr int   kNumSyncDivs   = 11;
static constexpr int   kDefSyncDiv    = 4; // 1/4

inline double syncDivToBeats (int divIdx) noexcept
{
    static constexpr double kBeats[kNumSyncDivs] = {
        4.0, 2.0, 3.0, 4.0 / 3.0, 1.0, 1.5, 2.0 / 3.0, 0.5, 0.75, 1.0 / 3.0, 0.25
    };
    const int i = (divIdx < 0) ? 0 : (divIdx >= kNumSyncDivs ? (kNumSyncDivs - 1) : divIdx);
    return kBeats[i];
}
static constexpr float kMinThrDb      = -60.0f;
static constexpr float kMaxThrDb      = 0.0f;
static constexpr float kDefThrDb      = -24.0f;

static constexpr float kMinAtkMs      = 10.0f;
static constexpr float kMaxAtkMs      = 1000.0f;
static constexpr float kDefAtkMs      = 40.0f;

static constexpr float kMinRelMs      = 10.0f;
static constexpr float kMaxRelMs      = 2000.0f;
static constexpr float kDefRelMs      = 250.0f;

static constexpr float kMinFreqHz     = 100.0f;
static constexpr float kMaxFreqHz     = 4000.0f;
static constexpr float kDefLowFreqHz  = 400.0f;
static constexpr float kDefHighFreqHz = 2200.0f;

static constexpr float kMinQ          = 1.0f;
static constexpr float kMaxQ          = 10.0f;
static constexpr float kDefLowQ       = 3.0f;
static constexpr float kDefHighQ      = 4.0f;

static constexpr float kMinGainDb     = -12.0f;
static constexpr float kMaxGainDb     = 6.0f;
static constexpr float kDefGainDb     = 0.0f;

static constexpr float kMinOutDb      = -24.0f;
static constexpr float kMaxOutDb      = 30.0f;
static constexpr float kDefOutDb      = 0.0f;

static constexpr float kMinMixPct     = 0.0f;
static constexpr float kMaxMixPct     = 100.0f;
static constexpr float kDefMixPct     = 100.0f;

static constexpr float kTrigHysteresisDb = 3.0f;
static constexpr float kMinInPkDb        = -100.0f;
static constexpr float kMaxInPkDb        = 24.0f;

static constexpr double kParamSmoothSec  = 0.007; // 7 ms one-pole (spec: 5..10 ms)
static constexpr double kModeGlideSec    = 0.003; // click-free mode switch offset decay
static constexpr double kDenormalFloor   = 1.0e-20;

namespace ids
{
    static constexpr const char* on       = "wah_on";
    static constexpr const char* mode     = "wah_mode";
    static constexpr const char* pos      = "wah_pos";
    static constexpr const char* tempo    = "wah_tempo";
static constexpr const char* sync     = "wah_sync";
    static constexpr const char* div      = "wah_div";
    static constexpr const char* thr      = "wah_thr";
    static constexpr const char* atk      = "wah_atk";
    static constexpr const char* rel      = "wah_rel";
    static constexpr const char* lowFreq  = "wah_low_freq";
    static constexpr const char* lowQ     = "wah_low_q";
    static constexpr const char* lowGain  = "wah_low_gain";
    static constexpr const char* highFreq = "wah_high_freq";
    static constexpr const char* highQ    = "wah_high_q";
    static constexpr const char* highGain = "wah_high_gain";
    static constexpr const char* out      = "wah_out";
    static constexpr const char* mix      = "wah_mix";
}

// =========================================================================
//  Math Helpers (aligned with MB5)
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

inline float sanitizeClamped (float v, float defVal, float lo, float hi) noexcept
{
    return std::isfinite (v) ? clampf (v, lo, hi) : defVal;
}

inline double flushDenormal (double v) noexcept
{
    return (std::abs (v) < kDenormalFloor) ? 0.0 : v;
}

inline double wrapUnitPhase (double phase) noexcept
{
    if (!std::isfinite (phase)) return 0.0;
    phase -= std::floor (phase);
    return (phase >= 1.0 || phase < 0.0) ? 0.0 : phase;
}

inline double onePoleAlpha (double sr, double tauSec) noexcept
{
    return 1.0 - std::exp (-1.0 / (std::max (8000.0, sr) * std::max (1.0e-5, tauSec)));
}

inline void stepSmooth (double& state, double target, double alpha) noexcept
{
    const double diff = target - state;
    if (std::abs (diff) < 1.0e-7)
        state = target;
    else
        state += alpha * diff;
}

// =========================================================================
//  Parameter Structs (15 parameters, direct value & atomic pointer binding)
// =========================================================================
enum class WahMode : int
{
    Man  = 0,
    Auto = 1,
    Trig = 2
};

struct WahParams
{
    bool    on       = true;
    WahMode mode     = WahMode::Man;
    float   pos      = kDefPos;
    float   tempoBpm = kDefTempoBpm;
bool    sync     = false;
    int     divIdx   = kDefSyncDiv;
    float   thrDb    = kDefThrDb;
    float   atkMs    = kDefAtkMs;
    float   relMs    = kDefRelMs;
    float   lowFreq  = kDefLowFreqHz;
    float   lowQ     = kDefLowQ;
    float   lowGain  = kDefGainDb;
    float   highFreq = kDefHighFreqHz;
    float   highQ    = kDefHighQ;
    float   highGain = kDefGainDb;
    float   outDb    = kDefOutDb;
    float   mixPct   = kDefMixPct;

    void sanitize() noexcept
    {
        if (mode != WahMode::Man && mode != WahMode::Auto && mode != WahMode::Trig)
            mode = WahMode::Man;

        pos      = sanitizeClamped (pos,      kDefPos,        kMinPos,      kMaxPos);
        tempoBpm = sanitizeClamped (tempoBpm, kDefTempoBpm,   kMinTempoBpm, kMaxTempoBpm);
        divIdx   = (divIdx < 0 || divIdx >= kNumSyncDivs) ? kDefSyncDiv : divIdx;
        thrDb    = sanitizeClamped (thrDb,    kDefThrDb,      kMinThrDb,    kMaxThrDb);
        atkMs    = sanitizeClamped (atkMs,    kDefAtkMs,      kMinAtkMs,    kMaxAtkMs);
        relMs    = sanitizeClamped (relMs,    kDefRelMs,      kMinRelMs,    kMaxRelMs);
        lowFreq  = sanitizeClamped (lowFreq,  kDefLowFreqHz,  kMinFreqHz,   kMaxFreqHz);
        lowQ     = sanitizeClamped (lowQ,     kDefLowQ,       kMinQ,        kMaxQ);
        lowGain  = sanitizeClamped (lowGain,  kDefGainDb,     kMinGainDb,   kMaxGainDb);
        highFreq = sanitizeClamped (highFreq, kDefHighFreqHz, kMinFreqHz,   kMaxFreqHz);
        highQ    = sanitizeClamped (highQ,    kDefHighQ,      kMinQ,        kMaxQ);
        highGain = sanitizeClamped (highGain, kDefGainDb,     kMinGainDb,   kMaxGainDb);
        outDb    = sanitizeClamped (outDb,    kDefOutDb,      kMinOutDb,    kMaxOutDb);
        mixPct   = sanitizeClamped (mixPct,   kDefMixPct,     kMinMixPct,   kMaxMixPct);
    }
};

struct WahParamPtrs
{
    const std::atomic<float>* on       = nullptr;
    const std::atomic<float>* mode     = nullptr;
    const std::atomic<float>* pos      = nullptr;
    const std::atomic<float>* tempo    = nullptr;
const std::atomic<float>* sync     = nullptr;
    const std::atomic<float>* div      = nullptr;
    const std::atomic<float>* thr      = nullptr;
    const std::atomic<float>* atk      = nullptr;
    const std::atomic<float>* rel      = nullptr;
    const std::atomic<float>* lowFreq  = nullptr;
    const std::atomic<float>* lowQ     = nullptr;
    const std::atomic<float>* lowGain  = nullptr;
    const std::atomic<float>* highFreq = nullptr;
    const std::atomic<float>* highQ    = nullptr;
    const std::atomic<float>* highGain = nullptr;
    const std::atomic<float>* out      = nullptr;
    const std::atomic<float>* mix      = nullptr;

    WahParams loadSafe() const noexcept
    {
        auto loadF = [] (const std::atomic<float>* ptr, float defVal) noexcept -> float
        {
            return ptr != nullptr ? ptr->load (std::memory_order_relaxed) : defVal;
        };

        WahParams p;
        p.on = (on != nullptr) ? (on->load (std::memory_order_relaxed) > 0.5f) : true;
        const float rawMode = loadF (mode, 0.0f);
        const int modeIdx = std::isfinite (rawMode)
            ? static_cast<int> (std::lround (clampf (rawMode, 0.0f, 2.0f)))
            : 0;
        p.mode     = static_cast<WahMode> (modeIdx);
        p.pos      = loadF (pos,      kDefPos);
        p.tempoBpm = loadF (tempo,    kDefTempoBpm);
        p.sync     = (sync != nullptr) ? (sync->load (std::memory_order_relaxed) > 0.5f) : false;
        const float rawDiv = loadF (div, static_cast<float> (kDefSyncDiv));
        p.divIdx   = std::isfinite (rawDiv)
            ? static_cast<int> (std::lround (clampf (rawDiv, 0.0f, static_cast<float> (kNumSyncDivs - 1))))
            : kDefSyncDiv;
        p.thrDb    = loadF (thr,      kDefThrDb);
        p.atkMs    = loadF (atk,      kDefAtkMs);
        p.relMs    = loadF (rel,      kDefRelMs);
        p.lowFreq  = loadF (lowFreq,  kDefLowFreqHz);
        p.lowQ     = loadF (lowQ,     kDefLowQ);
        p.lowGain  = loadF (lowGain,  kDefGainDb);
        p.highFreq = loadF (highFreq, kDefHighFreqHz);
        p.highQ    = loadF (highQ,    kDefHighQ);
        p.highGain = loadF (highGain, kDefGainDb);
        p.outDb    = loadF (out,      kDefOutDb);
        p.mixPct   = loadF (mix,      kDefMixPct);
        p.sanitize();
        return p;
    }
};

// =========================================================================
//  TPT / ZDF SVF Peaking (Bell) Filter (Cytomic / Simper topology)
// =========================================================================
struct SvfBellCoeffs
{
    double a1 = 1.0;
    double a2 = 0.0;
    double a3 = 0.0;
    double m1 = 0.0;

    void setPeaking (double sr, double fcHz, double q, double gainDb) noexcept
    {
        const double safeSr   = std::max (8000.0, sr);
        const double fc       = clampd (fcHz, 20.0, safeSr * 0.45);
        const double safeQ    = clampd (q, 0.5, 20.0);
        const double safeGain = clampd (gainDb, -24.0, 24.0);

        const double G = std::pow (10.0, safeGain * 0.05);
        const double g = std::tan (kPi * fc / safeSr);
        const double k = 1.0 / safeQ;

        a1 = 1.0 / (1.0 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
        m1 = k * G;
    }
};

struct SvfBellState
{
    double ic1eq = 0.0;
    double ic2eq = 0.0;

    void reset() noexcept
    {
        ic1eq = 0.0;
        ic2eq = 0.0;
    }

    inline double process (double v0, const SvfBellCoeffs& c) noexcept
    {
        const double v3 = v0 - ic2eq;
        const double v1 = c.a1 * ic1eq + c.a2 * v3;
        const double v2 = ic2eq + c.a2 * ic1eq + c.a3 * v3;
        ic1eq = flushDenormal (2.0 * v1 - ic1eq);
        ic2eq = flushDenormal (2.0 * v2 - ic2eq);
        return c.m1 * v1;
    }
};

// Exact bilinear magnitude response (dB) for WahModuleView curves & tests
inline double evalPeakMagDb (double testFreqHz, double sr, double fcHz, double q, double gainDb) noexcept
{
    const double safeSr   = std::max (8000.0, sr);
    const double f        = clampd (testFreqHz, 1.0, safeSr * 0.499);
    const double fc       = clampd (fcHz, 20.0, safeSr * 0.45);
    const double safeQ    = clampd (q, 0.5, 20.0);
    const double safeGain = clampd (gainDb, -24.0, 24.0);

    const double G   = std::pow (10.0, safeGain * 0.05);
    const double k   = 1.0 / safeQ;
    const double gc  = std::tan (kPi * fc / safeSr);
    const double u   = std::tan (kPi * f / safeSr) / gc;
    const double d   = 1.0 - u * u;
    const double ku  = k * u;
    const double num = (G * ku) * (G * ku);
    const double den = d * d + ku * ku;
    return (den > 0.0 && num > 0.0) ? (10.0 * std::log10 (num / den)) : -100.0;
}

// =========================================================================
//  WahDsp - True Stereo, 0-sample latency, allocation-free, lock-free
// =========================================================================
class WahDsp
{
public:
    WahDsp() noexcept = default;
    WahDsp (const WahDsp&) = delete;
    WahDsp& operator= (const WahDsp&) = delete;

    // Read-only telemetry for UI (outside APVTS)
    std::atomic<float> wahEnvPos { 0.0f };
    std::atomic<float> wahInPkDb { kMinInPkDb };

    void prepare (double sampleRate) noexcept
    {
        sr = (std::isfinite (sampleRate) && sampleRate >= 8000.0) ? sampleRate : 48000.0;
        maxSafeFc      = sr * 0.45;
        paramAlpha     = onePoleAlpha (sr, kParamSmoothSec);
        modeGlideCoeff = std::exp (-1.0 / (sr * kModeGlideSec));
        reset();
    }

    void reset() noexcept
    {
        svfL.reset();
        svfR.reset();
        lfoPhase           = 0.0;
        trigState          = TrigState::Idle;
        trigEnv            = 0.0;
        trigArmed          = true;
        posOffset          = 0.0;
        lastPos            = 0.0;
        lastMode           = WahMode::Man;
        lastFc             = -1.0;
        lastQ              = -1.0;
        lastGainDb         = -999.0;
        lastOutGainDb      = -999.0;
        outGainLin         = 1.0f;
        inPeakHoldLin      = 0.0f;
        needsSnap          = true;
        peakResetRequested.store (false, std::memory_order_release);
        wahEnvPos.store (0.0f, std::memory_order_relaxed);
        wahInPkDb.store (kMinInPkDb, std::memory_order_relaxed);
    }

    void resetInPk() noexcept
    {
        peakResetRequested.store (true, std::memory_order_release);
        wahInPkDb.store (kMinInPkDb, std::memory_order_relaxed);
    }

    float getEnvPos() const noexcept { return wahEnvPos.load (std::memory_order_relaxed); }
    float getInPkDb() const noexcept { return wahInPkDb.load (std::memory_order_relaxed); }

   void processBlock (float* chL, float* chR, int numSamples, const WahParamPtrs& ptrs,
                       bool hostValid = false, double hostBpm = 120.0,
                       bool hostPlaying = false, double hostPpq = 0.0) noexcept
    {
        processBlock (chL, chR, numSamples, ptrs.loadSafe(), hostValid, hostBpm, hostPlaying, hostPpq);
    }

    void processBlock (float* chL, float* chR, int numSamples, const WahParams& rawParams,
                       bool hostValid = false, double hostBpm = 120.0,
                       bool hostPlaying = false, double hostPpq = 0.0) noexcept
    {
        if (chL == nullptr || numSamples <= 0)
            return;

        if (peakResetRequested.exchange (false, std::memory_order_acq_rel))
            inPeakHoldLin = 0.0f;

        WahParams p = rawParams;
        p.sanitize();

        const double tgtLogLowFc  = std::log (static_cast<double> (p.lowFreq));
        const double tgtLogHighFc = std::log (static_cast<double> (p.highFreq));
        const double tgtLogLowQ   = std::log (static_cast<double> (p.lowQ));
        const double tgtLogHighQ  = std::log (static_cast<double> (p.highQ));
        const double tgtLowGain   = static_cast<double> (p.lowGain);
        const double tgtHighGain  = static_cast<double> (p.highGain);
        const double tgtPos       = static_cast<double> (p.pos) * 0.01;
        const double tgtOutDb     = static_cast<double> (p.outDb);
        const double tgtMix       = static_cast<double> (p.mixPct) * 0.01;
        const double tgtOn        = p.on ? 1.0 : 0.0;

        if (needsSnap)
        {
            smLogLowFc  = tgtLogLowFc;
            smLogHighFc = tgtLogHighFc;
            smLogLowQ   = tgtLogLowQ;
            smLogHighQ  = tgtLogHighQ;
            smLowGain   = tgtLowGain;
            smHighGain  = tgtHighGain;
            smPos       = tgtPos;
            smOutGainDb = tgtOutDb;
            smMix       = tgtMix;
            smOn        = tgtOn;
            posOffset   = 0.0;
            lastMode    = p.mode;

            if (p.mode == WahMode::Auto)
            {
                lfoPhase = wrapUnitPhase (tgtPos);
                lastPos  = 0.5 * (1.0 - std::cos (kTwoPi * lfoPhase));
            }
            else if (p.mode == WahMode::Trig)
            {
                trigState = TrigState::Idle;
                trigEnv   = 0.0;
                trigArmed = true;
                lastPos   = 0.0;
            }
            else
            {
                lastPos = tgtPos;
            }

            needsSnap = false;
        }
        else if (p.mode != lastMode)
        {
            const double prevPos = lastPos;
            double initialNewPos = smPos;

            if (p.mode == WahMode::Auto)
            {
                lfoPhase      = wrapUnitPhase (tgtPos);
                initialNewPos = 0.5 * (1.0 - std::cos (kTwoPi * lfoPhase));
            }
            else if (p.mode == WahMode::Trig)
            {
                trigState     = TrigState::Idle;
                trigEnv       = 0.0;
                trigArmed     = true;
                initialNewPos = 0.0;
            }

            posOffset = clampd (prevPos - initialNewPos, -1.0, 1.0);
            lastMode  = p.mode;
        }

        const double divBeats    = syncDivToBeats (p.divIdx);
        const bool   useHostBpm  = p.sync && hostValid && std::isfinite (hostBpm) && hostBpm >= 1.0;
        const double effBpm      = useHostBpm ? clampd (hostBpm, 1.0, 999.0) : static_cast<double> (p.tempoBpm);
        const double lfoPhaseInc = (p.sync ? ((effBpm / 60.0) / divBeats) : (effBpm / 60.0)) / sr;
        if (p.mode == WahMode::Auto && p.sync && hostValid && hostPlaying && std::isfinite (hostPpq))
        {
            const double targetPhase = wrapUnitPhase (hostPpq / divBeats);
            double dPhase = targetPhase - lfoPhase;
            if (dPhase > 0.5)  dPhase -= 1.0;
            if (dPhase < -0.5) dPhase += 1.0;
            if (std::abs (dPhase) > 0.01)
                lfoPhase = targetPhase;
        }
        const double trigAtkInc  = 1.0 / (sr * (static_cast<double> (p.atkMs) * 0.001));
        const double trigRelInc  = 1.0 / (sr * (static_cast<double> (p.relMs) * 0.001));
        const float  thrDb       = p.thrDb;
        const float  rearmDb     = thrDb - kTrigHysteresisDb;
        const bool   hasRight    = (chR != nullptr);

        for (int i = 0; i < numSamples; ++i)
        {
            float inL = chL[i];
            float inR = hasRight ? chR[i] : inL;
            if (!std::isfinite (inL)) inL = 0.0f;
            if (!std::isfinite (inR)) inR = 0.0f;

            // Smooth user parameters
            stepSmooth (smLogLowFc,  tgtLogLowFc,  paramAlpha);
            stepSmooth (smLogHighFc, tgtLogHighFc, paramAlpha);
            stepSmooth (smLogLowQ,   tgtLogLowQ,   paramAlpha);
            stepSmooth (smLogHighQ,  tgtLogHighQ,  paramAlpha);
            stepSmooth (smLowGain,   tgtLowGain,   paramAlpha);
            stepSmooth (smHighGain,  tgtHighGain,  paramAlpha);
            stepSmooth (smPos,       tgtPos,       paramAlpha);
            stepSmooth (smOutGainDb, tgtOutDb,     paramAlpha);
            stepSmooth (smMix,       tgtMix,       paramAlpha);
            stepSmooth (smOn,        tgtOn,        paramAlpha);

            // Common stereo detector & input peak hold (pre-output, pre-mix, pre-bypass)
            const float det = hasRight
                ? std::max (std::abs (inL), std::abs (inR))
                : std::abs (inL);
            if (det > inPeakHoldLin)
                inPeakHoldLin = det;

            // Compute mode morph position [0, 1]
            double rawPos = 0.0;
            switch (p.mode)
            {
                case WahMode::Man:
                    rawPos = smPos;
                    break;

                case WahMode::Auto:
                    rawPos = 0.5 * (1.0 - std::cos (kTwoPi * lfoPhase));
                    lfoPhase += lfoPhaseInc;
                    if (lfoPhase >= 1.0)
                        lfoPhase -= std::floor (lfoPhase);
                    break;

                case WahMode::Trig:
                {
                    const float detDb = linToDb (det);
                    if (trigArmed && detDb >= thrDb)
                    {
                        trigArmed = false;
                        trigState = TrigState::Attack;
                    }
                    else if (!trigArmed && detDb < rearmDb)
                    {
                        trigArmed = true;
                    }

                    if (trigState == TrigState::Attack)
                    {
                        trigEnv += trigAtkInc;
                        if (trigEnv >= 1.0)
                        {
                            trigEnv   = 1.0;
                            trigState = TrigState::Release;
                        }
                    }
                    else if (trigState == TrigState::Release)
                    {
                        trigEnv -= trigRelInc;
                        if (trigEnv <= 0.0)
                        {
                            trigEnv   = 0.0;
                            trigState = TrigState::Idle;
                        }
                    }

                    rawPos = trigEnv * smPos;
                    break;
                }
            }

            double pos = rawPos;
            if (posOffset != 0.0)
            {
                pos = clampd (rawPos + posOffset, 0.0, 1.0);
                posOffset *= modeGlideCoeff;
                if (std::abs (posOffset) < 1.0e-6)
                    posOffset = 0.0;
            }
            lastPos = pos;

            // Log morph for freq & Q, linear in dB for gain
            const double fc = clampd (
                std::exp (smLogLowFc + pos * (smLogHighFc - smLogLowFc)),
                20.0,
                maxSafeFc);
            const double q = clampd (
                std::exp (smLogLowQ + pos * (smLogHighQ - smLogLowQ)),
                static_cast<double> (kMinQ),
                static_cast<double> (kMaxQ));
            double gainDb = smLowGain + pos * (smHighGain - smLowGain);
            if (std::abs (gainDb) < 1.0e-6)
                gainDb = 0.0;

            updateCoeffsIfNeeded (fc, q, gainDb);
            updateOutGainIfNeeded (smOutGainDb);

            // True stereo SVF processing + wet-only OUTPUT gain
            const float wetL = static_cast<float> (svfL.process (static_cast<double> (inL), bellCoeffs)) * outGainLin;

            // Linear DRY/WET combined with click-free ON/OFF crossfade
            const float effMix = static_cast<float> (smMix * smOn);
            chL[i] = inL + (wetL - inL) * effMix;

            if (hasRight)
            {
                const float wetR = static_cast<float> (svfR.process (static_cast<double> (inR), bellCoeffs)) * outGainLin;
                chR[i] = inR + (wetR - inR) * effMix;
            }
        }

        wahEnvPos.store (static_cast<float> (lastPos), std::memory_order_relaxed);
        if (!peakResetRequested.load (std::memory_order_acquire))
            wahInPkDb.store (clampf (linToDb (inPeakHoldLin), kMinInPkDb, kMaxInPkDb), std::memory_order_relaxed);
    }

private:
    enum class TrigState : int
    {
        Idle    = 0,
        Attack  = 1,
        Release = 2
    };

    void updateCoeffsIfNeeded (double fc, double q, double gainDb) noexcept
    {
        if (std::abs (fc - lastFc) > 1.0e-4
            || std::abs (q - lastQ) > 1.0e-5
            || std::abs (gainDb - lastGainDb) > 1.0e-6)
        {
            lastFc     = fc;
            lastQ      = q;
            lastGainDb = gainDb;
            bellCoeffs.setPeaking (sr, fc, q, gainDb);
        }
    }

    void updateOutGainIfNeeded (double outDb) noexcept
    {
        if (std::abs (outDb - lastOutGainDb) > 1.0e-5)
        {
            lastOutGainDb = outDb;
           outGainLin    = (std::abs (outDb) < 1.0e-6) ? 1.0f : dbToLin (static_cast<float> (outDb));
        }
    }

    double sr             = 48000.0;
    double maxSafeFc      = 21600.0;
    double paramAlpha     = 0.003;
    double modeGlideCoeff = 0.993;

    SvfBellCoeffs bellCoeffs;
    SvfBellState  svfL;
    SvfBellState  svfR;

    double lastFc        = -1.0;
    double lastQ         = -1.0;
    double lastGainDb    = -999.0;
    double lastOutGainDb = -999.0;
    float  outGainLin    = 1.0f;

    // Smoothed parameter states
    double smLogLowFc  = 5.9914645;
    double smLogHighFc = 7.6962126;
    double smLogLowQ   = 1.0986123;
    double smLogHighQ  = 1.3862944;
    double smLowGain   = 0.0;
    double smHighGain  = 0.0;
    double smPos       = 0.5;
    double smOutGainDb = 0.0;
    double smMix       = 1.0;
    double smOn        = 1.0;

    // Mode states
    WahMode   lastMode   = WahMode::Man;
    double    lfoPhase   = 0.0;
    double    posOffset  = 0.0;
    double    lastPos    = 0.5;
    TrigState trigState  = TrigState::Idle;
    double    trigEnv    = 0.0;
    bool      trigArmed  = true;

    // Telemetry & init flags
    float             inPeakHoldLin = 0.0f;
    std::atomic<bool> peakResetRequested { false };
    bool              needsSnap = true;
};

} // namespace rmkm::wah

// Author: RMK Mykolaiv | Code assistance: Gemini | Inspired by Sonitus:wahwah | License: GPL-3.0-or-later
