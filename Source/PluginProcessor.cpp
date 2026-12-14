#include "PluginProcessor.h"
#include "PluginEditor.h"

// ============================================================================ user presets
juce::File UserPresets::folder()
{
   #if JUCE_MAC
    auto f = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Audio/Presets/Knightsnare/Knightcat");
   #else
    auto f = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Knightsnare/Knightcat/Presets");
   #endif
    if (! f.isDirectory()) f.createDirectory();
    return f;
}

juce::StringArray UserPresets::list()
{
    juce::StringArray out;
    for (auto& f : folder().findChildFiles (juce::File::findFiles, false, "*.kcpreset"))
        out.add (f.getFileNameWithoutExtension());
    out.sortNatural();
    return out;
}

juce::String UserPresets::cleanName (const juce::String& s)
{
    auto t = s.toUpperCase().retainCharacters ("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -").trim();
    return t.substring (0, 16);
}

bool UserPresets::save (const juce::String& name, const juce::ValueTree& state)
{
    auto n = cleanName (name);
    if (n.isEmpty()) return false;
    juce::ValueTree t ("KnightcatPreset");
    t.setProperty ("name", n, nullptr);
    t.appendChild (state.createCopy(), nullptr);
    if (auto xml = t.createXml())
        return xml->writeTo (folder().getChildFile (n + ".kcpreset"));
    return false;
}

juce::ValueTree UserPresets::load (const juce::File& f)
{
    if (auto xml = juce::XmlDocument::parse (f))
        return juce::ValueTree::fromXml (*xml);
    return {};
}

// ============================================================================ parameters
juce::AudioProcessorValueTreeState::ParameterLayout KnightcatProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> ps;
    auto knob = [] (const char* id, const char* name, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def,
                   AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1); }));
    };
    ps.push_back (knob (pid::input, "Input", 5.0f));
    ps.push_back (knob (pid::swell, "Swell (Dry/Wet)", 3.0f));
    ps.push_back (knob (pid::feedback, "Feedback", 3.0f));
    ps.push_back (knob (pid::output, "Output", 5.0f));
    NormalisableRange<float> sr (0.5f, 2.0f,
        [] (float, float, float x) { return std::pow (2.0f, 2.0f * x - 1.0f); },
        [] (float, float, float v) { return jlimit (0.0f, 1.0f, 0.5f + 0.5f * std::log2 (v)); });
    ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pid::speed, 1 }, "Speed", sr, 1.0f,
                   AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 2) + "x"; })));
    ps.push_back (std::make_unique<AudioParameterBool> (ParameterID { pid::headS, 1 }, "Head S", true));
    ps.push_back (std::make_unique<AudioParameterBool> (ParameterID { pid::headM, 1 }, "Head M", false));
    ps.push_back (std::make_unique<AudioParameterBool> (ParameterID { pid::headL, 1 }, "Head L", false));
    ps.push_back (std::make_unique<AudioParameterBool> (ParameterID { pid::power, 1 }, "Power", true));
    auto unit = [] (const char* id, const char* name, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 1.0f, 0.001f), def,
                   AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + "%"; }));
    };
    ps.push_back (unit (pid::revTime, "Reverb Time", 0.5f));
    ps.push_back (unit (pid::revSize, "Reverb Size", 0.5f));
    ps.push_back (unit (pid::revMix, "Reverb Dry/Wet", 0.15f));
    StringArray names;
    for (int i = 0; i < kNumReverbs; ++i) names.add (kReverbs[i].name);
    ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pid::revType, 1 }, "Reverb Type", names, 0));
    ps.push_back (unit (pid::instability, "Tape Instability", 0.0f));
    ps.push_back (unit (pid::thru, "Through Tape", 0.0f));
    ps.push_back (unit (pid::wow, "Tape Wow", 0.0f));
    ps.push_back (unit (pid::flutter, "Tape Flutter", 0.0f));
    ps.push_back (unit (pid::hiss, "Tape Hiss", 0.0f));
    ps.push_back (unit (pid::age, "Tape Age", 0.0f));
    ps.push_back (unit (pid::dropouts, "Tape Dropouts", 0.0f));
    ps.push_back (unit (pid::tone, "Tape Bandwidth", 1.0f));
    ps.push_back (std::make_unique<AudioParameterInt> (ParameterID { pid::pitch, 1 }, "Pitch", -24, 24, 0,
                   AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return (v > 0 ? "+" : "") + String (v) + " st"; })));
    ps.push_back (std::make_unique<AudioParameterBool> (ParameterID { pid::revOn, 1 }, "Reverb On", true));
    return { ps.begin(), ps.end() };
}

