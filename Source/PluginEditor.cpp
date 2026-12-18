#include "PluginEditor.h"

using namespace juce;
static String u8 (const char* s) { return String::fromUTF8 (s); }
static String timeText (double s)
{
    auto c = [] (double v, int d) { return String (v, d).replaceCharacter ('.', ','); };
    const double m = s * 1000;
    return m <= 0 ? String ("0 ms") : m < 1 ? c (m, 2) + " ms" : m < 10 ? c (m, 1) + " ms" : m < 999.5 ? String (roundToInt (m)) + " ms" : c (s, 2) + " s";
}

// ═════════ dibujo ═════════
static constexpr float kPadX = 18, kTop = 24, kBottom = 24;

void BoxView::refresh()
{
    const auto now = proc.settings();
    if (! ready || ! (now == shown)) { shown = now; ready = true; rebuild(); repaint(); }
    const double age = proc.testSeconds(), c = age >= 0 && age <= span ? age : -1;
    if (c != cursor) { cursor = c; repaint(); }
    const bool f = proc.raw ("freeze") > 0.5f; if (f != frozen) { frozen = f; repaint(); }
    const bool ml = proc.raw ("stereo") > 0.5f && proc.raw ("muteL") > 0.5f, mr = proc.raw ("stereo") > 0.5f && proc.raw ("muteR") > 0.5f;
    if (ml != silent[0] || mr != silent[1]) { silent[0] = ml; silent[1] = mr; repaint(); }
}

void BoxView::rebuild()
{
    auto right = shown; if (shown.link || ! shown.stereo) right.ch[1] = shown.ch[0];
    box[0] = tb::makeBox (shown, 0); box[1] = tb::makeBox (right, 1);
    span = 0;
    for (auto& b : box) span = jmax (span, b.pre + (shown.feedback > 0 ? 3.0 : 1.06) * b.total);

    // colas del feedback: el mismo delay, calculado a grandes rasgos solo para dibujarlo
    const int grid = 3840, cols = 480;
    for (auto& t : tail) t.assign ((size_t) cols, 0.0f);
    if (shown.feedback > 0)
        for (int k = 0; k < 2; ++k)
        {
            if (k == 1 && ! tb::Engine::usesSecond (shown)) continue;
            const auto& b = box[k]; const double rate = grid / span; int d[tb::kMaxTaps];
            for (int j = 0; j < b.n; ++j) d[j] = jmax (1, roundToInt (b.t[j] * rate));
            const int ps = roundToInt (b.pre * rate);
            std::vector<double> w ((size_t) grid);
            auto add = [&] (int i, double l, double r) { i += ps; if (i < grid) { tail[0][(size_t) (i * cols / grid)] += (float) l; tail[1][(size_t) (i * cols / grid)] += (float) r; } };
            if (! shown.ownLoop)
            {
                const double g = b.sum > 0 ? shown.feedback / b.sum : 0;
                w[0] = 1;
                for (int i = 1; i < grid; ++i)
                {
                    double s = 0, l = 0, r = 0;
                    for (int j = 0; j < b.n; ++j) if (i >= d[j]) { const double a = b.v[j] * w[(size_t) (i - d[j])]; s += a; if (i > d[j]) { l += a * b.gl[j]; r += a * b.gr[j]; } }
                    w[(size_t) i] = g * s; add (i, l, r);
                }
            }
            else for (int j = 0; j < b.n; ++j) { double f = shown.feedback; for (int i = 2 * d[j]; i < grid && f > 0.003; i += d[j], f *= shown.feedback) add (i, b.v[j] * f * b.gl[j], b.v[j] * f * b.gr[j]); }
        }
}

