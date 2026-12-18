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


// ── ratón de verdad: los clics entran por la ventana, así que también prueban qué pieza queda encima de cuál ──
struct Mouse
{
    Component& top; int64 t = Time::currentTimeMillis();
    void send (Point<float> p, bool down) { if (auto* peer = top.getPeer()) peer->handleMouseEvent (MouseInputSource::InputSourceType::mouse, p, down ? ModifierKeys::leftButtonModifier : 0, 0.5f, 0.0f, t += 15); }
    void wait (int ms = 60) { MessageManager::getInstance()->runDispatchLoopUntil (ms); }
    Point<float> at (Component& c, Point<float> p) { return top.getLocalPoint (&c, p); }
    void click (Component& c) { t += 1000; const auto p = at (c, c.getLocalBounds().toFloat().getCentre()); send (p, false); send (p, true); send (p, false); wait(); }
    void click (Component& c, Point<float> q) { t += 1000; const auto p = at (c, q); send (p, false); send (p, true); send (p, false); wait(); }
    // coge el tirador (con un desvío en px) y lo arrastra
    void drag (Slider& s, float dx, Point<float> off = {})
    {
        t += 1000; auto p = at (s, Point<float> (s.getPositionOfValue (s.getValue()), s.getHeight() * 0.5f) + off);
        send (p, false); send (p, true); for (int i = 1; i <= 10; ++i) send (p + Point<float> (dx * (float) i / 10, 0), true); send (p + Point<float> (dx, 0), false); wait();
    }
};
template <class T> static void collect (Component& c, Array<T*>& out) { for (auto* k : c.getChildren()) { if (auto* x = dynamic_cast<T*> (k)) out.add (x); collect (*k, out); } }

static void presetTests (const File& dir)
{
    const File folder = dir.getChildFile ("presets-prueba"); folder.deleteRecursively();
    for (auto& f : presets::factory())
    {
        BounceProcessor p; p.setRateAndBufferSizeDetails (48000, 256);
        for (auto& [id, v] : f.values) if (p.apvts.getParameter (id) == nullptr) check (false, "ajuste que no existe en " + f.name + ": " + id);
        set (p, "mix", 100); p.loadPreset (f); p.prepareToPlay (48000, 256);
        check (p.raw ("mix") == 100 && ! p.presetChanged() && p.presetName() == f.name, "cargar " + f.name);
        // 2 s de notas cortas: los ecos suenan, sin pasarse de nivel
        MidiBuffer m; double e = 0, pk = 0; bool bad = false; const int blocks = 48000 * 12 / 256;
        for (int b = 0; b < blocks; ++b)
        {
            AudioBuffer<float> a (2, 256); for (int i = 0; i < 256; ++i) { const int n = b * 256 + i, k = n % 24000; const float x = n < 96000 ? (float) (0.4 * std::exp (-k / 2500.0) * std::sin (0.0576 * k)) : 0.0f; a.setSample (0, i, x); a.setSample (1, i, x); }
            p.processBlock (a, m); for (int i = 0; i < 256; ++i) for (int c = 0; c < 2; ++c) { const double v = a.getSample (c, i); bad |= ! std::isfinite (v); e += v * v; pk = jmax (pk, std::abs (v)); }
        }
        check (! bad && e > 20 && pk < (f.category == "Tadeo" ? 8.0 : 1.3), "suena " + f.name + ", pico", pk);
    }
    BounceProcessor p; p.presetFolder = folder; using R = BounceProcessor::SaveResult;
    check (p.savePreset (" ") == R::badName && p.savePreset ("pelota") == R::factoryName, "nombres no validos");
    set (p, "reps0", 7); set (p, "balanza", 33); set (p, "ms1", 777); set (p, "freeze", 1); p.mute[0][2] = true; p.level[0][4] = 0.5f; check (p.presetChanged(), "se marca como cambiado");
    check (p.savePreset (String::fromUTF8 ("Mío: ñandú/1")) == R::ok && ! p.presetChanged() && p.presetIsMine(), "guardar " + p.presetName());
    const auto mine = p.presetName(); const auto want = p.settings();
    MemoryBlock mb; p.getStateInformation (mb);
    p.loadPreset (presets::factory()[4]); check (p.presetName() == "Pelota" && ! p.mute[0][2] && p.raw ("freeze") > 0.5f, "cambiar a uno de serie");
    for (auto& q : p.allPresets()) if (q.name == mine) p.loadPreset (q);
    check (p.settings() == want && ! p.presetChanged(), "recuperar el mio, identico");
    BounceProcessor q; q.presetFolder = folder; q.setStateInformation (mb.getData(), (int) mb.getSize());
    check (q.presetName() == mine && ! q.presetChanged() && q.raw ("freeze") < 0.5f && q.settings() == want, "el proyecto recuerda el preset y se abre sin congelar");
    const int n = (int) p.allPresets().size(); const auto start = p.presetName(); for (int i = 0; i < n; ++i) p.stepPreset (1); check (p.presetName() == start && n == (int) presets::factory().size() + 1, "dar la vuelta a la lista", n);
    folder.getChildFile ("roto.json").replaceWithText ("{ nada"); check ((int) p.allPresets().size() == n, "un archivo roto se ignora");
}