KnightcatProcessor::KnightcatProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "KnightcatState", createLayout())
{
    const char* ids[23] = { pid::input, pid::swell, pid::feedback, pid::output, pid::speed, pid::headS, pid::headM, pid::headL,
                            pid::power, pid::revTime, pid::revSize, pid::revMix, pid::revType, pid::instability, pid::thru,
                            pid::wow, pid::flutter, pid::hiss, pid::age, pid::dropouts, pid::tone, pid::pitch, pid::revOn };
    for (int i = 0; i < 23; ++i) p[i] = apvts.getRawParameterValue (ids[i]);
    applyFactory (0);
}

bool KnightcatProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    const auto in = layouts.getMainInputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return ! (out == juce::AudioChannelSet::mono() && in == juce::AudioChannelSet::stereo());
}

void KnightcatProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int mb = juce::jmax (32, samplesPerBlock);
    echo.prepare (sampleRate, mb);
    reverb.prepare (sampleRate, mb);
    tuning.prepare ((float) sampleRate);
    reverbMax = mb;
    work.setSize (2, mb, false, true, true);
    fsNow = sampleRate;
    quietIn = quietOut = quietOutLoose = 0; idle = idleByStop = false; idleGain = 1.0f;
    for (int i = 0; i < 23; ++i) lastP[i] = p[i]->load();
}

void KnightcatProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int nIn = getTotalNumInputChannels(), nOut = getTotalNumOutputChannels();
    if (n <= 0) return;
    if (work.getNumSamples() < n) work.setSize (2, n, false, true, true);   // hosts should not, but be safe

    const float* inL = buffer.getReadPointer (0);
    const float* inR = nIn > 1 ? buffer.getReadPointer (1) : inL;

    // ---- rest when there is nothing to do --------------------------------------------------------------
    // Silence in and silence out (below -90 dBFS): the engine is skipped and the output is silent, exactly
    // what it would have produced. With the host stopped and nothing coming in for 4 s, the quiet tape
    // noise and faint tails fade out over 50 ms and the machine rests too. Any input, any knob or
    // automation move, or pressing play wakes it within the same block.
    float inPk = 0.0f;
    for (int c = 0; c < juce::jmin (nIn, 2); ++c)
    {
        auto r = juce::FloatVectorOperations::findMinAndMax (buffer.getReadPointer (c), n);
        inPk = juce::jmax (inPk, std::abs (r.getStart()), std::abs (r.getEnd()));
    }
    const bool inSilent = inPk < 1.0e-6f;                               // -120 dBFS
    quietIn = inSilent ? juce::jmin (quietIn + n, 1 << 30) : 0;
    bool changed = false;
    for (int i = 0; i < 23; ++i) { const float v = p[i]->load(); if (v != lastP[i]) { lastP[i] = v; changed = true; } }
    bool hostKnown = false, playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) { hostKnown = true; playing = pos->getIsPlaying(); }
    const int fsI = (int) fsNow;

    if (idle)
    {
        if (! inSilent || changed || (idleByStop && playing))
        {   // wake: carry on from where the machine stopped
            idle = false;
            quietOut = quietOutLoose = 0;
            idleGain = idleByStop ? 0.0f : 1.0f;                     // after a stop it fades back in (20 ms)
            idleByStop = false;
        }
        else
        {
            buffer.clear();
            return;
        }
    }

    kc::TapeEcho::Params tp;
    tp.input = p[0]->load(); tp.swell = p[1]->load(); tp.feedback = p[2]->load(); tp.output = p[3]->load();
    tp.speed = juce::jlimit (0.5f, 2.0f, p[4]->load());
    tp.heads[0] = p[5]->load() > 0.5f; tp.heads[1] = p[6]->load() > 0.5f; tp.heads[2] = p[7]->load() > 0.5f;
    tp.power = p[8]->load() > 0.5f;
    tp.instability = juce::jlimit (0.0f, 1.0f, p[13]->load());
    tp.thru = juce::jlimit (0.0f, 1.0f, p[14]->load());
    tp.wow = juce::jlimit (0.0f, 1.0f, p[15]->load());
    tp.flutter = juce::jlimit (0.0f, 1.0f, p[16]->load());
    tp.hiss = juce::jlimit (0.0f, 1.0f, p[17]->load());
    tp.age = juce::jlimit (0.0f, 1.0f, p[18]->load());
    tp.dropouts = juce::jlimit (0.0f, 1.0f, p[19]->load());
    tp.tone = juce::jlimit (0.0f, 1.0f, p[20]->load());
    tp.pitch = 0.0f;                                   // the echoes are no longer shifted on their own
    const float tune = (float) juce::roundToInt (juce::jlimit (-24.0f, 24.0f, p[21]->load()));

    float* oL = work.getWritePointer (0);
    float* oR = work.getWritePointer (1);
    echo.process (inL, inR, oL, oR, n, tp);
    tuning.process (oL, oR, n, tune);                  // PITCH: the whole machine, dry and echoes

    // reverb: off with the power (tails ring out), otherwise the selected entry
    const float mix = (tp.power && p[22]->load() > 0.5f) ? p[11]->load() : 0.0f;
    reverb.setTarget ((int) p[12]->load(), p[9]->load(), p[10]->load(), mix);
    for (int o = 0; o < n; o += reverbMax)
        reverb.process (oL + o, oR + o, juce::jmin (reverbMax, n - o));

    // resting: follow the output level, fade to rest after a stop, fade back in after waking
    {
        float outPk = 0.0f;
        for (int i = 0; i < n; ++i) outPk = juce::jmax (outPk, std::abs (oL[i]), std::abs (oR[i]));
        quietOut = outPk < 3.2e-5f ? juce::jmin (quietOut + n, 1 << 30) : 0;              // -90 dBFS
        quietOutLoose = outPk < 0.01f ? juce::jmin (quietOutLoose + n, 1 << 30) : 0;      // -40 dBFS: only faint noise or tails left
        const bool restNow = ! changed && quietIn >= fsI / 4 && quietOut >= fsI / 2;
        const bool restAfterStop = ! changed && hostKnown && ! playing && quietIn >= 4 * fsI && quietOutLoose >= 4 * fsI;
        const float target = restAfterStop ? 0.0f : 1.0f;
        if (idleGain != target || target < 1.0f)
        {
            const float step = 1.0f / (float) juce::jmax (1, (int) (fsNow * (target < idleGain ? 0.05 : 0.02)));
            for (int i = 0; i < n; ++i)
            {
                idleGain = target < idleGain ? juce::jmax (target, idleGain - step) : juce::jmin (target, idleGain + step);
                oL[i] *= idleGain; oR[i] *= idleGain;
            }
        }
        if (restNow || (restAfterStop && idleGain <= 0.0f))
        {
            idle = true;
            idleByStop = ! restNow;
        }
    }

    // output safety: transparent below -1 dBFS, a soft ceiling above (runaway feedback cannot blow up)
    for (int i = 0; i < n; ++i)
    {
        auto lim = [] (float x)
        {
            const float a = std::fabs (x);
            if (a < 0.89f) return x;
            return (x > 0.0f ? 1.0f : -1.0f) * (0.89f + 0.3f * std::tanh ((a - 0.89f) / 0.3f));
        };
        oL[i] = lim (oL[i]); oR[i] = lim (oR[i]);
    }
    if (nOut > 1)
    {
        buffer.copyFrom (0, 0, work, 0, 0, n);
        buffer.copyFrom (1, 0, work, 1, 0, n);
    }
    else
    {
        auto* d = buffer.getWritePointer (0);
        for (int i = 0; i < n; ++i) d[i] = 0.5f * (oL[i] + oR[i]);
    }
    for (int c = nOut; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
}

// ============================================================================ presets
void KnightcatProcessor::applyFactory (int index)
{
    const auto& f = kFactoryPresets[juce::jlimit (0, kNumFactoryPresets - 1, index)];
    auto set = [this] (const char* id, float plain)
    {
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
    };
    applyingPreset = true;
    set (pid::input, f.input); set (pid::swell, f.swell); set (pid::feedback, f.feedback); set (pid::output, f.output);
    set (pid::speed, f.speed); set (pid::instability, f.instability); set (pid::thru, f.thru);
    set (pid::wow, f.wow); set (pid::flutter, f.flutter); set (pid::hiss, f.hiss); set (pid::age, f.age);
    set (pid::dropouts, f.dropouts); set (pid::tone, f.tone);
    set (pid::pitch, (float) f.pitch); set (pid::revOn, (float) f.revOn);
    set (pid::headS, (float) f.s); set (pid::headM, (float) f.m); set (pid::headL, (float) f.l);
    set (pid::revType, (float) f.reverb); set (pid::revTime, f.revTime); set (pid::revSize, f.revSize); set (pid::revMix, f.revMix);
    applyingPreset = false;
}