void BoxView::paint (Graphics& g)
{
    const auto all = getLocalBounds().toFloat();
    g.setColour (theme::scope); g.fillRoundedRectangle (all, 10);
    g.setColour (theme::line); g.drawRoundedRectangle (all.reduced (0.5f), 10, 1);
    if (! ready) return;
    const bool two = shown.stereo;
    const float x0 = kPadX, w = getWidth() - 2 * kPadX, y0 = kTop, y1 = getHeight() - kBottom, base = two ? (y0 + y1) / 2 : y1, h = (two ? (y1 - y0) / 2 : y1 - y0) - 6;
    const float disp = shown.pingPong() ? 1.0f / MathConstants<float>::sqrt2 : 1.0f;
    auto X = [&] (double t) { return x0 + w * (float) (t / span); };
    hits.clearQuick();

    for (int c = 0; c < (two ? 2 : 1); ++c)
    {
        const auto& b = box[c];
        Rectangle<float> r (X (b.pre), c == 0 ? y0 : base, X (b.pre + b.total) - X (b.pre), c == 0 ? base - y0 : y1 - base);
        g.setColour (theme::panel2.withAlpha (0.75f)); g.fillRect (r);
        g.setColour (theme::faint.withAlpha (0.8f)); g.drawRect (r, 1.0f);
    }
    const double beat = 60.0 / shown.bpm; const float px = w * (float) (beat / span);
    if (px >= 9) for (int i = 1; X (i * beat) <= x0 + w + 0.5f; ++i) { g.setColour (theme::ink.withAlpha (i % 4 ? 0.09f : 0.24f)); g.fillRect (X (i * beat), y0, 1.0f, y1 - y0); }

    for (int c = 0; c < (two ? 2 : 1); ++c)
    {
        auto bar = [&] (float x, float v, float bw) { return Rectangle<float> (x - bw / 2, c == 0 ? base - v * h : base, bw, v * h); };
        const float vis = silent[c] ? 0.22f : 1.0f;
        g.setColour (theme::accSoft.withMultipliedAlpha (vis));
        for (size_t i = 0; i < tail[c].size(); ++i)
            if (tail[c][i] > 0.004f) g.fillRect (bar (x0 + w * ((float) i + 0.5f) / (float) tail[c].size(), jmin (1.0f, tail[c][i] * disp), w / (float) tail[c].size()));
        g.setColour (theme::mute); g.fillRect (bar (x0, 1.0f, 5));
        for (int k = 0; k < (shown.separate() ? 2 : 1); ++k)
        {
            const auto& b = box[k]; const float wide = jlimit (3.0f, 16.0f, w * (float) (b.total / span) / (float) b.n * 0.45f);
            for (int j = 0; j < b.n; ++j)
            {
                double gain = (c == 0 ? b.gl[j] : b.gr[j]) * disp;
                if (! shown.pingPong() && ! shown.separate()) gain = 1;
                if (gain < 0.05) continue;
                const float x = X (b.pre + b.t[j]);
                const double gap = jmin (j > 0 ? b.t[j] - b.t[j - 1] : 1e9, j < b.n - 1 ? b.t[j + 1] - b.t[j] : 1e9);
                const float bw = jlimit (1.5f, wide, w * (float) (gap / span) * 0.7f);
                hits.add ({ x, c, k, j, gain, b.base[j] });
                const bool hot = cursor >= b.pre + b.t[j] && cursor < b.pre + b.t[j] + 0.1;
                if (shown.ch[k].mute[j])
                {
                    Path p; p.addRoundedRectangle (bar (x, (float) (b.base[j] * gain), bw), 2);
                    const float dash[] = { 3, 3 }; Path q; PathStrokeType (1.0f).createDashedStroke (q, p, dash, 2);
                    g.setColour (theme::mute.withMultipliedAlpha (vis)); g.fillPath (q);
                }
                else { g.setColour ((hot ? theme::inkStrong : theme::acc).withMultipliedAlpha (vis)); g.fillRoundedRectangle (bar (x, (float) (b.v[j] * gain), bw), 2); }
            }
        }
    }
    g.setColour (theme::faint); g.fillRect (x0, base - (two ? 0.5f : 0.0f), w, 1.0f);
    if (cursor >= 0) { g.setColour (theme::ink); g.fillRect (X (cursor), y0, 1.0f, y1 - y0); }

    g.setFont (theme::mono (11)); g.setColour (theme::mute);
    const int iw = (int) w, ix = (int) x0;
    g.drawText ("Original", ix, (int) y1 + 5, 100, 14, Justification::left);
    g.drawText (timeText (span), ix + iw - 100, (int) y1 + 5, 100, 14, Justification::right);
    if (two) { g.drawText (silent[0] ? "Izquierda (en silencio)" : "Izquierda", ix + iw - 200, 6, 200, 14, Justification::right); g.drawText (silent[1] ? "Derecha (en silencio)" : "Derecha", ix + iw - 290, (int) y1 + 5, 190, 14, Justification::right); }
    if (frozen)
    {
        g.setColour (Colour (0xff6fc6e8)); g.drawRoundedRectangle (all.reduced (1), 10, 2);
        g.drawText (u8 ("Congelado: se repite lo último que sonó"), ix, 6, iw - 120, 14, Justification::left);
    }
    else g.drawText (u8 ("Clic: callar   Arrastrar: volumen   Doble clic: como estaba"), ix, 6, iw - 120, 14, Justification::left);
}

