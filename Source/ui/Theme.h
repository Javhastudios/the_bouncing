// Aspecto de The Bouncing: grafito y marfil (la base de Atmosferas), azul para las repeticiones y naranja para el feedback.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace theme
{
using juce::Colour;
// ── paleta ──
inline const Colour bg { 0xff121214 };        // fondo general
inline const Colour panel { 0xff19191c };     // tarjetas
inline const Colour panel2 { 0xff222226 };    // controles (desplegables, campos)
inline const Colour line { 0xff2c2c30 };      // bordes
inline const Colour lineSoft { 0xff232327 };  // bordes suaves
inline const Colour scope { 0xff0c0c0e };     // fondo de las gráficas
inline const Colour ink { 0xffece9e2 };       // texto principal (marfil)
inline const Colour inkStrong { 0xfff4f1ea }; // títulos
inline const Colour mute { 0xff8d8a84 };      // texto secundario
inline const Colour faint { 0xff5f5c57 };     // texto tenue
inline const Colour acc { 0xff3d7fe0 };       // azul: las repeticiones
inline const Colour accHover { 0xff2f66b8 };
inline const Colour accSoft { 0xffe06a3a };   // naranja: el feedback
inline const Colour keyWhite { 0xffe9e5dc };  // teclado
inline const Colour keyBlack { 0xff1b1b1e };

// ── tipografías (incluidas en el plugin) ──
juce::Font font (float size, bool bold = false); // Inter 400 / 500
juce::Font mono (float size);                     // JetBrains Mono
juce::Font title (float size);                    // Cormorant Garamond 500
} // namespace theme

class Pill : public juce::Button
{
public:
    explicit Pill (const juce::String& t) : juce::Button (t) {}
    void setOn (bool v) { if (on != v) { on = v; repaint(); } }
    bool isOn() const { return on; }
    juce::Colour colour = theme::acc;
    bool dot = false; bool dotOn = false;

protected:
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    bool on = false;
};

class BounceLookAndFeel : public juce::LookAndFeel_V4
{
public:
    BounceLookAndFeel();
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;

    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos, float minSliderPos,
                           float maxSliderPos, juce::Slider::SliderStyle, juce::Slider&) override;
    int getSliderThumbRadius (juce::Slider&) override { return 7; }
    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown, int buttonX, int buttonY, int buttonW,
                       int buttonH, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return theme::font (13.0f); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawTickBox (juce::Graphics&, juce::Component&, float x, float y, float w, float h, bool ticked, bool isEnabled,
                      bool highlighted, bool down) override;
    juce::Font getPopupMenuFont() override { return theme::font (14.0f); }
    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;

    // botones normales (el de opciones de la app, "Test", "Bluetooth MIDI", los de los diálogos)
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return theme::font (13.0f, true); }
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;

    // ventana de la aplicación y diálogos
    void drawDocumentWindowTitleBar (juce::DocumentWindow&, juce::Graphics&, int w, int h, int titleSpaceX, int titleSpaceW,
                                     const juce::Image* icon, bool drawTitleTextOnLeft) override;
    juce::Button* createDocumentWindowButton (int buttonType) override;
    void positionDocumentWindowButtons (juce::DocumentWindow&, int titleBarX, int titleBarY, int titleBarW, int titleBarH,
                                        juce::Button* minimise, juce::Button* maximise, juce::Button* close,
                                        bool positionTitleBarButtonsOnLeft) override;
    void drawResizableWindowBorder (juce::Graphics&, int, int, const juce::BorderSize<int>&, juce::ResizableWindow&) override {}
    void drawAlertBox (juce::Graphics&, juce::AlertWindow&, const juce::Rectangle<int>& textArea, juce::TextLayout&) override;
    juce::Font getAlertWindowTitleFont() override { return theme::title (22.0f); }
    juce::Font getAlertWindowMessageFont() override { return theme::font (14.0f); }
    juce::Font getAlertWindowFont() override { return theme::font (13.0f); }
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int width, int height, bool isScrollbarVertical,
                        int thumbStartPosition, int thumbSize, bool isMouseOver, bool isMouseDown) override;
    void fillTextEditorBackground (juce::Graphics&, int width, int height, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int width, int height, juce::TextEditor&) override;
};