// Los presets de autor tienen que sonar exactamente igual que el archivo que guardó su dueño
static void authorTests (const File& dir)
{
    const File mine = dir.getChildFile ("presets-autor"); mine.deleteRecursively(); File (TB_PRESETS_DIR).copyDirectoryTo (mine);
    BounceProcessor l; l.presetFolder = mine; int n = 0;
    auto render = [] (const Preset& f)
    {
        BounceProcessor p; p.setRateAndBufferSizeDetails (44100, 256); p.loadPreset (f); p.prepareToPlay (44100, 256); Random r (7); std::vector<float> o; MidiBuffer m;
        for (int b = 0; b < 1200; ++b) { AudioBuffer<float> a (2, 256); for (int c = 0; c < 2; ++c) for (int i = 0; i < 256; ++i) a.setSample (c, i, b < 60 ? r.nextFloat() * 0.4f - 0.2f : 0.0f); p.processBlock (a, m); for (int c = 0; c < 2; ++c) for (int i = 0; i < 256; ++i) o.push_back (a.getSample (c, i)); }
        return o;
    };
    for (auto& u : l.allPresets()) if (! u.factory) for (auto& f : presets::factory()) if (f.category == "Tadeo" && f.name == u.name) { ++n; const auto x = render (u); check (x == render (f), "Tadeo: " + f.name + " suena igual que el archivo original"); }
    check (n == mine.getNumberOfChildFiles (File::findFiles, "*.json") && n > 0, "Tadeo: estan todos", n);
}

static void sideTests()
{
    for (int mode = 0; mode < 4; ++mode) for (int side = 0; side < 2; ++side)
    {
        BounceProcessor p; p.setRateAndBufferSizeDetails (48000, 256); set (p, "stereo", mode > 0); set (p, "wide", mode == 2); set (p, "link", mode != 3); set (p, side == 0 ? "muteL" : "muteR", 1);
        p.prepareToPlay (48000, 256); double e[2] = {}, d[2] = {};
        AudioBuffer<float> b (2, 256); MidiBuffer m;
        for (int k = 0; k < 500; ++k) { b.clear(); if (k == 0) { b.setSample (0, 0, 1); b.setSample (1, 0, 1); } p.processBlock (b, m); for (int c = 0; c < 2; ++c) for (int i = 0; i < 256; ++i) (k == 0 ? d : e)[c] += std::abs (b.getSample (c, i)); }
        check (d[0] > 0.9 && d[1] > 0.9 && e[1 - side] > 1 && (mode == 0 ? e[side] > 1 : e[side] < 1e-5), String (mode == 0 ? "MONO ignora el silencio" : mode == 1 ? "Normal" : mode == 2 ? "Wide" : "sin Link") + (side ? ", silenciar derecha" : ", silenciar izquierda"), e[side]);
    }
    BounceProcessor p; set (p, "muteR", 1); p.loadPreset (presets::factory()[5]); check (p.raw ("muteR") > 0.5f && ! p.presetChanged(), "los presets no tocan el silencio");
    MemoryBlock mb; p.getStateInformation (mb); BounceProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize()); check (q.raw ("muteR") > 0.5f, "el proyecto guarda el silencio");
}