const BoxView::Hit* BoxView::find (Point<float> p) const
{
    const float base = (kTop + getHeight() - kBottom) / 2; const int lane = shown.stereo && p.y > base ? 1 : 0;
    const Hit* best = nullptr;
    for (auto& h : hits) if (h.lane == lane && std::abs (h.x - p.x) < 12 && (best == nullptr || std::abs (h.x - p.x) < std::abs (best->x - p.x))) best = &h;
    return best;
}
void BoxView::mouseMove (const MouseEvent& e) { setMouseCursor (find (e.position) != nullptr ? MouseCursor::UpDownResizeCursor : MouseCursor::NormalCursor); }
void BoxView::mouseDown (const MouseEvent& e)
{
    holding = false; moved = false;
    if (auto* h = find (e.position)) { held = *h; holding = true; downY = e.position.y; }
}
void BoxView::mouseDrag (const MouseEvent& e)
{
    if (! holding || (! moved && std::abs (e.position.y - downY) < 4)) return;
    moved = true;
    const float y0 = kTop, y1 = getHeight() - kBottom; const bool two = shown.stereo;
    const float base = two ? (y0 + y1) / 2 : y1, h = (two ? (y1 - y0) / 2 : y1 - y0) - 6;
    const double v = jlimit (0.0, 1.0, (double) ((held.lane == 0 ? base - e.position.y : e.position.y - base) / h) / held.gain);
    if (v < 0.02) { proc.mute[held.box][held.tap] = true; proc.level[held.box][held.tap] = 1.0f; }
    else { proc.mute[held.box][held.tap] = false; proc.level[held.box][held.tap] = (float) (v / held.base); }
    refresh();
}
void BoxView::mouseUp (const MouseEvent& e)
{
    if (! holding) return;
    if (! moved)
    {
        auto& m = proc.mute[held.box][held.tap];
        if (e.getNumberOfClicks() >= 2) { m = false; proc.level[held.box][held.tap] = 1.0f; }
        else m = ! m.load();
    }
    holding = false; proc.editsChanged(); refresh();
}

// ═════════ presets ═════════
void GlyphPill::paintButton (Graphics& g, bool over, bool down)
{
    Pill::paintButton (g, over, down);
    auto r = getLocalBounds().toFloat(); Path p;
    g.setColour (theme::ink);
    if (kind == menu)
    {
        g.setFont (theme::font (13.5f)); g.drawText (text, r.reduced (14, 0).withTrimmedRight (18), Justification::centredLeft, true);
        const Point<float> c (r.getRight() - 18, r.getCentreY()); p.startNewSubPath (c.x - 4, c.y - 2); p.lineTo (c.x, c.y + 2.5f); p.lineTo (c.x + 4, c.y - 2);
        g.setColour (theme::mute);
    }
    else { const float d = kind == next ? 1.0f : -1.0f; const auto c = r.getCentre(); p.startNewSubPath (c.x - 2.5f * d, c.y - 5); p.lineTo (c.x + 2.5f * d, c.y); p.lineTo (c.x - 2.5f * d, c.y + 5); }
    g.strokePath (p, PathStrokeType (1.6f));
}

SavePanel::SavePanel (BounceProcessor& p) : proc (p)
{
    name.setFont (theme::font (15)); name.setIndents (10, 8); name.setInputRestrictions (60);
    name.onTextChange = [this] { error = false; update(); };
    name.onReturnKey = [this] { save(); }; name.onEscapeKey = [this] { setVisible (false); };
    ok.onClick = [this] { save(); }; cancel.onClick = [this] { setVisible (false); };
    ok.setOn (true);
    for (Component* c : std::initializer_list<Component*> { &name, &ok, &cancel }) addAndMakeVisible (c);
}
void SavePanel::open (const String& s) { error = false; name.setText (s, false); update(); setVisible (true); toFront (false); name.grabKeyboardFocus(); name.selectAll(); }
void SavePanel::update()
{
    const bool there = name.getText().trim().isNotEmpty() && proc.userPresetExists (name.getText());
    ok.setButtonText (there ? "Reemplazar" : "Guardar");
    if (! error) hint = there ? u8 ("Ya tienes un preset con ese nombre") : u8 ("No guarda Mezcla, Tempo, Congelar ni Silenciar");
    repaint();
}
void SavePanel::save()
{
    using R = BounceProcessor::SaveResult; const auto r = proc.savePreset (name.getText());
    if (r == R::ok) { setVisible (false); return; }
    error = true;
    hint = r == R::badName ? u8 ("Escribe un nombre") : r == R::factoryName ? u8 ("Ese nombre es de un preset de fábrica. Elige otro") : u8 ("No se ha podido escribir en Documentos/The Bouncing");
    repaint();
}
void SavePanel::resized()
{
    auto r = card().reduced (20, 18); r.removeFromTop (34); name.setBounds (r.removeFromTop (36)); r.removeFromTop (30);
    auto b = r.removeFromBottom (30); ok.setBounds (b.removeFromRight (110)); b.removeFromRight (8); cancel.setBounds (b.removeFromRight (100));
}
void SavePanel::paint (Graphics& g)
{
    g.fillAll (Colours::black.withAlpha (0.55f));
    const auto c = card().toFloat(); g.setColour (theme::panel); g.fillRoundedRectangle (c, 10); g.setColour (theme::line); g.drawRoundedRectangle (c.reduced (0.5f), 10, 1);
    g.setColour (theme::inkStrong); g.setFont (theme::title (22)); g.drawText ("Guardar preset", card().reduced (20, 14).removeFromTop (30), Justification::centredLeft);
    g.setColour (error ? theme::accSoft : theme::mute); g.setFont (theme::font (12.5f)); g.drawText (hint, card().reduced (20, 0).withY (name.getBottom() + 6).withHeight (18), Justification::centredLeft);
}

