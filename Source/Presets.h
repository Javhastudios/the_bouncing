#pragma once
#include "dsp/Layout.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <map>

// Un preset guarda el sonido del delay y los retoques de las barras.
// No toca Mezcla, Tempo, Congelar ni Silenciar: dependen de la pista, no del sonido.
struct Preset
{
    juce::String name, category;
    bool factory = false;
    std::map<juce::String, float> values;                 // lo que no aparezca vale lo de serie
    std::vector<int> muted[2];
    float level[2][tb::kMaxTaps];
    Preset() { for (auto& l : level) for (auto& v : l) v = 1.0f; }
};

namespace presets
{
bool travels (const juce::String& paramId);               // ¿se guarda en los presets?
const std::vector<Preset>& factory();
juce::String toJson (const Preset&);
bool fromJson (const juce::String&, Preset&);
}