static void mouseTests (const File& dir)
{
    BounceProcessor p; p.setRateAndBufferSizeDetails (48000, 256); p.prepareToPlay (48000, 256);
    set (p, "wide", 1); set (p, "link", 0); set (p, "duckOn", 1);      // así están activos todos los mandos
    std::unique_ptr<BounceEditor> e (static_cast<BounceEditor*> (p.createEditor()));
    e->addToDesktop (0); e->setTopLeftPosition (0, 0); e->setVisible (true);
    p.presetFolder = dir.getChildFile ("presets-raton"); p.presetFolder.deleteRecursively();
    Mouse m { *e }; m.wait (200);
    auto pill = [&] (const String& text, int n = 0) -> Pill* { Array<Pill*> a; collect<Pill> (*e, a); for (auto* b : a) if (b->getButtonText() == text && n-- == 0) return b; return nullptr; };
    auto press = [&] (const String& text, int n, const char* id) { const float was = p.raw (id); m.click (*pill (text, n)); check (p.raw (id) != was, "pulsar " + text + " cambia " + id, p.raw (id)); };
    const char* syncs[] = { "preSync0", "sync0", "preSync1", "sync1" };
    for (int round = 0; round < 2; ++round) for (int i = 0; i < 4; ++i) press ("Sync", i, syncs[i]);
    const char* inv[] = { "reparto", "balanza", "apertura" };
    for (auto* id : inv) set (p, id, 40);
    m.wait(); for (int i = 0; i < 3; ++i) { m.click (*pill ("Invertir", i)); check (p.raw (inv[i]) == -40, String ("pulsar Invertir da la vuelta a ") + inv[i], p.raw (inv[i])); }
    press ("MONO", 0, "stereo"); press ("STEREO", 0, "stereo"); press ("Normal", 0, "wide"); press ("Wide", 0, "wide"); press ("Link", 0, "link"); press ("Link", 0, "link");
    press ("B", 0, "fbMode"); press ("A", 0, "fbMode"); press ("Apartarse", 0, "duckOn"); press ("Apartarse", 0, "duckOn"); press (String::fromUTF8 ("Nivel automático"), 0, "auto"); press ("5", 0, "steps0"); press ("12", 1, "steps1");
    press ("Izquierda", 0, "muteL"); press ("Izquierda", 0, "muteL"); press ("Derecha", 0, "muteR"); shot (*e, dir.getChildFile ("7-silencio.png")); press ("Derecha", 0, "muteR");
    press ("Congelar", 0, "freeze"); shot (*e, dir.getChildFile ("5-congelado.png")); press ("Congelar", 0, "freeze");
    Array<GlyphPill*> gp; collect<GlyphPill> (*e, gp); check (gp.size() == 3, "barra de presets", gp.size());
    set (p, "reps0", 9); m.click (*pill ("Guardar preset")); Array<SavePanel*> sp; collect<SavePanel> (*e, sp); check (sp[0]->isVisible(), "se abre Guardar preset");
    sp[0]->name.setText ("Prueba", true); m.wait(); shot (*e, dir.getChildFile ("6-guardar.png")); m.click (*pill ("Guardar")); check (! sp[0]->isVisible() && p.userPresetExists ("Prueba") && p.presetName() == "Prueba", "guardar con el raton");
    m.click (*gp[1]); check (p.presetName() == "Inicial", "siguiente preset: " + p.presetName()); m.click (*gp[0]); check (p.presetName() == "Prueba" && p.raw ("reps0") == 9, "preset anterior");
    m.click (*gp[2]); m.wait (150); check (PopupMenu::dismissAllActiveMenus(), "se abre la lista"); m.wait (150);
    set (p, "wide", 1); set (p, "link", 0); set (p, "duckOn", 1); m.wait();
    auto& v = e->view(); const auto h = v.hits[0]; m.click (v, { h.x, v.getHeight() * 0.5f - 12 });
    check (p.mute[h.box][h.tap], "clic en una barra la calla"); p.level[1][3] = 0.4f;
    m.wait(); m.click (*pill ("Restaurar barras")); bool clean = true; for (int k = 0; k < 2; ++k) for (int j = 0; j < 32; ++j) clean &= ! p.mute[k][j] && p.level[k][j] == 1.0f;
    check (clean, "pulsar Restaurar barras");

    // cada deslizador: se coge por cualquier punto del tirador, en los dos extremos, y justo después de mover otro
    Array<Knobless*> ks; collect<Knobless> (*e, ks); int bad = 0, clipped = 0, tries = 0;
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int i = 0; i < 4; ++i) m.click (*pill ("Sync", i));
        for (auto* k : ks)
        {
            if (! k->isShowing()) continue;
            auto& s = k->slider;
            for (Point<float> off : { Point<float> (-5, 0), Point<float> (5, 0), Point<float> (0, -6), Point<float> (0, 6), Point<float> (0, 0) })
                for (bool low : { true, false })
                {
                    s.setValue (low ? s.getMinimum() : s.getMaximum(), sendNotificationSync); m.wait (5);
                    const auto thumb = k->getLocalPoint (&s, Point<float> (s.getPositionOfValue (s.getValue()), s.getHeight() * 0.5f));
                    clipped += ! k->getLocalBounds().toFloat().contains (Rectangle<float> (14, 14).withCentre (thumb));
                    const double was = s.getValue(); m.drag (s, low ? 60.0f : -60.0f, off); ++tries; if (s.getValue() == was) { ++bad; if (bad < 6) std::printf ("       no responde: %s (desvio %g, %g)\n", s.getTitle().toRawUTF8(), off.x, off.y); }
                }
        }
    }
    check (bad == 0, "deslizadores que no responden a la primera, de " + String (tries), bad);
    check (clipped == 0, "tiradores que se dibujan cortados", clipped);

    // escribir un valor y, sin cerrar nada, coger otro mando: tiene que responder al primer intento
    Knobless* pre = nullptr; Knobless* reps = nullptr; for (auto* k : ks) { if (pre == nullptr && k->isShowing() && k->slider.getTitle() == "Pre-delay") pre = k; if (reps == nullptr && k->slider.getTitle() == "Repeticiones") reps = k; }
    m.click (pre->value); check (pre->value.isBeingEdited(), "clic en un valor: se puede escribir");
    if (auto* ed = pre->value.getCurrentTextEditor()) ed->setText ("3", false);
    const double was = reps->slider.getValue(); m.drag (reps->slider, was > 16 ? -50.0f : 50.0f);
    check (reps->slider.getValue() != was, "tras escribir, el siguiente mando responde a la primera"); check (! pre->value.isBeingEdited(), "y el valor escrito queda cerrado", pre->slider.getValue());
    m.click (*pill ("Sync", 1)); e->removeFromDesktop();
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
    presetTests (dir); authorTests (dir); sideTests(); mouseTests (dir);
    std::printf (fails ? "%d pruebas fallan\n" : "Todo correcto\n", fails);
    return fails != 0;
}
