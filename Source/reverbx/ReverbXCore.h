/*
    ReverbXCore.h - original stereo reverb engine (no external dependencies).

    Signal flow:
      pre-delay -> input diffusion (4 allpasses per channel) -> 8-line FDN
      (Hadamard mixing, modulated read taps, damping and low-shelf in the
      feedback path) -> shimmer feedback -> tone shaping (low cut / high cut)
      -> pulse, ducking, clean -> width -> dry/wet mix -> output gain.

    This file has no JUCE code, so it can be compiled and tested alone.
*/

#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace reverbx
{

inline float clampf (float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static constexpr int kNumLines = 8;

// ---------------------------------------------------------------- delay line
class DelayLine
{
public:
    void prepare (int maxLen)
    {
        length = std::max (maxLen, 8);
        data.assign ((size_t) length, 0.0f);
        pos = 0;
    }

    void clear()
    {
        std::fill (data.begin(), data.end(), 0.0f);
        pos = 0;
    }

    inline float readFrac (float delaySamples) const
    {
        float d = clampf (delaySamples, 1.0f, (float) (length - 2));
        const int i0 = (int) d;
        const float frac = d - (float) i0;
        int a = pos - i0;
        int b = a - 1;
        if (a < 0) a += length;
        if (b < 0) b += length;
        return data[(size_t) a] + frac * (data[(size_t) b] - data[(size_t) a]);
    }

    inline void write (float x)
    {
        if (std::fabs (x) < 1e-20f) x = 0.0f;
        data[(size_t) pos] = x;
        if (++pos >= length) pos = 0;
    }

    int getLength() const { return length; }

private:
    std::vector<float> data;
    int length = 0;
    int pos = 0;
};

// ---------------------------------------------------------------- one pole lp
class OnePole
{
public:
    void setCutoff (float cutoffHz, double sampleRate)
    {
        const float f = clampf (cutoffHz, 20.0f, (float) sampleRate * 0.49f);
        coef = std::exp (-2.0f * 3.14159265f * f / (float) sampleRate);
    }

    inline float process (float x)
    {
        if (std::fabs (x) < 1e-20f) x = 0.0f;
        z = x + coef * (z - x);
        if (std::fabs (z) < 1e-20f) z = 0.0f;
        return z;
    }

    void reset() { z = 0.0f; }

private:
    float z = 0.0f;
    float coef = 0.0f;
};

// ---------------------------------------------------------------- one pole hp
class HighPass
{
public:
    void setCutoff (float cutoffHz, double sampleRate) { lp.setCutoff (cutoffHz, sampleRate); }
    inline float process (float x) { return x - lp.process (x); }
    void reset() { lp.reset(); }

private:
    OnePole lp;
};

// ---------------------------------------------------------------- biquad (RBJ)
class Biquad
{
public:
    void reset() { z1 = z2 = 0.0f; }

    void setLowShelf (float freq, float gainDb, double sampleRate)
    {
        const float A = std::pow (10.0f, gainDb / 40.0f);
        const float w0 = 2.0f * 3.14159265f * clampf (freq, 20.0f, (float) sampleRate * 0.45f) / (float) sampleRate;
        const float cosw = std::cos (w0);
        const float sinw = std::sin (w0);
        const float alpha = sinw / 2.0f * std::sqrt ((A + 1.0f / A) * (1.0f / 0.7071f - 1.0f) + 2.0f);
        const float sqrtA = std::sqrt (A);
        const float b0 = A * ((A + 1.0f) - (A - 1.0f) * cosw + 2.0f * sqrtA * alpha);
        const float b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * cosw);
        const float b2 = A * ((A + 1.0f) - (A - 1.0f) * cosw - 2.0f * sqrtA * alpha);
        const float a0 = (A + 1.0f) + (A - 1.0f) * cosw + 2.0f * sqrtA * alpha;
        const float a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * cosw);
        const float a2 = (A + 1.0f) + (A - 1.0f) * cosw - 2.0f * sqrtA * alpha;
        norm (b0, b1, b2, a0, a1, a2);
    }

    void setHighShelf (float freq, float gainDb, double sampleRate)
    {
        const float A = std::pow (10.0f, gainDb / 40.0f);
        const float w0 = 2.0f * 3.14159265f * clampf (freq, 20.0f, (float) sampleRate * 0.45f) / (float) sampleRate;
        const float cosw = std::cos (w0);
        const float sinw = std::sin (w0);
        const float alpha = sinw / 2.0f * std::sqrt ((A + 1.0f / A) * (1.0f / 0.7071f - 1.0f) + 2.0f);
        const float sqrtA = std::sqrt (A);
        const float b0 = A * ((A + 1.0f) + (A - 1.0f) * cosw + 2.0f * sqrtA * alpha);
        const float b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cosw);
        const float b2 = A * ((A + 1.0f) + (A - 1.0f) * cosw - 2.0f * sqrtA * alpha);
        const float a0 = (A + 1.0f) - (A - 1.0f) * cosw + 2.0f * sqrtA * alpha;
        const float a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * cosw);
        const float a2 = (A + 1.0f) - (A - 1.0f) * cosw - 2.0f * sqrtA * alpha;
        norm (b0, b1, b2, a0, a1, a2);
    }

    void setPeak (float freq, float gainDb, float Q, double sampleRate)
    {
        const float A = std::pow (10.0f, gainDb / 40.0f);
        const float w0 = 2.0f * 3.14159265f * clampf (freq, 20.0f, (float) sampleRate * 0.45f) / (float) sampleRate;
        const float cosw = std::cos (w0);
        const float sinw = std::sin (w0);
        const float alpha = sinw / (2.0f * clampf (Q, 0.3f, 10.0f));
        const float b0 = 1.0f + alpha * A;
        const float b1 = -2.0f * cosw;
        const float b2 = 1.0f - alpha * A;
        const float a0 = 1.0f + alpha / A;
        const float a1 = -2.0f * cosw;
        const float a2 = 1.0f - alpha / A;
        norm (b0, b1, b2, a0, a1, a2);
    }

    void setBypass() { b0 = 1.0f; b1 = b2 = a1 = a2 = 0.0f; z1 = z2 = 0.0f; }

    inline float process (float x)
    {
        const float y = (b0 * x + z1);
        z1 = b1 * x + z2 - a1 * y;
        z2 = b2 * x - a2 * y;
        if (std::fabs (y) < 1e-20f) return 0.0f;
        return y;
    }

