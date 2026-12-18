#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
static String u8 (const char* s) { return String::fromUTF8 (s); }

// ───────── textos de los valores (los mismos en la interfaz y en el DAW) ─────────
static String comma (double v, int dec) { return String (v, dec).replaceCharacter ('.', ','); }
static String msText (double m)
{
    if (m <= 0) return "0 ms";
    if (m < 10) return comma (m, m < 1 ? 2 : 1) + " ms";
    if (m < 999.5) return String (roundToInt (m)) + " ms";
    return comma (m / 1000, 2) + " s";
}
static double parse (const String& t) { return t.replaceCharacter (',', '.').retainCharacters ("-0123456789.").getDoubleValue(); }
static float parseMs (const String& t) { return (float) (parse (t) * (t.containsIgnoreCase ("s") && ! t.containsIgnoreCase ("ms") ? 1000.0 : 1.0)); }
static String pct (float v, int) { return String (roundToInt (v)) + " %"; }

AudioProcessorValueTreeState::ParameterLayout BounceProcessor::layout()
{
    using F = AudioParameterFloat; using I = AudioParameterInt; using B = AudioParameterBool; using C = AudioParameterChoice;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto id = [] (const String& s) { return ParameterID (s, 1); };
    auto fa = [] (std::function<String (float, int)> t, std::function<float (const String&)> p = [] (const String& s) { return (float) parse (s); })
    { return AudioParameterFloatAttributes().withStringFromValueFunction (t).withValueFromStringFunction (p); };
    auto onOff = AudioParameterBoolAttributes().withStringFromValueFunction ([] (bool b, int) { return b ? u8 ("Sí") : String ("No"); });

    l.add (std::make_unique<B> (id ("stereo"), "Stereo", true, onOff));
    l.add (std::make_unique<C> (id ("wide"), "Modo stereo", StringArray { "Normal", "Wide" }, 0));
    l.add (std::make_unique<B> (id ("link"), "Link", true, onOff));
    for (int k = 0; k < 2; ++k)
    {
        const String s (k), side = k == 0 ? "Izq. " : "Der. ";
        NormalisableRange<float> preR (0, 2000, 0.1f, 0.5f);
        NormalisableRange<float> msR (1, 10000, [] (float a, float b, float x) { return a * std::pow (b / a, x); },
                                      [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); },
                                      [] (float a, float b, float v) { const float q = v < 10 ? 0.01f : v < 1000 ? 0.1f : 1.0f; return jlimit (a, b, std::round (v / q) * q); });
        auto steps = [] (int v, int) { return String (v) + (v == 1 ? " semicorchea" : " semicorcheas"); };
        l.add (std::make_unique<B> (id ("preSync" + s), side + "Pre-delay a tempo", true, onOff));
        l.add (std::make_unique<I> (id ("preSteps" + s), side + "Pre-delay (semicorcheas)", 0, 16, 0, AudioParameterIntAttributes().withStringFromValueFunction (steps)));
        l.add (std::make_unique<F> (id ("preMs" + s), side + "Pre-delay (ms)", preR, 0.0f, fa ([] (float v, int) { return msText (v); }, parseMs)));
        l.add (std::make_unique<I> (id ("reps" + s), side + "Repeticiones", 1, tb::kMaxTaps, 8));
        l.add (std::make_unique<B> (id ("sync" + s), side + "Tiempo a tempo", true, onOff));
        l.add (std::make_unique<I> (id ("steps" + s), side + "Tiempo total (semicorcheas)", 1, 64, 16, AudioParameterIntAttributes().withStringFromValueFunction (steps)));
        l.add (std::make_unique<F> (id ("ms" + s), side + "Tiempo total (ms)", msR, 2000.0f, fa ([] (float v, int) { return msText (v); }, parseMs)));
    }
    auto tilt = [] (const char* neg, const char* mid, const char* pos)
    {
        const String a = u8 (neg), b = u8 (mid), c = u8 (pos);
        return [a, b, c] (float v, int) { const int i = roundToInt (v); return i == 0 ? b : (i < 0 ? a : c) + " " + String (std::abs (i)) + " %"; };
    };
    const NormalisableRange<float> bi (-100, 100, 1), uni (0, 100, 1);
    // al escribir a mano un valor: "-40", "bajan 40"…
    auto signedParse = [] (const char* neg) { const String n = String (u8 (neg)); return [n] (const String& t) { const double v = parse (t); return (float) (t.containsIgnoreCase (n) ? -std::abs (v) : v); }; };
    l.add (std::make_unique<F> (id ("reparto"), "Reparto", bi, 0.0f, fa (tilt ("Al principio", "Regular", "Al final"), signedParse ("principio"))));
    l.add (std::make_unique<F> (id ("balanza"), "Balanza", bi, -50.0f, fa (tilt ("Bajan", "Iguales", "Suben"), signedParse ("Bajan"))));
    l.add (std::make_unique<F> (id ("anchura"), "Anchura", uni, 100.0f, fa (pct)));
    l.add (std::make_unique<F> (id ("apertura"), "Apertura", bi, 0.0f, fa (tilt ("Se cierran", "Igual", "Se abren"), signedParse ("cierran"))));
    l.add (std::make_unique<F> (id ("feedback"), "Feedback", NormalisableRange<float> (0, 95, 1), 0.0f, fa (pct)));
    l.add (std::make_unique<C> (id ("fbMode"), "Tipo de feedback", StringArray { "A: lanza la caja", u8 ("B: se repite a sí misma") }, 0));
    l.add (std::make_unique<B> (id ("duckOn"), "Apartarse", false, onOff));
    l.add (std::make_unique<F> (id ("duck"), "Apartarse (cantidad)", uni, 80.0f, fa (pct)));
    l.add (std::make_unique<B> (id ("auto"), u8 ("Nivel automático"), true, onOff));
    l.add (std::make_unique<B> (id ("muteL"), "Silenciar izquierda", false, onOff));
    l.add (std::make_unique<B> (id ("muteR"), "Silenciar derecha", false, onOff));
    l.add (std::make_unique<B> (id ("freeze"), "Congelar", false, onOff));
    l.add (std::make_unique<F> (id ("mix"), "Mezcla", uni, 50.0f, fa (pct)));
    l.add (std::make_unique<F> (id ("tempo"), "Tempo sin DAW", NormalisableRange<float> (40, 240, 1), 120.0f, fa ([] (float v, int) { return String (roundToInt (v)); })));
    return l;
}

