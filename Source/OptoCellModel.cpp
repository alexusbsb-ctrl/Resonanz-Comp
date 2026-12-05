#include "OptoCellModel.h"
#include <algorithm>

void OptoCellModel::prepare (double sr) { fs = sr; reset(); setParams (thresh, ratio, 10.0f, 150.0f, knee); }
void OptoCellModel::reset() { panel = ldr = memory = grDb = 0.0f; }

void OptoCellModel::setParams (float t, float r, float a, float rel, float k)
{
    thresh = t; ratio = std::max (1.0f, r); knee = std::max (0.0f, k);
    attCoef = coef (a, fs); relCoef = coef (rel, fs);
    panelCoef = coef (2.0, fs);      // phosphor lag
    memCoef = coef (3000.0, fs);     // CdS light memory
}

float OptoCellModel::process (float det) noexcept
{
    // EL panel lights up from the rectified signal with a short lag
    panel = panelCoef * panel + (1.0f - panelCoef) * det;
    const float lvlDb = 20.0f * std::log10 (panel + 1.0e-9f);

    // static curve with soft knee -> target light amount
    const float over = lvlDb - thresh;
    float target;
    if (2.0f * over < -knee) target = 0.0f;
    else if (2.0f * std::fabs (over) <= knee) target = (1.0f - 1.0f / ratio) * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee + 1e-6f);
    else target = (1.0f - 1.0f / ratio) * over;

    // LDR: fast resistance drop, slow memory-dependent recovery
    memory = memCoef * memory + (1.0f - memCoef) * std::min (1.0f, target / 12.0f);
    const float rc = target > ldr ? attCoef : relCoef + (1.0f - relCoef) * (0.6f * memory); // memory slows release
    const float c = std::clamp (rc, 0.0f, 0.999999f);
    ldr = c * ldr + (1.0f - c) * target;

    grDb = ldr;
    return std::pow (10.0f, -ldr / 20.0f);
}