private:
    void norm (float nb0, float nb1, float nb2, float na0, float na1, float na2)
    {
        b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0;
        a1 = na1 / na0; a2 = na2 / na0;
    }

    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
    float a1 = 0.0f, a2 = 0.0f;
    float z1 = 0.0f, z2 = 0.0f;
};

// ---------------------------------------------------------------- allpass
class Allpass
{
public:
    void prepare (int len) { line.prepare (len); }

    void clear() { line.clear(); }

    void setGain (float g) { gain = clampf (g, 0.05f, 0.82f); }

    inline float process (float x, float delaySamples)
    {
        const float delayed = line.readFrac (delaySamples);
        const float v = x + gain * delayed;
        line.write (v);
        return delayed - gain * v;
    }

private:
    DelayLine line;
    float gain = 0.62f;
};

// ---------------------------------------------------------------- octave up
// Two crossfaded read heads that move twice as fast as the write head.
class OctaverUp
{
public:
    void prepare (double sampleRate)
    {
        const int need = (int) (0.30 * sampleRate) + 8;
        int n = 8;
        while (n < need) n <<= 1;
        size = n;
        mask = n - 1;
        buf.assign ((size_t) size, 0.0f);
        writePos = 0;
        grain = std::max (256.0f, 0.085f * (float) sampleRate);
        phase = 0.0f;
    }