BounceProcessor::BounceProcessor()
    : AudioProcessor (BusesProperties().withInput ("Entrada", AudioChannelSet::stereo(), true).withOutput ("Salida", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "THE_BOUNCING", layout())
{
    for (int k = 0; k < 2; ++k) for (int j = 0; j < tb::kMaxTaps; ++j) { level[k][j] = 1.0f; mute[k][j] = false; }
    current = presets::factory().front();
    startTimerHz (10);     // reserva la memoria del feedback B cuando hace falta
}

bool BounceProcessor::isBusesLayoutSupported (const BusesLayout& b) const
{
    const auto in = b.getMainInputChannelSet(), out = b.getMainOutputChannelSet();
    const auto m = AudioChannelSet::mono(), s = AudioChannelSet::stereo();
    return (in == m && out == m) || (in == m && out == s) || (in == s && out == s);
}

tb::Settings BounceProcessor::settings() const
{
    static const char* const ids[2][7] = { { "preSync0", "preSteps0", "preMs0", "reps0", "sync0", "steps0", "ms0" },
                                           { "preSync1", "preSteps1", "preMs1", "reps1", "sync1", "steps1", "ms1" } };
    tb::Settings s;
    s.stereo = raw ("stereo") > 0.5f; s.wide = raw ("wide") > 0.5f; s.link = raw ("link") > 0.5f;
    for (int k = 0; k < 2; ++k)
    {
        auto& c = s.ch[k]; const auto& i = ids[k];
        c.preSync = raw (i[0]) > 0.5f; c.preSteps = raw (i[1]); c.preMs = raw (i[2]); c.reps = roundToInt (raw (i[3]));
        c.sync = raw (i[4]) > 0.5f; c.steps = raw (i[5]); c.ms = raw (i[6]);
        for (int j = 0; j < tb::kMaxTaps; ++j) { c.level[j] = level[k][j].load(); c.mute[j] = mute[k][j].load(); }
    }
    s.reparto = raw ("reparto") / 100; s.balanza = raw ("balanza") / 100; s.anchura = raw ("anchura") / 100; s.apertura = raw ("apertura") / 100;
    s.feedback = jmin (0.95f, raw ("feedback") / 100); s.ownLoop = raw ("fbMode") > 0.5f; s.autoLevel = raw ("auto") > 0.5f;
    s.bpm = bpm();
    return s;
}

void BounceProcessor::prepareToPlay (double rate, int maxBlock)
{
    engine.prepare (rate, maxBlock);
    engine.reserveFor (settings());
    testPos = -1; testAge = -1;
}

double BounceProcessor::getTailLengthSeconds() const
{
    if (raw ("freeze") > 0.5f) return std::numeric_limits<double>::infinity();
    const auto s = settings(); double t = 0;
    for (int k = 0; k < 2; ++k)
        t = jmax (t, tb::preSeconds (s.ch[k], s.bpm) + tb::totalSeconds (s.ch[k], s.bpm) * (s.feedback > 0 ? 1 + std::ceil (6.9 / -std::log (s.feedback)) : 1));
    return t + 0.1;
}

void BounceProcessor::processBlock (AudioBuffer<float>& buf, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int n = buf.getNumSamples(), ins = getTotalNumInputChannels(), outs = getTotalNumOutputChannels();
    if (n == 0 || outs == 0) return;

    double b = 0;
    if (wrapperType != wrapperType_Standalone)
        if (auto* ph = getPlayHead())
            if (auto p = ph->getPosition())
                if (auto t = p->getBpm()) b = *t;
    hostBpm = b;

    if (ins == 1 && outs > 1) buf.copyFrom (1, 0, buf, 0, 0, n);
    for (int c = jmax (ins, outs > 1 && ins == 1 ? 2 : ins); c < outs; ++c) buf.clear (c, 0, n);

    if (testRequest.exchange (false)) testPos = 0;
    if (testPos >= 0)
    {
        const double sr = getSampleRate();
        for (int i = 0; i < n && testPos + i < (int64) (0.22 * sr); ++i)     // la nota corta del prototipo
        {
            const double t = (double) (testPos + i) / sr, w = MathConstants<double>::twoPi * 440 * t;
            const double e = jmin (1.0, t / 0.003) * std::exp (-t * 24) * jmin (1.0, (0.22 - t) / 0.02);
            const float v = (float) (0.35 * e * (std::sin (w) + 0.3 * std::sin (2 * w) + 0.1 * std::sin (3 * w)));
            for (int c = 0; c < jmin (2, outs); ++c) buf.addSample (c, i, v);
        }
        testPos += n;
        const double age = (double) testPos / sr;
        if (age > 60) { testPos = -1; testAge = -1; } else testAge = age;
    }

    engine.process (buf.getWritePointer (0), outs > 1 ? buf.getWritePointer (1) : nullptr, n, settings(),
                    raw ("mix") / 100, raw ("duckOn") > 0.5f, raw ("duck") / 100, raw ("freeze") > 0.5f, raw ("muteL") > 0.5f, raw ("muteR") > 0.5f);
}

void BounceProcessor::clearEdits()
{
    for (int k = 0; k < 2; ++k) for (int j = 0; j < tb::kMaxTaps; ++j) { level[k][j] = 1.0f; mute[k][j] = false; }
    editsChanged();
}

void BounceProcessor::getStateInformation (MemoryBlock& out)
{
    auto st = apvts.copyState();
    ValueTree e ("RETOQUES");
    for (int k = 0; k < 2; ++k)
    {
        StringArray lv, mu;
        for (int j = 0; j < tb::kMaxTaps; ++j) { lv.add (String (level[k][j].load(), 5)); mu.add (mute[k][j] ? "1" : "0"); }
        e.setProperty ("volumen" + String (k), lv.joinIntoString (" "), nullptr);
        e.setProperty ("calladas" + String (k), mu.joinIntoString (" "), nullptr);
    }
    e.setProperty ("preset", current.name, nullptr);
    e.setProperty ("presetMio", ! current.factory, nullptr);
    st.removeChild (st.getChildWithName ("RETOQUES"), nullptr);
    st.appendChild (e, nullptr);
    if (auto xml = st.createXml()) copyXmlToBinary (*xml, out);
}

void BounceProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto st = ValueTree::fromXml (*xml);
    auto e = st.getChildWithName ("RETOQUES");
    for (int k = 0; k < 2; ++k)
    {
        auto lv = StringArray::fromTokens (e["volumen" + String (k)].toString(), " ", ""), mu = StringArray::fromTokens (e["calladas" + String (k)].toString(), " ", "");
        for (int j = 0; j < tb::kMaxTaps; ++j)
        {
            level[k][j] = j < lv.size() ? jlimit (0.0f, 100.0f, lv[j].getFloatValue()) : 1.0f;
            mute[k][j] = j < mu.size() && mu[j] == "1";
        }
    }
    if (e.hasProperty ("preset"))
    {
        Preset found; found.name = e["preset"].toString(); found.factory = ! (bool) e["presetMio"]; currentKnown = false;
        for (auto& q : allPresets()) if (q.name == found.name && q.factory == found.factory) { found = q; currentKnown = true; break; }
        current = found;
    }
    st.removeChild (e, nullptr);
    // congelar no se guarda: al abrir el proyecto no habría nada que repetir
    auto fr = st.getChildWithProperty ("id", "freeze"); if (fr.isValid()) fr.setProperty ("value", 0.0f, nullptr);
    apvts.replaceState (st);
}