void KnightcatProcessor::loadInit()
{
    auto set = [this] (const char* id, float plain)
    {
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
    };
    applyingPreset = true;
    set (pid::input, 5.0f); set (pid::swell, 3.0f); set (pid::feedback, 3.0f); set (pid::output, 5.0f);
    set (pid::speed, 1.0f); set (pid::instability, 0.0f); set (pid::thru, 0.0f);
    set (pid::wow, 0.0f); set (pid::flutter, 0.0f); set (pid::hiss, 0.0f); set (pid::age, 0.0f);
    set (pid::dropouts, 0.0f); set (pid::tone, 1.0f);
    set (pid::pitch, 0.0f); set (pid::revOn, 0.0f);
    set (pid::headS, 0.0f); set (pid::headM, 0.0f); set (pid::headL, 0.0f);
    set (pid::revTime, 0.5f); set (pid::revSize, 0.5f); set (pid::revMix, 0.0f);
    applyingPreset = false;
    userPresetName = {};
    initActive = true;
    ++presetChangeCounter;
}

void KnightcatProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, kNumFactoryPresets)) return;
    currentProgram.store (index);
    userPresetName = {};
    initActive = false;
    applyFactory (index);
    ++presetChangeCounter;
}

const juce::String KnightcatProcessor::getProgramName (int index)
{
    if (! juce::isPositiveAndBelow (index, kNumFactoryPresets)) return {};
    return juce::String (index + 1).paddedLeft ('0', 3) + " " + kFactoryPresets[index].name;
}

juce::String KnightcatProcessor::displayPresetName() const
{
    if (initActive) return "INIT";
    if (userPresetName.isNotEmpty()) return "U " + userPresetName;
    const int i = currentProgram.load();
    return juce::String (i + 1).paddedLeft ('0', 3) + " " + kFactoryPresets[juce::jlimit (0, kNumFactoryPresets - 1, i)].name;
}

void KnightcatProcessor::loadUserPreset (const juce::File& f)
{
    auto t = UserPresets::load (f);
    if (! t.isValid()) return;
    auto st = t.getChildWithName (apvts.state.getType());
    if (! st.isValid()) return;
    // keep power as it is: loading a preset should not switch the machine off
    const float pw = p[8]->load();
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
        {
            auto child = st.getChildWithProperty ("id", rp->getParameterID());
            if (child.isValid() && rp->getParameterID() != pid::power)
                rp->setValueNotifyingHost (rp->convertTo0to1 ((float) child.getProperty ("value")));
            else if (! child.isValid() && rp->getParameterID() != pid::power)
                rp->setValueNotifyingHost (rp->getDefaultValue());   // presets saved before a parameter existed
        }
    juce::ignoreUnused (pw);
    userPresetName = t.getProperty ("name", f.getFileNameWithoutExtension()).toString();
    initActive = false;
    ++presetChangeCounter;
}

bool KnightcatProcessor::saveUserPreset (const juce::String& name)
{
    auto st = apvts.copyState();
    if (! UserPresets::save (name, st)) return false;
    userPresetName = UserPresets::cleanName (name);
    initActive = false;
    ++presetChangeCounter;
    return true;
}

// ============================================================================ state
void KnightcatProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto st = apvts.copyState();
    st.setProperty ("program", currentProgram.load(), nullptr);
    st.setProperty ("userPreset", userPresetName, nullptr);
    st.setProperty ("init", initActive, nullptr);
    st.setProperty ("editorPercent", editorPercent.load(), nullptr);
    if (auto xml = st.createXml())
        copyXmlToBinary (*xml, destData);
}

void KnightcatProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto st = juce::ValueTree::fromXml (*xml);
        if (st.isValid() && st.hasType (apvts.state.getType()))
        {
            currentProgram.store (juce::jlimit (0, kNumFactoryPresets - 1, (int) st.getProperty ("program", 0)));
            userPresetName = st.getProperty ("userPreset", "").toString();
            initActive = (bool) st.getProperty ("init", false);
            editorPercent.store (juce::jlimit (40, 150, (int) st.getProperty ("editorPercent", 75)));
            apvts.replaceState (st);
            // push every stored value through explicitly (replaceState skips values it thinks are unchanged)
            for (auto* prm : getParameters())
                if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
                {
                    auto child = st.getChildWithProperty ("id", rp->getParameterID());
                    if (child.isValid())
                        rp->setValueNotifyingHost (rp->convertTo0to1 ((float) child.getProperty ("value")));
                }
            ++presetChangeCounter;
        }
    }
}

juce::AudioProcessorEditor* KnightcatProcessor::createEditor() { return new KnightcatEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KnightcatProcessor(); }