    void clear()
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        phase = 0.0f;
    }

    inline float process (float x)
    {
        buf[(size_t) writePos] = x;

        float out = 0.0f;
        for (int k = 0; k < 2; ++k)
        {
            float f = phase + 0.5f * (float) k;
            if (f >= 1.0f) f -= 1.0f;

            const float delay = 1.0f + grain * (1.0f - f);
            float readPos = (float) writePos - delay;
            if (readPos < 0.0f) readPos += (float) size;

            const int i0 = (int) readPos;
            const float frac = readPos - (float) i0;
            const float s0 = buf[(size_t) (i0 & mask)];
            const float s1 = buf[(size_t) ((i0 + 1) & mask)];
            const float window = std::sin (3.14159265f * f);

            out += window * (s0 + frac * (s1 - s0));
        }

        const float step = 1.0f / grain;
        phase += step;
        if (phase >= 1.0f) phase -= 1.0f;

        if (++writePos >= size) writePos = 0;

        if (std::fabs (out) < 1e-20f) out = 0.0f;
        return out;
    }

private:
    std::vector<float> buf;
    int size = 8;
    int mask = 7;
    int writePos = 0;
    float grain = 4096.0f;
    float phase = 0.0f;
};

// ---------------------------------------------------------------- envelope
class EnvelopeFollower
{
public:
    void prepare (double sampleRate) { setTimes (sampleRate, 4.0f, 160.0f); }

    void setTimes (double sampleRate, float attackMs, float releaseMs)
    {
        attack = std::exp (-1.0f / (0.001f * attackMs * (float) sampleRate));
        release = std::exp (-1.0f / (0.001f * releaseMs * (float) sampleRate));
    }

    inline float process (float x)
    {
        const float rect = std::fabs (x);
        const float c = rect > env ? attack : release;
        env = rect + c * (env - rect);
        if (std::fabs (env) < 1e-20f) env = 0.0f;
        return env;
    }

    void reset() { env = 0.0f; }

private:
    float env = 0.0f;
    float attack = 0.0f;
    float release = 0.0f;
};

// ---------------------------------------------------------------- parameters
struct Params
{
    int mode = 0;              // 0 ROOM, 1 PLATE 1, 2 PLATE 2, 3 HALL, 4 SHIMMER
    float size = 0.7f;         // 0..1
    float decay = 9.0f;        // seconds (RT60), up to 60
    float predelayMs = 28.0f;
    float diffusion = 0.7f;    // 0..1
    float damp = 0.35f;        // 0..1
    float lowCutHz = 80.0f;
    float highCutHz = 9000.0f;
    float modRateHz = 0.8f;    // 0.02..6
    float modDepth = 0.32f;    // 0..1
    float width = 1.0f;        // 0..2
    float shimmer = 0.0f;      // 0..1
    float pulse = 0.0f;        // 0..1 (sidechain pump)
    float pulseHz = 1.0f;
    float air = 0.35f;         // 0..1 high-frequency air shelf
    // sidechain advanced
    float scAttack = 10.0f;    // ms
    float scRelease = 200.0f;  // ms
    float scThreshold = 0.0f;  // 0..1 input level threshold
    float scRatio = 4.0f;      // compression ratio
    // dry / wet / drive
    float dryGain = 1.0f;      // 0..2
    float wetGain = 1.0f;      // 0..2
    float drive = 0.0f;        // 0..1 saturation
    // wet EQ (FabFilter-style)
    float eqLowFreq = 200.0f;  // Hz
    float eqLowGain = 0.0f;    // dB
    float eqMid1Freq = 800.0f;
    float eqMid1Gain = 0.0f;
    float eqMid1Q = 1.0f;
    float eqMid2Freq = 3000.0f;
    float eqMid2Gain = 0.0f;
    float eqMid2Q = 1.0f;
    float eqHighFreq = 8000.0f;
    float eqHighGain = 0.0f;
    float ducking = 0.0f;      // 0..1
    float clean = 0.0f;        // 0..1 tail control
    float mix = 0.5f;          // 0..1
    float output = 0.0f;       // dB
};

// ---------------------------------------------------------------- engine
class Engine
{
public:
    void prepare (double sampleRate, int maxBlockSize)
    {
        fs = sampleRate;
        blockSize = std::max (maxBlockSize, 1);

        preDelay[0].prepare ((int) (0.5 * sampleRate));
        preDelay[1].prepare ((int) (0.5 * sampleRate));

        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 4; ++i)
                diffuser[c][i].prepare (2048);

