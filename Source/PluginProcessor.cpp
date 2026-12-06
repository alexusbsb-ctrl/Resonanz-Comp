#include "PluginProcessor.h"
#include "PluginEditor.h"

ResonanzCompProcessor::ResonanzCompProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout()) {}

juce::AudioProcessorValueTreeState::ParameterLayout ResonanzCompProcessor::createLayout()
{
    using P = juce::AudioParameterFloat; using R = juce::NormalisableRange<float>;
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<P> (juce::ParameterID { "threshold", 1 }, "Threshold", R (-60.f, 0.f, 0.1f), -18.f));
    l.add (std::make_unique<P> (juce::ParameterID { "ratio", 1 }, "Ratio", R (1.f, 20.f, 0.01f, 0.4f), 4.f));
    l.add (std::make_unique<P> (juce::ParameterID { "attack", 1 }, "Attack", R (0.1f, 200.f, 0.01f, 0.35f), 10.f));
    l.add (std::make_unique<P> (juce::ParameterID { "release", 1 }, "Release", R (10.f, 2000.f, 0.1f, 0.35f), 150.f));
    l.add (std::make_unique<P> (juce::ParameterID { "knee", 1 }, "Knee", R (0.f, 24.f, 0.1f), 6.f));
    l.add (std::make_unique<P> (juce::ParameterID { "drive", 1 }, "Tube Drive", R (0.f, 1.f, 0.001f), 0.2f));
    l.add (std::make_unique<P> (juce::ParameterID { "makeup", 1 }, "Makeup", R (0.f, 24.f, 0.1f), 0.f));
    l.add (std::make_unique<P> (juce::ParameterID { "mix", 1 }, "Mix", R (0.f, 100.f, 0.1f), 100.f));
    l.add (std::make_unique<P> (juce::ParameterID { "ceiling", 1 }, "Ceiling", R (-12.f, 0.f, 0.1f), -0.3f));
    l.add (std::make_unique<P> (juce::ParameterID { "output", 1 }, "Output", R (-24.f, 12.f, 0.1f), 0.f));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "safety", 1 }, "Safety", juce::StringArray { "Limiter", "Clipper" }, 0));
    return l;
}

void ResonanzCompProcessor::prepareToPlay (double sr, int)
{
    cell.prepare (sr);
    for (auto& s : stage) s.reset();
    for (auto* v : { &makeup, &mix, &outGain }) v->reset (sr, 0.03);
    hpCoef = (float) std::exp (-2.0 * juce::MathConstants<double>::pi * 60.0 / sr); // sidechain HPF
    hpState[0] = hpState[1] = 0.0f;
}

bool ResonanzCompProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto& o = l.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()) && o == l.getMainInputChannelSet();
}

static inline float sanitize (float x) noexcept
{
    if (! std::isfinite (x)) return 0.0f;           // NaN / Inf
    if (std::fabs (x) < 1.0e-20f) return 0.0f;      // denormal flush
    return x;
}

void ResonanzCompProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int nCh = juce::jmin (2, buf.getNumChannels()), n = buf.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < buf.getNumChannels(); ++c) buf.clear (c, 0, n);

    auto p = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    cell.setParams (p ("threshold"), p ("ratio"), p ("attack"), p ("release"), p ("knee"));
    const float drive = p ("drive");
    for (auto& s : stage) s.drive = drive;
    makeup.setTargetValue (juce::Decibels::decibelsToGain (p ("makeup")));
    mix.setTargetValue (p ("mix") * 0.01f);
    outGain.setTargetValue (juce::Decibels::decibelsToGain (p ("output")));
    const float ceiling = juce::Decibels::decibelsToGain (p ("ceiling"));
    const bool clipper = p ("safety") > 0.5f;

    float maxGr = 0.0f, peak = 0.0f, clipped = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        float in[2] { buf.getSample (0, i), nCh > 1 ? buf.getSample (1, i) : buf.getSample (0, i) };
        for (auto& x : in) x = sanitize (x);   // protect model state from bad input

        float det = 0.0f;
        for (int c = 0; c < 2; ++c) { const float h = in[c] - hpState[c]; hpState[c] = sanitize (hpCoef * hpState[c] + (1 - hpCoef) * in[c]); det = juce::jmax (det, std::fabs (h)); }
        const float g = cell.process (det);
        maxGr = juce::jmax (maxGr, cell.getGainReductionDb());

        const float mk = makeup.getNextValue(), mx = mix.getNextValue(), og = outGain.getNextValue();
        for (int c = 0; c < nCh; ++c)
        {
            float wet = stage[c].process (in[c] * g) * mk;
            float y = (wet * mx + in[c] * (1.0f - mx)) * og;

            // Safety stage: soft limiter or hard clipper at the ceiling
            if (clipper) { if (std::fabs (y) > ceiling) { y = std::copysign (ceiling, y); clipped = 1.0f; } }
            else if (std::fabs (y) > ceiling * 0.8f)
            {
                const float k = ceiling * 0.8f, r = ceiling - k;
                y = std::copysign (k + r * std::tanh ((std::fabs (y) - k) / r), y);
                clipped = 1.0f;
            }
            y = juce::jlimit (-ceiling, ceiling, sanitize (y));   // final NaN/denormal guard
            buf.setSample (c, i, y);
            peak = juce::jmax (peak, std::fabs (y));
        }
    }
    grMeter.store (maxGr); outMeter.store (peak); clipMeter.store (clipped);
}