void BounceEditor::presetMenu()
{
    auto all = std::make_shared<std::vector<Preset>> (proc.allPresets());
    PopupMenu m; String cat;
    for (size_t i = 0; i < all->size(); ++i)
    {
        const auto& p = (*all)[i];
        if (p.category != cat) { cat = p.category; m.addSectionHeader (cat); }
        m.addItem ((int) i + 1, p.name, true, p.name == proc.presetName() && p.factory != proc.presetIsMine());
    }
    m.addSeparator();
    const String mine = proc.presetIsMine() ? proc.presetName() : String();
    if (mine.isNotEmpty()) m.addItem (10001, u8 ("Enviar «") + mine + u8 ("» a la papelera"));
    m.addItem (10002, "Abrir la carpeta de presets");
    Component::SafePointer<BounceEditor> me (this);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (presetBox).withMaximumNumColumns (2).withMinimumNumColumns (2), [me, all, mine] (int r)
    {
        if (me == nullptr || r == 0) return;
        if (r == 10001) me->proc.deleteUserPreset (mine);
        else if (r == 10002) { me->proc.presetFolder.createDirectory(); me->proc.presetFolder.revealToUser(); }
        else me->proc.loadPreset ((*all)[(size_t) r - 1]);
    });
}

// ═════════ etiqueta + valor + deslizador ═════════
Knobless::Knobless (const String& l, Colour c) : label (l)
{
    slider.setSliderStyle (Slider::LinearHorizontal);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.getProperties().set ("colour", (int64) c.getARGB());
    slider.setTitle (l);
    slider.onValueChange = [this] { showValue(); };
    setInterceptsMouseClicks (false, true);      // solo responden el deslizador y el valor, no el hueco entre ellos
    addAndMakeVisible (slider);
    value.onText = [this] (const String& t) { if (t.containsAnyOf ("0123456789")) slider.setValue (slider.getValueFromText (t), sendNotificationSync); showValue(); };
    addAndMakeVisible (value);
}
void Knobless::attach (AudioProcessorValueTreeState& s, const String& id, double def)
{
    att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);
    slider.setDoubleClickReturnValue (true, def);
    showValue();
}
void Knobless::showValue() { value.setText (slider.getTextFromValue (slider.getValue())); }
void Knobless::resized()
{
    auto r = getLocalBounds().reduced (pad, 0);
    value.setBounds (r.withTrimmedLeft (r.getWidth() * 35 / 100).withHeight (16));
    if (pill != nullptr) r.removeFromRight (pill->getWidth() + 14);
    slider.setBounds (r.withY (16).withHeight (25).expanded (7, 0));       // 7 = medio tirador
}
void Knobless::paint (Graphics& g)
{
    g.setFont (theme::font (12.5f)); g.setColour (theme::mute.withMultipliedAlpha (isEnabled() ? 1.0f : 0.35f));
    g.drawText (label, pad, 0, getWidth() - 2 * pad, 16, Justification::left);
}