// ───────── presets ─────────
File BounceProcessor::presetFile (const String& name) const { return presetFolder.getChildFile (File::createLegalFileName (name.trim()) + ".json"); }

std::vector<Preset> BounceProcessor::allPresets() const
{
    std::vector<Preset> v;
    auto files = presetFolder.findChildFiles (File::findFiles, false, "*.json"); files.sort();
    for (auto& f : files) { Preset p; if (presets::fromJson (f.loadFileAsString(), p)) { p.name = f.getFileNameWithoutExtension(); v.push_back (std::move (p)); } }
    const auto& fab = presets::factory(); v.insert (v.end(), fab.begin(), fab.end());
    return v;
}

Preset BounceProcessor::capture() const
{
    Preset p;
    for (auto* q : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (q))
            if (presets::travels (r->getParameterID())) p.values[r->getParameterID()] = r->convertFrom0to1 (r->getValue());
    for (int k = 0; k < 2; ++k) for (int j = 0; j < tb::kMaxTaps; ++j) { p.level[k][j] = level[k][j].load(); if (mute[k][j]) p.muted[k].push_back (j); }
    return p;
}

void BounceProcessor::loadPreset (const Preset& p)
{
    for (auto* q : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (q))
        {
            if (! presets::travels (r->getParameterID())) continue;
            const auto it = p.values.find (r->getParameterID());
            const float v = it != p.values.end() ? r->convertTo0to1 (it->second) : r->getDefaultValue();
            if (std::abs (v - r->getValue()) > 1e-6f) r->setValueNotifyingHost (v);
        }
    for (int k = 0; k < 2; ++k)
    {
        for (int j = 0; j < tb::kMaxTaps; ++j) { level[k][j] = p.level[k][j]; mute[k][j] = std::find (p.muted[k].begin(), p.muted[k].end(), j) != p.muted[k].end(); }
    }
    current = p; currentKnown = true; editsChanged();
}

