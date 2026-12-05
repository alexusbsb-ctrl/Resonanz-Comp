#pragma once
#include <cmath>

// Physical model of an electro-optical gain cell (EL panel + LDR) feeding a
// tube make-up stage and an output transformer.
//  - EL panel: brightness follows drive with a thermal/phosphor lag.
//  - LDR: resistance falls fast with light but recovers slowly, with
//    "memory" (long exposure -> slower release), like a real CdS cell.
//  - Gain = voltage divider formed by series R and the LDR resistance.
class OptoCellModel
{
public:
    void prepare (double sampleRate);
    void reset();
    void setParams (float thresholdDb, float ratio, float attackMs, float releaseMs, float kneeDb);
    // Takes the detector level (linear, sidechain) and returns linear gain.
    float process (float detector) noexcept;
    float getGainReductionDb() const noexcept { return grDb; }

private:
    double fs = 44100.0;
    float thresh = -18.0f, ratio = 4.0f, knee = 6.0f;
    float attCoef = 0.0f, relCoef = 0.0f, panelCoef = 0.0f, memCoef = 0.0f;
    float panel = 0.0f;   // EL panel brightness
    float ldr = 0.0f;     // LDR conductance state (0..1)
    float memory = 0.0f;  // light history -> slows release
    float grDb = 0.0f;
    static float coef (double ms, double fs) { return (float) std::exp (-1.0 / (0.001 * ms * fs)); }
};

// Asymmetric triode-like stage + transformer core saturation (soft hysteresis).
struct TubeTransformerStage
{
    float drive = 0.0f, prevIn = 0.0f, hyst = 0.0f;
    float process (float x) noexcept
    {
        const float d = 1.0f + drive * 4.0f;
        float y = x * d;
        y = y >= 0.0f ? std::tanh (y) : std::tanh (y * 0.92f) / 0.92f * 0.97f;  // grid asymmetry
        const float dx = y - prevIn; prevIn = y;
        hyst += 0.02f * drive * (dx - hyst);                                   // core lag
        y = y - hyst * 0.3f;
        return y / std::tanh (d) ;                                            // level-compensate
    }
    void reset() { prevIn = hyst = 0.0f; }
};