bool ValueBox::hitTest (int x, int) { return editor != nullptr || (isEnabled() && x >= getWidth() - GlyphArrangement::getStringWidthInt (theme::mono (12), text) - 4); }
void ValueBox::paint (Graphics& g)
{
    if (editor != nullptr) return;
    g.setFont (theme::mono (12)); g.setColour (theme::ink.withMultipliedAlpha (isEnabled() ? 1.0f : 0.35f));
    g.drawText (text, getLocalBounds(), Justification::centredRight);
}
void ValueBox::mouseDown (const MouseEvent& e)
{
    if (editor != nullptr)      // clic en cualquier otro sitio: se guarda lo escrito y el clic sigue su camino
    {
        if (! editor->getScreenBounds().contains (e.getScreenPosition())) { Component::SafePointer<ValueBox> me (this); MessageManager::callAsync ([me] { if (me != nullptr) me->close (true); }); }
        return;
    }
    if (e.eventComponent != this) return;
    editor = std::make_unique<TextEditor>();
    editor->setFont (theme::mono (12)); editor->setJustification (Justification::centredRight);
    editor->setBorder ({ 0, 0, 0, 0 }); editor->setIndents (4, 1);
    editor->setText (text, false);
    auto later = [me = Component::SafePointer<ValueBox> (this)] (bool keep) { MessageManager::callAsync ([me, keep] { if (me != nullptr) me->close (keep); }); };
    editor->onReturnKey = [later] { later (true); };
    editor->onEscapeKey = [later] { later (false); };
    editor->onFocusLost = [later] { later (true); };
    addAndMakeVisible (*editor); resized(); repaint();
    editor->grabKeyboardFocus(); editor->selectAll();
    Desktop::getInstance().addGlobalMouseListener (this);
}
void ValueBox::close (bool keep)
{
    if (editor == nullptr) return;
    Desktop::getInstance().removeGlobalMouseListener (this);
    const auto t = editor->getText(); editor.reset(); repaint();
    if (keep && t != text && onText) onText (t);
}

// ═════════ ventana ═════════
static const int kButtons[] = { 1, 2, 3, 4, 5, 6, 8, 12, 16, 32 };

BounceEditor::Side::Side() : preSteps ("Pre-delay"), preMs ("Pre-delay"), reps ("Repeticiones"), steps ("Tiempo total"), ms ("Tiempo total")
{
    for (int v : kButtons) buttons.add (new Pill (String (v)));
}

