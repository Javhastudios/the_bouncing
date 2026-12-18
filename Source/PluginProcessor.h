#pragma once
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

    void testNote() { testRequest = true; }
    double testSeconds() const { return testAge.load(); }   // segundos desde la última nota de prueba (−1 = ninguna)

    juce::AudioProcessorValueTreeState apvts;

private:
    void timerCallback() override { engine.reserveFor (settings()); }
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    tb::Engine engine;
    std::atomic<double> hostBpm { 0 }, testAge { -1 };
    std::atomic<bool> testRequest { false };
    juce::int64 testPos = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BounceProcessor)
};