// ---------------- Presets ----------------
namespace
{
    struct Preset { const char* name; float threshold, ratio, attack, release, knee, drive, makeup, mix, ceiling, output; int safety; };
    //                name          thr    ratio  att    rel    knee  drive  mkup  mix    ceil   out  safety
    const Preset presets[] = {
        { "Default (Flat)", 0.0f,  1.0f, 10.0f, 150.0f, 0.0f, 0.00f, 0.0f, 100.0f, -0.3f, 0.0f, 0 },
        { "Voz",          -20.0f,  3.5f,  8.0f, 120.0f, 8.0f, 0.25f, 5.0f, 100.0f, -0.5f, 0.0f, 0 },
        { "Violao",       -18.0f,  2.5f, 15.0f, 180.0f,10.0f, 0.15f, 3.0f,  90.0f, -0.5f, 0.0f, 0 },
        { "Guitarra",     -22.0f,  4.0f,  5.0f, 100.0f, 6.0f, 0.40f, 5.0f, 100.0f, -0.5f, 0.0f, 0 },
        { "Baixo",        -20.0f,  5.0f, 20.0f, 200.0f, 6.0f, 0.35f, 6.0f, 100.0f, -0.5f, 0.0f, 0 },
        { "Bateria",      -24.0f,  6.0f,  3.0f,  80.0f, 4.0f, 0.30f, 6.0f,  60.0f, -0.3f, 0.0f, 1 },
        { "Sopros",       -18.0f,  3.0f, 12.0f, 160.0f, 9.0f, 0.20f, 3.5f, 100.0f, -0.5f, 0.0f, 0 },
        { "Violinos",     -16.0f,  2.0f, 25.0f, 300.0f,12.0f, 0.10f, 2.5f,  85.0f, -0.5f, 0.0f, 0 },
        { "Percussao",    -22.0f,  5.0f,  2.0f,  70.0f, 4.0f, 0.25f, 5.0f,  70.0f, -0.3f, 0.0f, 1 },
        { "Sanfona",      -18.0f,  3.0f, 15.0f, 200.0f,10.0f, 0.15f, 3.0f, 100.0f, -0.5f, 0.0f, 0 },
        { "Teclado",      -18.0f,  2.5f, 12.0f, 180.0f,10.0f, 0.15f, 3.0f,  90.0f, -0.5f, 0.0f, 0 },
    };
    constexpr int numPresets = (int) (sizeof (presets) / sizeof (presets[0]));
}

int ResonanzCompProcessor::getNumPrograms() { return numPresets; }
const juce::String ResonanzCompProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, numPresets) ? juce::String (presets[i].name) : juce::String();
}

void ResonanzCompProcessor::setCurrentProgram (int i)
{
    if (! juce::isPositiveAndBelow (i, numPresets)) return;
    currentProgram = i;
    const auto& pr = presets[i];
    auto set = [this] (const char* id, float v)
    {
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    };
    set ("threshold", pr.threshold); set ("ratio", pr.ratio); set ("attack", pr.attack);
    set ("release", pr.release);     set ("knee", pr.knee);   set ("drive", pr.drive);
    set ("makeup", pr.makeup);       set ("mix", pr.mix);     set ("ceiling", pr.ceiling);
    set ("output", pr.output);       set ("safety", (float) pr.safety);
    if (onProgramChanged) onProgramChanged();
}

juce::AudioProcessorEditor* ResonanzCompProcessor::createEditor() { return new ResonanzCompEditor (*this); }

void ResonanzCompProcessor::getStateInformation (juce::MemoryBlock& d)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, d);
}
void ResonanzCompProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        currentProgram = juce::jlimit (0, numPresets - 1, (int) state.getProperty ("program", 0));
        apvts.replaceState (state);
        if (onProgramChanged) onProgramChanged();
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ResonanzCompProcessor(); }
