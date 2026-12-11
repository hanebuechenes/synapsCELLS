#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include "core/patch_core.hpp"

namespace synaps::cells::dsp {

inline constexpr float TWO_PI = 6.28318530718f;
inline constexpr float PI     = 3.14159265359f;

inline float wrapPhase01(float p) noexcept {
    p -= std::floor(p);
    return (p >= 1.0f) ? (p - 1.0f) : p;
}

inline float fastTanh(float x) noexcept {
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

inline std::uint32_t xorshift32(std::uint32_t& state) noexcept {
    std::uint32_t x = (state != 0u) ? state : 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    state = x;
    return x;
}

inline float noiseWhite(std::uint32_t& rngState) noexcept {
    const float u01 = static_cast<float>(xorshift32(rngState)) * (1.0f / 4294967296.0f);
    return u01 * 2.0f - 1.0f;
}

// 2-Pol State-Variable-Filter (Cytomic / TPT SVF) fuer Lowpass & Bandpass
struct SvFilter2Pole {
    float ic1 = 0.0f;
    float ic2 = 0.0f;

    void reset() noexcept {
        ic1 = 0.0f;
        ic2 = 0.0f;
    }

    float processLowpass(float in, float cutoffHz, float res01, float sampleRate) noexcept {
        const float fc = std::clamp(cutoffHz, 20.0f, sampleRate * 0.45f);
        const float g  = std::tan(PI * fc / sampleRate);
        const float k  = 2.0f * (1.0f - std::clamp(res01, 0.0f, 0.95f));
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1;
        const float a3 = g * a2;

        const float v3 = in - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;

        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return v2;
    }

    float processBandpass(float in, float centerHz, float qFactor, float sampleRate) noexcept {
        const float fc = std::clamp(centerHz, 25.0f, sampleRate * 0.45f);
        const float q  = std::max(0.5f, qFactor);
        const float g  = std::tan(PI * fc / sampleRate);
        const float k  = 1.0f / q;
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1;

        const float v3 = in - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + g * a2 * v3;

        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return v1;
    }
};

struct CellDspContext {
    SvFilter2Pole filter {};
    std::uint32_t rng = 0x5A17C3D9u;
    float pitchEnv = 0.0f;
};

// 1. FmDrone: Carrier + Modulator mit verstimmbarem Ratio, Feedback & SVF-Lowpass
inline float stepFmDrone(Cell& c,
                         CellDspContext& ctx,
                         float freqHz,
                         float cutoffHz,
                         float fmIndex,
                         float ringAmt,
                         bool triggerNow,
                         float sampleRate) noexcept {
    SoundCellState& s = c.sound;
    if (triggerNow) {
        s.envValue = 1.0f;
    } else {
        s.envValue = std::max(0.22f, s.envValue - (0.75f / sampleRate));
    }

    const float ratio = 1.0f + std::round(s.driveOrFold * 4.0f) * 0.5f; // 1.0 .. 3.0
    const float modFreq = std::max(1.0f, freqHz * ratio);
    const float fb = std::clamp(s.resonance * 0.35f, 0.0f, 0.35f);

    const float modSample = std::sin(TWO_PI * s.phaseSecondary + fb * std::sin(TWO_PI * s.phaseSecondary));
    const float idx = std::max(0.15f, fmIndex + s.driveOrFold * 2.5f);
    const float instFreq = std::max(12.0f, freqHz + modSample * idx * freqHz * 0.4f);

    s.phasePrimary   = wrapPhase01(s.phasePrimary + instFreq / sampleRate);
    s.phaseSecondary = wrapPhase01(s.phaseSecondary + modFreq / sampleRate);

    float sig = std::sin(TWO_PI * s.phasePrimary);
    if (ringAmt > 0.0f) {
        sig = sig * (1.0f - ringAmt) + (sig * modSample) * ringAmt;
    }

    sig = ctx.filter.processLowpass(sig, cutoffHz, s.resonance, sampleRate);
    s.currentFreqHz = instFreq;
    s.currentCutoffHz = cutoffHz;
    s.rmsLevel = 0.995f * s.rmsLevel + 0.005f * std::abs(sig);
    return fastTanh(sig * s.gain * s.envValue);
}

// 2. WavefoldPad: Verstimmtes Dual-Signal durch zweistufiges Wavefolding + SVF-Lowpass
inline float stepWavefoldPad(Cell& c,
                             CellDspContext& ctx,
                             float freqHz,
                             float cutoffHz,
                             float ringAmt,
                             bool triggerNow,
                             float sampleRate) noexcept {
    SoundCellState& s = c.sound;
    if (triggerNow) {
        s.envValue = 1.0f;
    } else {
        s.envValue = std::max(0.28f, s.envValue - (0.55f / sampleRate));
    }

    const float detuneRatio = 1.0045f;
    s.phasePrimary   = wrapPhase01(s.phasePrimary + freqHz / sampleRate);
    s.phaseSecondary = wrapPhase01(s.phaseSecondary + (freqHz * detuneRatio) / sampleRate);

    const float triA = 1.0f - 4.0f * std::abs(s.phasePrimary - 0.5f);
    const float triB = 1.0f - 4.0f * std::abs(s.phaseSecondary - 0.5f);
    float mix = 0.5f * (triA + triB);

    if (ringAmt > 0.0f) {
        mix = mix * (1.0f - ringAmt) + (triA * triB) * ringAmt;
    }

    const float foldGain = 1.0f + s.driveOrFold * 5.0f;
    float folded = mix * foldGain;
    folded = std::sin(folded * 1.5707963f);
    folded = std::sin(folded * (1.0f + s.driveOrFold * 2.0f));

    const float out = ctx.filter.processLowpass(folded, cutoffHz, s.resonance * 0.85f, sampleRate);
    s.currentFreqHz = freqHz;
    s.currentCutoffHz = cutoffHz;
    s.rmsLevel = 0.995f * s.rmsLevel + 0.005f * std::abs(out);
    return fastTanh(out * s.gain * s.envValue);
}

// 3. NoiseResonator: Rauschen durch resonanten Bandpass-Resonator + Sub-Schwebung
inline float stepNoiseResonator(Cell& c,
                                CellDspContext& ctx,
                                float freqHz,
                                float cutoffHz,
                                float ringAmt,
                                bool triggerNow,
                                float sampleRate) noexcept {
    SoundCellState& s = c.sound;
    if (triggerNow) {
        s.envValue = 1.0f;
    } else {
        s.envValue = std::max(0.18f, s.envValue - (1.1f / sampleRate));
    }

    const float n = noiseWhite(ctx.rng);
    const float resFreq = std::clamp(cutoffHz * 0.5f + freqHz, 35.0f, sampleRate * 0.42f);
    const float q = 1.5f + s.resonance * 14.0f + s.driveOrFold * 6.0f;

    float res = ctx.filter.processBandpass(n, resFreq, q, sampleRate);
    const float qNorm = 1.0f / std::sqrt(q);
    res *= qNorm;

    s.phasePrimary = wrapPhase01(s.phasePrimary + freqHz / sampleRate);
    const float sub = std::sin(TWO_PI * s.phasePrimary) * 0.35f;

    float sig = res + sub * (1.0f - ringAmt * 0.5f);
    if (ringAmt > 0.0f) {
        sig *= (1.0f - ringAmt * 0.6f) + (0.5f + 0.5f * n) * (ringAmt * 0.6f);
    }

    s.currentFreqHz = freqHz;
    s.currentCutoffHz = resFreq;
    s.rmsLevel = 0.995f * s.rmsLevel + 0.005f * std::abs(sig);
    return fastTanh(sig * s.gain * s.envValue);
}

// 4. PercBurst: Pitch-Sweep + Noise-Transient + Decay-Body
inline float stepPercBurst(Cell& c,
                           CellDspContext& ctx,
                           float freqHz,
                           float cutoffHz,
                           bool triggerNow,
                           float sampleRate) noexcept {
    SoundCellState& s = c.sound;
    if (triggerNow) {
        s.envValue = 1.0f;
        ctx.pitchEnv = 1.0f;
    } else {
        const float ampDecay   = 2.5f + (1.0f - s.driveOrFold) * 10.0f;
        const float pitchDecay = 22.0f;
        s.envValue   = std::max(0.0f, s.envValue - (ampDecay / sampleRate));
        ctx.pitchEnv = std::max(0.0f, ctx.pitchEnv - (pitchDecay / sampleRate));
    }

    const float sweepHz = freqHz * (1.0f + ctx.pitchEnv * ctx.pitchEnv * 3.5f);
    s.phasePrimary = wrapPhase01(s.phasePrimary + sweepHz / sampleRate);

    const float body = std::sin(TWO_PI * s.phasePrimary);
    const float clickNoise = noiseWhite(ctx.rng) * (ctx.pitchEnv * ctx.pitchEnv) * (0.25f + s.resonance * 0.75f);
    const float raw = body * (0.7f + 0.3f * s.driveOrFold) + clickNoise;

    const float out = ctx.filter.processLowpass(raw, cutoffHz * (0.35f + 0.65f * s.envValue), s.resonance * 0.7f, sampleRate);
    s.currentFreqHz = sweepHz;
    s.currentCutoffHz = cutoffHz;
    s.rmsLevel = 0.992f * s.rmsLevel + 0.008f * std::abs(out);
    return fastTanh(out * s.gain * s.envValue);
}

inline float renderSoundCellSample(Cell& c,
                                   CellDspContext& ctx,
                                   float freqHz,
                                   float cutoffHz,
                                   float fmIndex,
                                   float ringAmt,
                                   bool triggerNow,
                                   float sampleRate) noexcept {
    switch (c.sound.engine) {
        case SoundEngineType::FmDrone:
            return stepFmDrone(c, ctx, freqHz, cutoffHz, fmIndex, ringAmt, triggerNow, sampleRate);
        case SoundEngineType::WavefoldPad:
            return stepWavefoldPad(c, ctx, freqHz, cutoffHz, ringAmt, triggerNow, sampleRate);
        case SoundEngineType::NoiseResonator:
            return stepNoiseResonator(c, ctx, freqHz, cutoffHz, ringAmt, triggerNow, sampleRate);
        case SoundEngineType::PercBurst:
            return stepPercBurst(c, ctx, freqHz, cutoffHz, triggerNow, sampleRate);
        default:
            return stepFmDrone(c, ctx, freqHz, cutoffHz, fmIndex, ringAmt, triggerNow, sampleRate);
    }
}

} // namespace synaps::cells::dsp