        for (int i = 0; i < kNumLines; ++i)
        {
            lines[i].prepare ((int) (0.60 * sampleRate));
            dampers[i].reset();
            shelfs[i].reset();
            lineLength[i] = baseLength[i] * (float) (sampleRate / 44100.0);
        }

        shimmerUnit.prepare (sampleRate);
        envFollower.prepare (sampleRate);
        lowCutFilter[0].reset();
        lowCutFilter[1].reset();
        highCutFilter[0].reset();
        highCutFilter[1].reset();
        airLp[0].setCutoff (5200.0f, sampleRate);
        airLp[1].setCutoff (5200.0f, sampleRate);
        airLp[0].reset();
        airLp[1].reset();
        for (int c = 0; c < 2; ++c) { eqLow[c].reset(); eqMid1[c].reset(); eqMid2[c].reset(); eqHigh[c].reset(); }

        smoothedMix = 0.0f;
        smoothedOut = 1.0f;
        reset();
    }

    void reset()
    {
        for (int c = 0; c < 2; ++c)
        {
            preDelay[c].clear();
            for (int i = 0; i < 4; ++i) diffuser[c][i].clear();
            lowCutFilter[c].reset();
            highCutFilter[c].reset();
            airLp[c].reset();
            eqLow[c].reset(); eqMid1[c].reset(); eqMid2[c].reset(); eqHigh[c].reset();
        }

        for (int i = 0; i < kNumLines; ++i)
        {
            lines[i].clear();
            dampers[i].reset();
            shelfs[i].reset();
            lfoPhase[i] = (float) i / (float) kNumLines;
        }

        shimmerUnit.clear();
        envFollower.reset();
        pulsePhase = 0.0f;
        dcX[0] = dcX[1] = 0.0f;
        dcY[0] = dcY[1] = 0.0f;
        smoothedMix = 0.0f;
        smoothedOut = 1.0f;
    }

    float getGainReduction() const { return gainReduction.load(); }

    void process (float* left, float* right, int numSamples, const Params& pIn)
    {
        Params p = pIn;

        // -------- mode character
        float modeSize = 1.0f, modeDamp = 1.0f, modePredelay = 0.0f, modeDiffusion = 1.0f;
        float modeShimmer = 0.0f, modeDecay = 1.0f, modeDepth = 1.0f;

        switch (p.mode)
        {
            case 0:  // ROOM
                modeSize = 0.62f; modeDamp = 1.35f; modeDiffusion = 0.9f; modeDecay = 0.55f;
                modeDepth = 0.6f;
                break;
            case 1:  // PLATE 1
                modeSize = 0.80f; modeDamp = 0.95f; modePredelay = 6.0f; modeDecay = 0.8f;
                break;
            case 2:  // PLATE 2
                modeSize = 0.95f; modeDamp = 0.75f; modePredelay = 14.0f; modeDiffusion = 1.1f;
                modeDecay = 1.0f;
                break;
            case 3:  // HALL (cinematic)
                modeSize = 1.45f; modeDamp = 0.45f; modePredelay = 32.0f; modeDiffusion = 1.2f;
                modeDecay = 1.35f; modeDepth = 1.3f;
                break;
            case 4:  // SHIMMER
                modeSize = 1.2f; modeDamp = 0.4f; modePredelay = 24.0f;
                modeShimmer = 0.5f; modeDecay = 1.35f; modeDepth = 1.4f;
                break;
            default:
                break;
        }

        const float sizeScale = clampf (0.30f + 1.25f * p.size, 0.2f, 1.6f) * modeSize;
        const float rt60 = clampf (p.decay * modeDecay, 0.15f, 60.0f);

        // -------- tone shaping coefficients
        const float lowCut = std::max (20.0f, p.lowCutHz);
        const float highCut = clampf (p.highCutHz, 800.0f, (float) fs * 0.45f);
        for (int c = 0; c < 2; ++c)
        {
            lowCutFilter[c].setCutoff (lowCut, fs);
            highCutFilter[c].setCutoff (highCut, fs);
        }

        // wet EQ coefficients
        for (int c = 0; c < 2; ++c)
        {
            eqLow[c].setLowShelf (p.eqLowFreq, p.eqLowGain, fs);
            eqMid1[c].setPeak (p.eqMid1Freq, p.eqMid1Gain, p.eqMid1Q, fs);
            eqMid2[c].setPeak (p.eqMid2Freq, p.eqMid2Gain, p.eqMid2Q, fs);
            eqHigh[c].setHighShelf (p.eqHighFreq, p.eqHighGain, fs);
        }

        // damping: how much high frequency the feedback path loses
        const float dampCut = clampf (18000.0f * std::pow (0.10f, p.damp * modeDamp), 700.0f, (float) fs * 0.45f);
        for (int i = 0; i < kNumLines; ++i)
            dampers[i].setCutoff (dampCut, fs);

        // -------- pre-delay
        const float preSamples = clampf ((p.predelayMs + modePredelay) * 0.001f * (float) fs,
                                         1.0f, 0.48f * (float) fs);

        // -------- diffusion
        const float allpassGain = 0.28f + 0.50f * clampf (p.diffusion, 0.0f, 1.0f);
        float diffLen[2][4];
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 4; ++i)
            {
                diffuser[c][i].setGain (allpassGain);
                diffLen[c][i] = clampf (diffBase[c][i] * sizeScale * modeDiffusion * (float) (fs / 44100.0),
                                        2.0f, 2000.0f);
            }

        // -------- feedback gains from RT60
        float lineLen[kNumLines];
        float feedback[kNumLines];
        for (int i = 0; i < kNumLines; ++i)
        {
            lineLen[i] = clampf (lineLength[i] * sizeScale, 8.0f, (float) lines[i].getLength() - 4.0f);
            feedback[i] = clampf (std::pow (10.0f, -3.0f * lineLen[i] / (rt60 * (float) fs)), 0.0f, 0.995f);
        }

        // -------- modulation: moving read taps break up the metallic ring
        const float modSamples = clampf (p.modDepth, 0.0f, 1.0f) * modeDepth * 0.0016f * (float) fs;
        const float modIncrement = clampf (p.modRateHz, 0.02f, 6.0f) / (float) fs;

        // -------- smoothing values
        const float mixTarget = clampf (p.mix, 0.0f, 1.0f);
        const float outTarget = std::pow (10.0f, clampf (p.output, -24.0f, 24.0f) / 20.0f);
        const float shimmerAmt = clampf (p.shimmer + modeShimmer, 0.0f, 1.0f) * 0.75f;
        const float pulseDepth = clampf (p.pulse, 0.0f, 1.0f) * 0.85f;
        const float duckDepth = clampf (p.ducking, 0.0f, 1.0f);
        const float cleanAmt = clampf (p.clean, 0.0f, 1.0f);
        const float pulseInc = clampf (p.pulseHz, 0.02f, 20.0f) / (float) fs;
        const float width = clampf (p.width, 0.0f, 2.0f) * 0.5f;

        // configure envelope follower once per block (not per sample)
        envFollower.setTimes (fs, p.scAttack, p.scRelease);

        float lastDuckGain = 1.0f;
        for (int n = 0; n < numSamples; ++n)
        {
            const float dryL = left[n];
            const float dryR = right[n];

            // envelope of the dry signal drives ducking and clean
            const float env = envFollower.process (0.5f * (dryL + dryR));
            const float envNorm = clampf (env * 4.0f, 0.0f, 1.0f);

        const float dynamicDecayMul = 1.0f - 0.35f * cleanAmt * (1.0f - envNorm);

            // -------- pre-delay
            preDelay[0].write (dryL);
            preDelay[1].write (dryR);
            float inL = preDelay[0].readFrac (preSamples);
            float inR = preDelay[1].readFrac (preSamples);

            // -------- diffusion
            for (int i = 0; i < 4; ++i)
            {
                inL = diffuser[0][i].process (inL, diffLen[0][i]);
                inR = diffuser[1][i].process (inR, diffLen[1][i]);
            }

            // -------- FDN read
            float v[kNumLines];
            for (int i = 0; i < kNumLines; ++i)
            {
                lfoPhase[i] += modIncrement * (1.0f + 0.07f * (float) i);
                if (lfoPhase[i] >= 1.0f) lfoPhase[i] -= 1.0f;

                const float mod = modSamples * std::sin (6.2831853f * lfoPhase[i]);
                v[i] = lines[i].readFrac (lineLen[i] + mod);
                v[i] = dampers[i].process (v[i]);
                if (std::fabs (v[i]) < 1e-20f) v[i] = 0.0f;
            }

            // -------- FDN write with Hadamard mixing
            float injected[kNumLines];
            for (int i = 0; i < kNumLines; ++i)
                injected[i] = v[i] * feedback[i] * dynamicDecayMul;

            hadamard8 (injected);

            for (int i = 0; i < kNumLines; ++i)
                if (std::fabs (injected[i]) < 1e-20f) injected[i] = 0.0f;

            // shimmer: pitch-shift the tail one octave up and feed it back
            const float tailMono = 0.125f * (injected[0] + injected[1] + injected[2] + injected[3]
                                             + injected[4] + injected[5] + injected[6] + injected[7]);
            // Gate shimmer hard to input level: no dissonant octave-up when silent.
            const float shimmerGate = (envNorm > 0.01f) ? envNorm : 0.0f;
            const float shimmerSignal = shimmerUnit.process (tailMono) * shimmerAmt * shimmerGate * (0.3f + 0.7f * shimmerGate);

            for (int i = 0; i < kNumLines; ++i)
            {
                const float source = (i % 2 == 0) ? inL : inR;
                float w = injected[i] + 0.35f * source + shimmerSignal * (i == 0 || i == 1 ? 1.0f : 0.35f);
                // soft saturation in feedback path to prevent harsh peaks
                w = std::tanh (w * 0.5f) * 2.0f;
                lines[i].write (clampf (w, -8.0f, 8.0f));
            }

            // -------- stereo tail
            float wetL = 0.5f * (v[0] + v[2] + v[4] + v[6]);
            float wetR = 0.5f * (v[1] + v[3] + v[5] + v[7]);

            // -------- tone
            wetL = highCutFilter[0].process (lowCutFilter[0].process (wetL));
            wetR = highCutFilter[1].process (lowCutFilter[1].process (wetR));

            // -------- DC blocker on wet tail (prevents low-frequency buildup / harshness)
            {
                const float r = 0.995f;
                const float yL = wetL - dcX[0] + r * dcY[0];
                const float yR = wetR - dcX[1] + r * dcY[1];
                dcX[0] = wetL; dcY[0] = yL;
                dcX[1] = wetR; dcY[1] = yR;
                wetL = yL;
                wetR = yR;
            }

            // -------- air shelf (boosts high frequencies for "air")
            {
                const float airAmt = clampf (p.air, 0.0f, 1.0f);
                if (airAmt > 0.0001f)
                {
                    const float lpL = airLp[0].process (wetL);
                    const float lpR = airLp[1].process (wetR);
                    wetL = wetL + airAmt * 3.4f * (wetL - lpL);
                    wetR = wetR + airAmt * 3.4f * (wetR - lpR);
                }
            }

            // -------- wet EQ (FabFilter-style bands)
            wetL = eqLow[0].process (wetL);
            wetL = eqMid1[0].process (wetL);
            wetL = eqMid2[0].process (wetL);
            wetL = eqHigh[0].process (wetL);
            wetR = eqLow[1].process (wetR);
            wetR = eqMid1[1].process (wetR);
            wetR = eqMid2[1].process (wetR);
            wetR = eqHigh[1].process (wetR);

            // -------- pulse
            float pulseGain = 1.0f;
            if (pulseDepth > 0.0001f)
            {
                const float lfo = 0.5f + 0.5f * std::cos (6.2831853f * pulsePhase);
                pulseGain = 1.0f - pulseDepth * lfo;
                pulsePhase += pulseInc;
                if (pulsePhase >= 1.0f) pulsePhase -= 1.0f;
            }

            // -------- ducking and clean
            const float scExcess = clampf ((envNorm - clampf (p.scThreshold, 0.0f, 1.0f)) * clampf (p.scRatio, 1.0f, 20.0f), 0.0f, 1.0f);
            const float duckGain = 1.0f - duckDepth * (0.5f * envNorm + 0.5f * scExcess);
            const float cleanGain = 1.0f - 0.45f * cleanAmt * envNorm;

            wetL *= pulseGain * duckGain * cleanGain;
            wetR *= pulseGain * duckGain * cleanGain;
            lastDuckGain = duckGain;

            // -------- width (mid / side)
            const float mid = 0.5f * (wetL + wetR);
            const float side = 0.5f * (wetL - wetR);
            wetL = mid + width * side;
            wetR = mid - width * side;

            // -------- smoothing
            smoothedMix += 0.0015f * (mixTarget - smoothedMix);
            smoothedOut += 0.0015f * (outTarget - smoothedOut);

            const float m = smoothedMix;
            const float g = smoothedOut;
            float wL = wetL, wR = wetR;
            const float drv = clampf (p.drive, 0.0f, 1.0f);
            if (drv > 0.001f)
            {
                const float dg = 1.0f + drv * 3.0f;
                wL = std::tanh (wL * dg) * (1.0f + drv * 0.2f);
                wR = std::tanh (wR * dg) * (1.0f + drv * 0.2f);
            }
            const float dryG = clampf (p.dryGain, 0.0f, 2.0f);
            const float wetG = clampf (p.wetGain, 0.0f, 2.0f);
            left[n] = (dryL * dryG * (1.0f - m) + wL * wetG * m) * g;
            right[n] = (dryR * dryG * (1.0f - m) + wR * wetG * m) * g;
            // soft clip output
            left[n] = std::tanh (left[n]);
            right[n] = std::tanh (right[n]);
        }
        gainReduction.store (lastDuckGain);
    }

