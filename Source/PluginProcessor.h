#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/TapeEcho.h"
#include "dsp/ReverbSection.h"
#include "Presets.h"

namespace pid
{
inline constexpr auto input = "input";
inline constexpr auto swell = "swell";
inline constexpr auto feedback = "feedback";
inline constexpr auto output = "output";
inline constexpr auto speed = "speed";
inline constexpr auto headS = "headS";
inline constexpr auto headM = "headM";
inline constexpr auto headL = "headL";
inline constexpr auto power = "power";
inline constexpr auto revTime = "revTime";
inline constexpr auto revSize = "revSize";
inline constexpr auto revMix = "revMix";
inline constexpr auto revType = "revType";
inline constexpr auto instability = "instability";
inline constexpr auto thru = "thru";
inline constexpr auto wow = "wow";
inline constexpr auto flutter = "flutter";
inline constexpr auto hiss = "hiss";
inline constexpr auto age = "age";
inline constexpr auto dropouts = "dropouts";
inline constexpr auto tone = "tapeTone";
inline constexpr auto pitch = "pitch";
inline constexpr auto revOn = "revOn";
}

// User presets live in ~/Library/Audio/Presets/Knightsnare/Knightcat (macOS) as small XML files.
class UserPresets
{
public:
    static juce::File folder();
    static juce::StringArray list();
    static bool save (const juce::String& name, const juce::ValueTree& state);
    static juce::ValueTree load (const juce::File& f);
    static juce::String cleanName (const juce::String& s);
};

class KnightcatProcessor : public juce::AudioProcessor
{
public:
    KnightcatProcessor();
    ~KnightcatProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Knightcat"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override { return kNumFactoryPresets; }
    int getCurrentProgram() override { return currentProgram.load(); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // presets (message thread)
    void loadUserPreset (const juce::File& f);
    bool saveUserPreset (const juce::String& name);
    juce::String displayPresetName() const;      // "001 SLAPBACK" or the user preset name
    juce::String userPresetName;                  // empty when a factory preset is active
    void loadInit();                              // neutral start: heads up, reverb off, pitch 0, clean tape
    bool initActive = false;
    std::atomic<int> currentProgram { 0 };
    std::atomic<int> presetChangeCounter { 0 };   // the editor animates when this moves

    // editor size (percent of the 1671 x 941 reference), stored with the session
    std::atomic<int> editorPercent { 75 };

    juce::AudioProcessorValueTreeState apvts;
    kc::TapeEcho echo;                            // UI reads its tape position / speed atomics

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static float speedToNorm (float s) { return juce::jlimit (0.0f, 1.0f, 0.5f + 0.5f * std::log2 (s)); }

private:
    void applyFactory (int index);
    ReverbSection reverb;
    kc::MachinePitch tuning;                      // PITCH dial: the whole sound
    juce::AudioBuffer<float> work;
    std::atomic<float>* p[23] {};
    bool applyingPreset = false;
    // resting: when nothing comes in and nothing audible comes out, skip the engine entirely
    float lastP[23] {};
    int quietIn = 0, quietOut = 0, quietOutLoose = 0;
    bool idle = false, idleByStop = false;
    float idleGain = 1.0f;
    double fsNow = 48000.0;
    int reverbMax = 512;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnightcatProcessor)
};