BounceEditor::BounceEditor (BounceProcessor& p)
    : AudioProcessorEditor (p), proc (p), graph (p), reparto ("Reparto"), balanza ("Balanza"), anchura ("Anchura"), apertura ("Apertura"),
      feedback ("Feedback", theme::accSoft), duck ("Cantidad"), mix ("Mezcla"), tempo ("Tempo"), autoLevel (u8 ("Nivel automático")), savePanel (p)
{
    setLookAndFeel (&lnf);
    LookAndFeel::setDefaultLookAndFeel (&lnf);
    addAndMakeVisible (panel);
    auto& s = p.apvts;
    auto add = [this] (Component& c) { panel.addAndMakeVisible (c); };

    for (auto* b : { &mono, &stereo, &normal, &wide, &link, &muteL, &muteR, &test, &clear, &invReparto, &invBalanza, &invApertura, &modeA, &modeB, &duckOn, &autoLevel, &freeze, &savePill }) add (*b);
    for (auto* b : { &prev, &next, &presetBox }) add (*b);
    add (graph);
    mono.onClick = [this] { setParam ("stereo", 0); };
    stereo.onClick = [this] { setParam ("stereo", 1); };
    normal.onClick = [this] { setParam ("wide", 0); };
    wide.onClick = [this] { setParam ("wide", 1); };
    toggle (link, "link"); toggle (muteL, "muteL"); toggle (muteR, "muteR"); muteL.colour = muteR.colour = theme::accSoft; toggle (duckOn, "duckOn"); toggle (autoLevel, "auto"); toggle (freeze, "freeze");
    freeze.colour = Colour (0xff6fc6e8);
    prev.onClick = [this] { proc.stepPreset (-1); };
    next.onClick = [this] { proc.stepPreset (1); };
    presetBox.onClick = [this] { presetMenu(); };
    savePill.onClick = [this] { savePanel.open (proc.presetIsMine() ? proc.presetName() : String()); };
    modeA.onClick = [this] { setParam ("fbMode", 0); };
    modeB.onClick = [this] { setParam ("fbMode", 1); };
    modeA.colour = modeB.colour = theme::accSoft;
    test.onClick = [this] { proc.testNote(); };
    clear.onClick = [this] { proc.clearEdits(); };
    auto invert = [this] (Pill& b, Knobless& k) { b.onClick = [&k] { k.slider.setValue (-k.slider.getValue(), sendNotificationSync); }; };
    invert (invReparto, reparto); invert (invBalanza, balanza); invert (invApertura, apertura);

    auto knob = [&] (Knobless& k, const String& id, double def, Pill* pill = nullptr) { add (k); k.attach (s, id, def); k.setPill (pill); };
    for (int k = 0; k < 2; ++k)
    {
        auto& d = side[k]; const String n (k);
        add (d.preSync); add (d.sync);
        toggle (d.preSync, "preSync" + n); toggle (d.sync, "sync" + n);
        knob (d.preSteps, "preSteps" + n, 0, &d.preSync); knob (d.preMs, "preMs" + n, 0, &d.preSync);
        knob (d.reps, "reps" + n, 8);
        knob (d.steps, "steps" + n, 16, &d.sync); knob (d.ms, "ms" + n, 2000, &d.sync);
        for (int i = 0; i < d.buttons.size(); ++i) { add (*d.buttons[i]); d.buttons[i]->onClick = [this, n, i] { setParam ("steps" + n, (float) kButtons[i]); }; }
    }
    knob (reparto, "reparto", 0, &invReparto); knob (balanza, "balanza", 0, &invBalanza); knob (anchura, "anchura", 100); knob (apertura, "apertura", 0, &invApertura);
    knob (feedback, "feedback", 0); knob (duck, "duck", 80); knob (mix, "mix", 50); knob (tempo, "tempo", 120);

    modeA.setTooltip (u8 ("Cada repetición lanza la caja entera otra vez"));
    modeB.setTooltip (u8 ("Cada repetición se repite a sí misma, a su propio ritmo"));
    duckOn.setTooltip (u8 ("Los ecos bajan mientras suena el original"));
    autoLevel.setTooltip (u8 ("Baja los ecos solo cuando, al pisarse, suman más que el sonido que entra"));
    muteL.setTooltip (u8 ("Calla los ecos de la izquierda. El original se sigue oyendo")); muteR.setTooltip (u8 ("Calla los ecos de la derecha. El original se sigue oyendo"));
    freeze.setTooltip (u8 ("Repite sin fin lo último que han sonado los ecos. Mientras, lo que toques se oye pero no genera ecos"));
    clear.setTooltip (u8 ("Devuelve las barras del dibujo a la diagonal de la balanza. No cambia los demás mandos"));
    link.setTooltip (u8 ("La izquierda manda en los dos lados"));

    panel.addChildComponent (savePanel);
    layoutPanel();
    timerCallback();
    setResizable (true, true);
    setResizeLimits (W * 8 / 10, H * 8 / 10, W * 2, H * 2);
    getConstrainer()->setFixedAspectRatio ((double) W / H);
    setSize (W * 9 / 10, H * 9 / 10);
    startTimerHz (30);
}

BounceEditor::~BounceEditor()
{
    stopTimer();
    if (&LookAndFeel::getDefaultLookAndFeel() == &lnf) LookAndFeel::setDefaultLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void BounceEditor::setParam (const String& id, float v)
{
    auto* p = proc.apvts.getParameter (id);
    p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (v)); p->endChangeGesture();
}
void BounceEditor::toggle (Pill& b, const String& id) { b.onClick = [this, id] { setParam (id, proc.raw (id.toRawUTF8()) > 0.5f ? 0.0f : 1.0f); }; }

void BounceEditor::paint (Graphics& g) { g.fillAll (theme::bg); }
void BounceEditor::resized()
{
    panel.setBounds (0, 0, W, H);
    panel.setTransform (AffineTransform::scale ((float) getWidth() / W, (float) getHeight() / H));
}