private:
    static void hadamard8 (float* v)
    {
        for (int step = 1; step < 8; step <<= 1)
        {
            for (int i = 0; i < 8; i += step << 1)
            {
                for (int j = 0; j < step; ++j)
                {
                    const float a = v[i + j];
                    const float b = v[i + j + step];
                    v[i + j] = a + b;
                    v[i + j + step] = a - b;
                }
            }
        }

        const float s = 0.35355339f;   // 1 / sqrt(8)
        for (int i = 0; i < 8; ++i) v[i] *= s;
    }

    static constexpr float baseLength[kNumLines] = { 1131.0f, 1279.0f, 1439.0f, 1597.0f,
                                                     1741.0f, 1877.0f, 2011.0f, 2153.0f };

    static constexpr float diffBase[2][4] = { { 142.0f, 379.0f, 107.0f, 277.0f },
                                              { 149.0f, 383.0f, 113.0f, 283.0f } };

    double fs = 44100.0;
    int blockSize = 512;

    DelayLine preDelay[2];
    Allpass diffuser[2][4];
    DelayLine lines[kNumLines];
    OnePole dampers[kNumLines];
    OnePole shelfs[kNumLines];
    float lineLength[kNumLines] {};
    float lfoPhase[kNumLines] {};

    OctaverUp shimmerUnit;
    EnvelopeFollower envFollower;
    HighPass lowCutFilter[2];
    OnePole highCutFilter[2];
    OnePole airLp[2];
    Biquad eqLow[2], eqMid1[2], eqMid2[2], eqHigh[2];

            float pulsePhase = 0.0f;
        float dcX[2] = { 0.0f, 0.0f };
        float dcY[2] = { 0.0f, 0.0f };
        std::atomic<float> gainReduction { 1.0f };
    float smoothedMix = 0.0f;
    float smoothedOut = 1.0f;
};

} // namespace reverbx