void BounceProcessor::stepPreset (int dir)
{
    const auto all = allPresets(); const int n = (int) all.size(); int at = -1;
    for (int i = 0; i < n; ++i) if (all[(size_t) i].name == current.name && all[(size_t) i].factory == current.factory) at = i;
    loadPreset (all[(size_t) (at < 0 ? 0 : (at + dir + n) % n)]);
}

BounceProcessor::SaveResult BounceProcessor::savePreset (const String& raw_)
{
    const auto name = File::createLegalFileName (raw_.trim());
    if (name.isEmpty() || name.startsWithChar ('.')) return SaveResult::badName;
    if (! userPresetExists (name))      // si ya tenías uno con ese nombre, es tuyo y lo puedes reemplazar
        for (auto& f : presets::factory()) if (f.name.equalsIgnoreCase (name)) return SaveResult::factoryName;
    auto p = capture(); p.name = name; p.category = u8 ("Míos");
    if (! presetFolder.createDirectory() || ! presetFile (name).replaceWithText (presets::toJson (p))) return SaveResult::cannotWrite;
    current = p; currentKnown = true; editsChanged();
    return SaveResult::ok;
}

bool BounceProcessor::deleteUserPreset (const String& name)
{
    const auto f = presetFile (name);
    if (! f.existsAsFile() || ! f.moveToTrash()) return false;
    if (presetIsMine() && current.name == name) { current = capture(); current.name = {}; }
    return true;
}

bool BounceProcessor::presetChanged() const
{
    if (current.name.isEmpty() || ! currentKnown) return false;
    const auto now = capture();
    for (auto* q : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (q))
        {
            if (! presets::travels (r->getParameterID())) continue;
            const auto it = current.values.find (r->getParameterID());
            if (std::abs ((it != current.values.end() ? r->convertTo0to1 (it->second) : r->getDefaultValue()) - r->getValue()) > 1e-4f) return true;
        }
    for (int k = 0; k < 2; ++k)
    {
        if (now.muted[k] != current.muted[k]) return true;
        for (int j = 0; j < tb::kMaxTaps; ++j) if (std::abs (now.level[k][j] - current.level[k][j]) > 1e-3f) return true;
    }
    return false;
}

AudioProcessorEditor* BounceProcessor::createEditor() { return new BounceEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BounceProcessor(); }