void BounceEditor::layoutPanel()
{
    const int m = 18;
    int x = 250, y = 17, h = 30;
    auto put = [&] (Component& c, int w, int gap = 6) { c.setBounds (x, y, w, h); x += w + gap; };
    put (mono, 78); put (stereo, 86, 22); put (normal, 78); put (wide, 70); put (link, 64, 98); put (muteL, 88); put (muteR, 80);
    tempo.place ({ W - m - 130, 11, 130, 40 });
    x = m; y = 60;
    put (prev, 34, 4); put (presetBox, 300, 4); put (next, 34, 10); put (savePill, 126);
    x = W - m - 126; put (test, 126);
    x = W - m - 126 - 8 - 130; put (clear, 130);
    savePanel.setBounds (0, 0, W, H);

    graph.setBounds (m, 104, W - 2 * m, 290);

    const int top = 432, cw = (W - 2 * m - 3 * 12) / 4, ch = H - top - m;
    auto card = [&] (int i) { return Rectangle<int> (m + i * (cw + 12), top, cw, ch); };
    side[0].card = card (0); side[1].card = card (1); formCard = card (2); echoCard = card (3);
    const int row = 49;
    auto inner = [&] (Rectangle<int> c) { return c.reduced (16, 0).withTrimmedTop (48); };
    auto pillAt = [] (Pill& b, Rectangle<int> r, int w) { b.setBounds (r.getRight() - w, r.getY() + 17, w, 23); };

    for (auto& d : side)
    {
        auto r = inner (d.card);
        auto a = r.removeFromTop (row); pillAt (d.preSync, a, 50); d.preSteps.place (a); d.preMs.place (a);
        d.reps.place (r.removeFromTop (row));
        a = r.removeFromTop (row); pillAt (d.sync, a, 50); d.steps.place (a); d.ms.place (a);
        auto b = r.removeFromTop (26).withTrimmedTop (0); const int n = d.buttons.size();
        for (int i = 0; i < n; ++i) { const int l = b.getX() + i * (b.getWidth() + 3) / n, e = b.getX() + (i + 1) * (b.getWidth() + 3) / n; d.buttons[i]->setBounds (l, b.getY(), e - l - 3, 24); }
    }
    auto r = inner (formCard);
    auto a = r.removeFromTop (row); pillAt (invReparto, a, 68); reparto.place (a);
    a = r.removeFromTop (row); pillAt (invBalanza, a, 68); balanza.place (a);
    a = r.removeFromTop (row); pillAt (invApertura, a, 68); apertura.place (a);
    anchura.place (r.removeFromTop (row));

    r = inner (echoCard);
    a = r.removeFromTop (row); feedback.place (a.withTrimmedRight (84)); modeB.setBounds (a.getRight() - 34, a.getY() + 10, 34, 26); modeA.setBounds (a.getRight() - 72, a.getY() + 10, 34, 26);
    a = r.removeFromTop (row); duckOn.setBounds (a.getX(), a.getY() + 10, 92, 26); duck.place (a.withTrimmedLeft (106));
    mix.place (r.removeFromTop (row));
    a = r.removeFromTop (row).withTrimmedTop (8).withHeight (26); autoLevel.setBounds (a.removeFromLeft (132)); freeze.setBounds (a.withTrimmedLeft (8));
    for (auto* k : { &reparto, &balanza, &apertura }) k->resized();
    for (auto* b : { &invReparto, &invBalanza, &invApertura, &side[0].preSync, &side[0].sync, &side[1].preSync, &side[1].sync }) b->toFront (false);
    for (auto& d : side) for (auto* k : { &d.preSteps, &d.preMs, &d.steps, &d.ms }) k->resized();
}

void BounceEditor::paintPanel (Graphics& g)
{
    g.fillAll (theme::bg);
    g.setColour (theme::inkStrong); g.setFont (theme::title (31)); g.drawText ("The Bouncing", 18, 12, 230, 40, Justification::centredLeft);
    g.setColour (theme::faint); g.setFont (theme::mono (11)); g.drawText (TB_VERSION, 164, 27, 60, 14, Justification::left);
    g.setColour (theme::mute.withMultipliedAlpha (proc.raw ("stereo") > 0.5f ? 1.0f : 0.4f)); g.setFont (theme::font (12.5f));
    g.drawText ("Silenciar", muteL.getX() - 90, muteL.getY(), 80, muteL.getHeight(), Justification::centredRight);
    if (! tempo.isVisible())
    {
        auto r = tempo.getBounds().reduced (9, 0);
        g.setColour (theme::mute); g.setFont (theme::font (12.5f)); g.drawText ("Tempo del DAW", r.translated (0, -2).removeFromTop (20), Justification::right);
        g.setColour (theme::ink); g.setFont (theme::mono (13)); g.drawText (String (proc.bpm(), 2).replaceCharacter ('.', ','), r.translated (0, -2).removeFromBottom (20), Justification::right);
    }
    g.setColour (theme::ink); g.setFont (theme::mono (12)); g.drawText (info, 22, 401, W - 44, 18, Justification::left);
    const bool sep = proc.raw ("stereo") > 0.5f && proc.raw ("link") < 0.5f, st = proc.raw ("stereo") > 0.5f;
    auto card = [&] (Rectangle<int> r, const String& t, bool on = true)
    {
        g.setColour (theme::panel); g.fillRoundedRectangle (r.toFloat(), 10);
        g.setColour (theme::lineSoft); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 10, 1);
        g.setColour (theme::inkStrong.withMultipliedAlpha (on ? 1.0f : 0.4f)); g.setFont (theme::title (21)); g.drawText (t, r.getX() + 16, r.getY() + 11, r.getWidth() - 32, 26, Justification::left);
    };
    card (side[0].card, sep ? "Izquierda" : st ? "Izquierda y derecha" : "Caja");
    card (side[1].card, "Derecha", sep);
    card (formCard, "Forma"); card (echoCard, "Ecos");
    if (! sep) { g.setColour (theme::mute); g.setFont (theme::font (12)); g.drawText (st ? "Link encendido" : "Solo en STEREO", side[1].card.getX() + 16, side[1].card.getY() + 16, side[1].card.getWidth() - 32, 18, Justification::right); }
}

