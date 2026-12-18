#pragma once
#include "Presets.h"
#include "dsp/Engine.h"
#include <juce_audio_utils/juce_audio_utils.h>

class BounceProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    BounceProcessor();
    ~BounceProcessor() override { stopTimer(); }

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override;
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    tb::Settings settings() const;                 // los ajustes de ahora mismo (sirve en cualquier hilo)
    double bpm() const { return hostBpm.load() > 0 ? hostBpm.load() : (double) raw ("tempo"); }
    bool hasHostTempo() const { return hostBpm.load() > 0; }
    float raw (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    // retoques de cada repetición (no son parámetros: se guardan con el proyecto)
    std::atomic<float> level[2][tb::kMaxTaps];
    std::atomic<bool> mute[2][tb::kMaxTaps];
    void clearEdits();
    void editsChanged() { updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); }

    // presets (solo desde la interfaz)
    juce::File presetFolder { juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("The Bouncing/Presets") };
    std::vector<Preset> allPresets() const;                // los míos primero, luego los de fábrica
    void loadPreset (const Preset&);
    void stepPreset (int direction);
    enum class SaveResult { ok, badName, factoryName, cannotWrite };
    SaveResult savePreset (const juce::String& name);
    bool userPresetExists (const juce::String& name) const { return presetFile (name).existsAsFile(); }
    bool deleteUserPreset (const juce::String& name);      // a la papelera
    juce::String presetName() const { return current.name; }
    bool presetIsMine() const { return ! current.factory && current.name.isNotEmpty(); }
    bool presetChanged() const;

    void testNote() { testRequest = true; }
    double testSeconds() const { return testAge.load(); }   // segundos desde la última nota de prueba (−1 = ninguna)

    juce::AudioProcessorValueTreeState apvts;

private:
    juce::File presetFile (const juce::String& name) const;
    Preset capture() const;
    Preset current;
    bool currentKnown = true;       // falso si el proyecto nombra un preset que ya no está en este ordenador
    void timerCallback() override { engine.reserveFor (settings()); }
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    tb::Engine engine;
    std::atomic<double> hostBpm { 0 }, testAge { -1 };
    std::atomic<bool> testRequest { false };
    juce::int64 testPos = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BounceProcessor)
};
