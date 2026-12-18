#pragma once
#include "PluginProcessor.h"
#include "ui/Theme.h"

// El dibujo: las dos cajas con sus repeticiones. Clic = callar; arrastrar = volumen; doble clic = quitar el retoque.
class BoxView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit BoxView (BounceProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void refresh();          // desde el temporizador del editor
    struct Hit { float x; int lane, box, tap; double gain, base; };
    juce::Array<Hit> hits;   // público para las pruebas
private:
    const Hit* find (juce::Point<float>) const;
    void rebuild();
    BounceProcessor& proc;
    tb::Settings shown; bool ready = false;
    tb::Box box[2]; double span = 1; double cursor = -1; bool frozen = false, silent[2] = { false, false };
    std::vector<float> tail[2];
    Hit held {}; bool holding = false, moved = false; float downY = 0;
};

// Un valor que se puede pinchar y escribir. No usa la casilla de JUCE porque, mientras está abierta, se come el clic siguiente.
class ValueBox : public juce::Component
{
public:
    ~ValueBox() override { juce::Desktop::getInstance().removeGlobalMouseListener (this); }
    void setText (const juce::String& t) { if (t != text) { text = t; repaint(); } }
    std::function<void (const juce::String&)> onText;
    bool isBeingEdited() const { return editor != nullptr; }
    juce::TextEditor* getCurrentTextEditor() { return editor.get(); }
    void close (bool keep);
    bool hitTest (int x, int) override;      // solo el texto, no todo el hueco
    void paint (juce::Graphics&) override;
    void resized() override { if (editor != nullptr) editor->setBounds (editorArea()); }
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::Rectangle<int> editorArea() const { return getLocalBounds().removeFromRight (juce::jmin (getWidth(), 110)); }
    juce::String text; std::unique_ptr<juce::TextEditor> editor;
};

class Knobless : public juce::Component     // etiqueta y valor arriba, deslizador fino debajo
{
public:
    Knobless (const juce::String& label, juce::Colour c = theme::acc);
    void attach (juce::AudioProcessorValueTreeState&, const juce::String& id, double resetTo);
    void resized() override;
    void paint (juce::Graphics&) override;
    void setPill (Pill* p) { pill = p; }
    void enablementChanged() override { repaint(); }
    juce::Slider slider;
    ValueBox value;             // clic para escribirlo a mano
    void place (juce::Rectangle<int> r) { setBounds (r.expanded (pad, 0)); }   // el margen deja sitio al tirador en los extremos
private:
    static constexpr int pad = 9;
    void showValue();
    juce::String label; Pill* pill = nullptr;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

// Botón con un dibujo en vez de texto, o con el nombre del preset y una flecha
class GlyphPill : public Pill
{
public:
    enum Kind { previous, next, menu };
    GlyphPill (Kind k, const juce::String& t) : Pill ({}), kind (k) { setTitle (t); setTooltip (t); }
    void setName2 (const juce::String& t) { if (t != text) { text = t; repaint(); } }
    const juce::String& shownText() const { return text; }
protected:
    void paintButton (juce::Graphics&, bool, bool) override;
private:
    Kind kind; juce::String text;
};

// Ventanita para poner nombre al preset. Va dentro del plugin, sin abrir otra ventana.
class SavePanel : public juce::Component
{
public:
    explicit SavePanel (BounceProcessor&);
    void open (const juce::String& suggestion);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override { if (! card().contains (e.getPosition())) setVisible (false); }
    juce::TextEditor name;
private:
    juce::Rectangle<int> card() const { return getLocalBounds().withSizeKeepingCentre (430, 178); }
    void update();
    void save();
    BounceProcessor& proc; Pill ok { "Guardar" }, cancel { "Cancelar" }; juce::String hint; bool error = false;
};

class BounceEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BounceEditor (BounceProcessor&);
    ~BounceEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    static constexpr int W = 1200, H = 696;
    BoxView& view() { return graph; }
    void sync() { timerCallback(); }

private:
    struct Panel : juce::Component { BounceEditor& e; explicit Panel (BounceEditor& o) : e (o) {} void paint (juce::Graphics& g) override { e.paintPanel (g); } };
    struct Side
    {
        Side();
        Knobless preSteps, preMs, reps, steps, ms;
        Pill preSync { "Sync" }, sync { "Sync" };
        juce::OwnedArray<Pill> buttons;
        juce::Rectangle<int> card;
    };
    void timerCallback() override;
    void paintPanel (juce::Graphics&);
    void layoutPanel();
    void setParam (const juce::String& id, float value);
    void toggle (Pill&, const juce::String& id);
    void presetMenu();

    BounceProcessor& proc;
    BounceLookAndFeel lnf;
    Panel panel { *this };
    BoxView graph;
    Side side[2];
    Pill mono { "MONO" }, stereo { "STEREO" }, normal { "Normal" }, wide { "Wide" }, link { "Link" }, muteL { "Izquierda" }, muteR { "Derecha" };
    Pill test { "Nota de prueba" }, clear { "Restaurar barras" };
    Knobless reparto, balanza, anchura, apertura, feedback, duck, mix, tempo;
    Pill invReparto { "Invertir" }, invBalanza { "Invertir" }, invApertura { "Invertir" };
    Pill modeA { "A" }, modeB { "B" }, duckOn { "Apartarse" }, autoLevel, freeze { "Congelar" };
    GlyphPill prev { GlyphPill::previous, "Preset anterior" }, next { GlyphPill::next, "Preset siguiente" }, presetBox { GlyphPill::menu, "Presets" };
    Pill savePill { "Guardar preset" };
    SavePanel savePanel;
    juce::Rectangle<int> formCard, echoCard;
    juce::String info; bool rightOff = false, shownMono = false;
    juce::TooltipWindow tips { this, 600 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BounceEditor)
};
