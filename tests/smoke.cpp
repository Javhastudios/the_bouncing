// Prueba del plugin completo: sonido, tempo del DAW, guardar y recuperar, retoques con el ratón y capturas de la interfaz.
#include "PluginEditor.h"
#include <cstdio>
using namespace juce;
static int fails = 0;
static void check (bool ok, const String& n, double v = 0) { std::printf ("%s  %s  %.4g\n", ok ? "ok   " : "FALLA", n.toRawUTF8(), v); if (! ok) ++fails; }
struct Head : AudioPlayHead { double bpm = 100; Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setBpm (bpm); return p; } };
static void set (BounceProcessor& p, const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
static std::vector<float> impulse (BounceProcessor& p, int len, int chan, int channels = 2)
{
    std::vector<float> out; MidiBuffer m; bool f = true;
    while ((int) out.size() < len) { AudioBuffer<float> b (channels, 256); b.clear(); if (f) for (int c = 0; c < channels; ++c) b.setSample (c, 0, 1.0f); f = false; p.processBlock (b, m); for (int i = 0; i < 256; ++i) out.push_back (b.getSample (chan, i)); }
    return out;
}
static void shot (BounceEditor& e, const File& f) { e.sync(); auto i = e.createComponentSnapshot (e.getLocalBounds(), true, 1.5f); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); }
static MouseEvent mouse (Component& c, Point<float> at, Point<float> down, int clicks, bool drag)
{
    return MouseEvent (Desktop::getInstance().getMainMouseSource(), at, ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, &c, &c, Time::getCurrentTime(), down, Time::getCurrentTime(), clicks, drag);
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    const File dir = File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "smoke-out"); dir.createDirectory();
    Head head;
    {
        BounceProcessor p; p.setPlayHead (&head); p.setRateAndBufferSizeDetails (48000, 256);
        set (p, "reps0", 4); set (p, "steps0", 8); set (p, "balanza", 0); set (p, "preSteps0", 2);
        p.prepareToPlay (48000, 256);
        // 100 BPM: semicorchea = 7200 muestras. Pre-delay 2, caja 8 con 4 ecos: caen en 4, 6, 8 y 10 semicorcheas.
        // el primer bloque ya conoce el tempo del DAW solo tras procesar: se calienta antes
        { AudioBuffer<float> b (2, 256); MidiBuffer m; for (int i = 0; i < 400; ++i) { b.clear(); p.processBlock (b, m); } }
        auto o = impulse (p, 90000, 0);
        for (int k : { 4, 6, 8, 10 }) check (std::abs (o[(size_t) (7200 * k)] - 1) < 1e-3, "eco a tempo del DAW en la semicorchea " + String (k), o[(size_t) (7200 * k)]);
        double rest = 0; for (int i = 1; i < (int) o.size(); ++i) if (i % 14400) rest += std::abs (o[(size_t) i]);
        check (rest < 1e-3, "silencio entre ecos", rest);
    }
    {
        BounceProcessor p; p.setRateAndBufferSizeDetails (44100, 256);
        set (p, "wide", 1); set (p, "apertura", 40); set (p, "ms1", 1234); set (p, "fbMode", 1); set (p, "feedback", 55); p.mute[0][3] = true; p.level[1][5] = 0.25f;
        MemoryBlock a, b; p.getStateInformation (a);
        BounceProcessor q; q.setStateInformation (a.getData(), (int) a.getSize()); q.getStateInformation (b);
        check (q.settings() == p.settings(), "guardar y recuperar, retoques incluidos");
        p.prepareToPlay (44100, 256); auto o = impulse (p, 44100 * 5, 1); double e = 0; bool bad = false; for (float v : o) { e += v * v; bad |= ! std::isfinite (v); }
        check (! bad && e > 0.1, "feedback B en Wide suena", e);
    }
    {
        auto mono = AudioProcessor::BusesLayout { { AudioChannelSet::mono() }, { AudioChannelSet::mono() } };
        BounceProcessor p; check (p.setBusesLayout (mono), "pista mono"); p.setRateAndBufferSizeDetails (48000, 256); p.prepareToPlay (48000, 256);
        auto o = impulse (p, 96000, 0, 1); double e = 0; for (float v : o) e += v * v; check (e > 2, "pista mono suena", e);
    }
    {
        BounceProcessor p; p.setRateAndBufferSizeDetails (48000, 256); p.prepareToPlay (48000, 256);
        auto* pa = p.apvts.getParameter ("balanza"); check (std::abs (pa->convertFrom0to1 (pa->getValueForText ("Bajan 40 %")) + 40) < 0.6, "escribir un valor en el DAW");
        std::unique_ptr<BounceEditor> e (static_cast<BounceEditor*> (p.createEditor()));
        auto& v = e->view();
        shot (*e, dir.getChildFile ("1-normal-link.png"));
        // ratón: callar la 3.ª, bajar la 5.ª, y doble clic para deshacer
        auto h = v.hits[2]; Point<float> a (h.x, 60);
        v.mouseDown (mouse (v, a, a, 1, false)); v.mouseUp (mouse (v, a, a, 1, false)); check (p.mute[0][2], String::fromUTF8 ("clic: calla la repetición"));
        h = v.hits[4]; a = { h.x, 60 }; Point<float> b (h.x, 120);
        v.mouseDown (mouse (v, a, a, 1, false)); v.mouseDrag (mouse (v, b, a, 1, true)); v.mouseUp (mouse (v, b, a, 1, true)); check (p.level[0][4] < 0.9f && ! p.mute[0][4], "arrastrar: cambia el volumen", p.level[0][4]);
        a = { h.x, 60 };
        v.mouseDown (mouse (v, a, a, 1, false)); v.mouseUp (mouse (v, a, a, 1, false)); v.mouseDown (mouse (v, a, a, 2, false)); v.mouseUp (mouse (v, a, a, 2, false));
        check (p.level[0][4] == 1.0f && ! p.mute[0][4], "doble clic: vuelve a como estaba");
        set (p, "wide", 1); set (p, "reps0", 16); set (p, "apertura", 100); set (p, "duckOn", 1); for (int j : { 1, 4, 6, 9, 12 }) p.mute[0][j] = true;
        shot (*e, dir.getChildFile ("2-wide-apertura.png"));
        set (p, "wide", 0); set (p, "link", 0); p.clearEdits(); set (p, "reps0", 5); set (p, "steps0", 15); set (p, "reps1", 3); set (p, "steps1", 15); set (p, "preSteps0", 1); set (p, "preSteps1", 1); set (p, "feedback", 50);
        shot (*e, dir.getChildFile ("3-dos-cajas-feedback.png"));
        set (p, "stereo", 0); set (p, "reps0", 32); set (p, "sync0", 0); set (p, "ms0", 100); set (p, "reparto", 70); set (p, "balanza", 60); set (p, "feedback", 0); set (p, "preSync0", 0); set (p, "preMs0", 20);
        shot (*e, dir.getChildFile ("4-mono-corto.png"));
    }
    std::printf (fails ? "%d pruebas fallan\n" : "Todo correcto\n", fails);
    return fails != 0;
}