void BounceEditor::timerCallback()
{
    const auto s = proc.settings();
    graph.refresh();
    mono.setOn (! s.stereo); stereo.setOn (s.stereo); normal.setOn (! s.wide); wide.setOn (s.wide); link.setOn (s.link);
    muteL.setOn (proc.raw ("muteL") > 0.5f); muteR.setOn (proc.raw ("muteR") > 0.5f);
    for (auto* b : { &normal, &wide, &link, &muteL, &muteR }) b->setEnabled (s.stereo);
    modeA.setOn (! s.ownLoop); modeB.setOn (s.ownLoop);
    const bool dk = proc.raw ("duckOn") > 0.5f; duckOn.setOn (dk); duck.setEnabled (dk); autoLevel.setOn (s.autoLevel); freeze.setOn (proc.raw ("freeze") > 0.5f);
    presetBox.setName2 ((proc.presetName().isEmpty() ? String ("Sin guardar") : proc.presetName()) + (proc.presetChanged() ? " *" : ""));
    bool edited = false; for (auto& c : s.ch) for (int j = 0; j < tb::kMaxTaps; ++j) edited = edited || c.mute[j] || std::abs (c.level[j] - 1.0f) > 1e-4f;
    clear.setEnabled (edited);
    const bool sep = s.separate();
    for (int k = 0; k < 2; ++k)
    {
        auto& d = side[k]; const auto& c = s.ch[k]; const bool on = k == 0 || sep;
        d.preSync.setOn (c.preSync); d.sync.setOn (c.sync);
        d.preSteps.setVisible (c.preSync); d.preMs.setVisible (! c.preSync); d.steps.setVisible (c.sync); d.ms.setVisible (! c.sync);
        for (int i = 0; i < d.buttons.size(); ++i) { d.buttons[i]->setVisible (c.sync); d.buttons[i]->setOn (roundToInt (c.steps) == kButtons[i]); d.buttons[i]->setEnabled (on); }
        for (Component* x : std::initializer_list<Component*> { &d.preSteps, &d.preMs, &d.reps, &d.steps, &d.ms, &d.preSync, &d.sync }) x->setEnabled (on);
    }
    for (Component* x : std::initializer_list<Component*> { &anchura, &apertura, &invApertura }) x->setEnabled (s.pingPong());
    const bool host = proc.hasHostTempo();
    if (tempo.isVisible() == host) { tempo.setVisible (! host); panel.repaint(); }

    auto line = [&] (int k)
    {
        auto q = s; if (! sep) q.ch[1] = q.ch[0];
        const auto b = tb::makeBox (q, k); const auto& c = q.ch[k];
        String t = b.n == 1 ? String ("un solo eco") : s.reparto == 0 ? "un eco cada " + timeText (b.minGap) : "huecos de " + timeText (b.minGap) + " a " + timeText (b.maxGap);
        if (b.n > 1 && s.reparto == 0 && c.sync) { const double v = std::round (b.minGap / tb::stepSeconds (s.bpm) * 100) / 100; t << " (" << String (v).replaceCharacter ('.', ',') << (v == 1 ? " semicorchea)" : " semicorcheas)"); }
        t << u8 (" · el último a los ") << timeText (b.pre + b.total);
        if (c.sync && c.steps * tb::stepSeconds (s.bpm) > tb::kMaxSeconds) t << " (tope: 10 s)";
        return t;
    };
    String t = sep ? "Izq.: " + line (0) + "     Der.: " + line (1) : line (0).substring (0, 1).toUpperCase() + line (0).substring (1);
    if (sep && s.wide && s.ch[1].reps == 1) t << u8 (" · en Wide, con una repetición la derecha calla");
    if (t != info || rightOff == sep || mono.isOn() != shownMono) { info = t; rightOff = ! sep; shownMono = mono.isOn(); panel.repaint(); }
}
