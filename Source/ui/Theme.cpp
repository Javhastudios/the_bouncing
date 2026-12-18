#include "Theme.h"
#include "BounceFonts.h"

using namespace juce;

namespace
{
Typeface::Ptr load (const char* data, int size) { return Typeface::createSystemTypefaceFor (data, (size_t) size); }
Typeface::Ptr interR() { static auto t = load (BounceFonts::InterRegular_ttf, BounceFonts::InterRegular_ttfSize); return t; }
Typeface::Ptr interM() { static auto t = load (BounceFonts::InterMedium_ttf, BounceFonts::InterMedium_ttfSize); return t; }
Typeface::Ptr monoR() { static auto t = load (BounceFonts::JetBrainsMonoRegular_ttf, BounceFonts::JetBrainsMonoRegular_ttfSize); return t; }
Typeface::Ptr serifM() { static auto t = load (BounceFonts::CormorantGaramondMedium_ttf, BounceFonts::CormorantGaramondMedium_ttfSize); return t; }
} // namespace

Font theme::font (float size, bool bold) { return Font (FontOptions (bold ? interM() : interR()).withHeight (size)); }
Font theme::mono (float size) { return Font (FontOptions (monoR()).withHeight (size)); }
Font theme::title (float size) { return Font (FontOptions (serifM()).withHeight (size)); }

// ───────── pastillas ─────────
void Pill::paintButton (Graphics& g, bool highlighted, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    if (down) r = r.reduced (1.0f);
    Colour fill = Colours::transparentBlack, outline = theme::line, txt = theme::ink;
    if (on) { fill = colour.withAlpha (0.18f); outline = colour; txt = theme::inkStrong; }
    else if (highlighted && isEnabled()) fill = theme::panel2;
    const float a = isEnabled() ? 1.0f : 0.4f;
    g.setColour (fill.withMultipliedAlpha (a)); g.fillRoundedRectangle (r, 7.0f);
    g.setColour (outline.withMultipliedAlpha (a)); g.drawRoundedRectangle (r, 7.0f, 1.0f);
    auto tr = getLocalBounds().reduced (getWidth() < 60 ? 2 : 8, 0);
    if (dot)
    {
        const float d = 7.0f;
        auto c = Rectangle<float> ((float) tr.getX(), getHeight() * 0.5f - d / 2, d, d);
        g.setColour (dotOn ? colour : colour.withAlpha (0.22f)); g.fillEllipse (c);
        tr.removeFromLeft (13);
    }
    g.setColour (txt.withMultipliedAlpha (a));
    g.setFont (theme::font (getWidth() < 60 ? 11.5f : 13.0f, on));
    g.drawText (getButtonText(), tr, dot ? Justification::centredLeft : Justification::centred, true);
}

// ───────── aspecto general ─────────
BounceLookAndFeel::BounceLookAndFeel()
{
    using namespace theme;
    setColour (ResizableWindow::backgroundColourId, bg);
    setColour (DocumentWindow::textColourId, ink);
    setColour (PopupMenu::backgroundColourId, panel2);
    setColour (PopupMenu::textColourId, ink);
    setColour (PopupMenu::highlightedBackgroundColourId, acc.withAlpha (0.22f));
    setColour (PopupMenu::highlightedTextColourId, inkStrong);
    setColour (PopupMenu::headerTextColourId, mute);
    setColour (ComboBox::textColourId, ink);
    setColour (ComboBox::backgroundColourId, panel2);
    setColour (ComboBox::outlineColourId, line);
    setColour (ComboBox::arrowColourId, mute);
    setColour (Label::textColourId, ink);
    setColour (ScrollBar::thumbColourId, line);
    setColour (TooltipWindow::backgroundColourId, panel2);
    setColour (TooltipWindow::textColourId, ink);
    setColour (TooltipWindow::outlineColourId, line);
    setColour (AlertWindow::backgroundColourId, panel);
    setColour (AlertWindow::textColourId, ink);
    setColour (AlertWindow::outlineColourId, line);
    setColour (TextButton::buttonColourId, panel2);
    setColour (TextButton::buttonOnColourId, acc);
    setColour (TextButton::textColourOffId, ink);
    setColour (TextButton::textColourOnId, inkStrong);
    setColour (ToggleButton::textColourId, ink);
    setColour (ToggleButton::tickColourId, inkStrong);
    setColour (ToggleButton::tickDisabledColourId, mute);
    setColour (TextEditor::backgroundColourId, panel2);
    setColour (TextEditor::textColourId, ink);
    setColour (TextEditor::outlineColourId, line);
    setColour (TextEditor::focusedOutlineColourId, acc);
    setColour (TextEditor::highlightColourId, acc.withAlpha (0.35f));
    setColour (CaretComponent::caretColourId, ink);
    setColour (ListBox::backgroundColourId, scope);
    setColour (ListBox::outlineColourId, line);
    setColour (ListBox::textColourId, ink);
    setColour (Slider::thumbColourId, ink);
    setColour (Slider::trackColourId, acc);
    setColour (Slider::backgroundColourId, line);
    setColour (Slider::textBoxTextColourId, ink);
    setColour (Slider::textBoxBackgroundColourId, panel2);
    setColour (Slider::textBoxOutlineColourId, line);
    setColour (DirectoryContentsDisplayComponent::highlightColourId, acc.withAlpha (0.3f));
    setColour (DirectoryContentsDisplayComponent::textColourId, ink);
    setColour (FileChooserDialogBox::titleTextColourId, ink);
    // esquema de colores de LookAndFeel_V4 (lo usan las piezas que no dibujamos a mano)
    getCurrentColourScheme() = ColourScheme (bg, panel, panel2, line, ink, acc, inkStrong, panel2, ink);
}

Typeface::Ptr BounceLookAndFeel::getTypefaceForFont (const Font& f)
{
    // cualquier texto sin fuente propia (menús, diálogos, ventana de ajustes) usa Inter
    const auto name = f.getTypefaceName();
    if (name == Font::getDefaultMonospacedFontName()) return monoR();
    if (name == Font::getDefaultSansSerifFontName() || name == Font::getDefaultSerifFontName() || name.isEmpty())
        return f.isBold() ? interM() : interR();
    return LookAndFeel_V4::getTypefaceForFont (f);
}

void BounceLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int width, int height, float sliderPos, float, float,
                                       Slider::SliderStyle, Slider& s)
{
    const float cy = y + height * 0.5f, th = 3.0f;
    const auto c = s.getProperties().contains ("colour") ? Colour ((uint32) (int64) s.getProperties()["colour"]) : theme::acc;
    g.setColour (theme::line);
    g.fillRoundedRectangle ((float) x, cy - th / 2, (float) width, th, th / 2);
    g.setColour (c.withMultipliedAlpha (s.isEnabled() ? 1.0f : 0.4f));
    g.fillRoundedRectangle ((float) x, cy - th / 2, sliderPos - x, th, th / 2);
    g.setColour (s.isEnabled() ? theme::ink : theme::mute);
    g.fillEllipse (sliderPos - 6.5f, cy - 6.5f, 13, 13);
    g.setColour (theme::bg.withAlpha (0.6f));
    g.drawEllipse (sliderPos - 6.5f, cy - 6.5f, 13, 13, 1.0f);
}

void BounceLookAndFeel::drawComboBox (Graphics& g, int width, int height, bool, int, int, int, int, ComboBox& box)
{
    auto r = Rectangle<float> (0, 0, (float) width, (float) height).reduced (0.5f);
    g.setColour (theme::panel2); g.fillRoundedRectangle (r, 7.0f);
    g.setColour (box.hasKeyboardFocus (false) ? theme::mute : theme::line); g.drawRoundedRectangle (r, 7.0f, 1.0f);
    Path arrow;
    const float ax = (float) width - 13, ay = height * 0.5f;
    arrow.startNewSubPath (ax - 4, ay - 2); arrow.lineTo (ax, ay + 2); arrow.lineTo (ax + 4, ay - 2);
    g.setColour (box.findColour (ComboBox::arrowColourId)); g.strokePath (arrow, PathStrokeType (1.4f));
}

void BounceLookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (4, 0, box.getWidth() - 22, box.getHeight());
    label.setFont (getComboBoxFont (box));
}

void BounceLookAndFeel::drawTickBox (Graphics& g, Component&, float x, float y, float w, float h, bool ticked, bool isEnabled,
                                  bool highlighted, bool)
{
    const float s = std::min ({ w, h, 14.0f });
    auto r = Rectangle<float> (x + (w - s) / 2, y + (h - s) / 2, s, s);
    const float a = isEnabled ? 1.0f : 0.4f;
    if (ticked)
    {
        g.setColour (theme::acc.withMultipliedAlpha (a)); g.fillRoundedRectangle (r, 3.0f);
        Path tick;
        tick.startNewSubPath (r.getX() + s * 0.22f, r.getCentreY());
        tick.lineTo (r.getX() + s * 0.42f, r.getBottom() - s * 0.26f);
        tick.lineTo (r.getRight() - s * 0.22f, r.getY() + s * 0.26f);
        g.setColour (theme::inkStrong.withMultipliedAlpha (a)); g.strokePath (tick, PathStrokeType (1.7f));
    }
    else
    {
        g.setColour (theme::panel2.withMultipliedAlpha (a)); g.fillRoundedRectangle (r, 3.0f);
        g.setColour ((highlighted ? theme::mute : theme::line).withMultipliedAlpha (a)); g.drawRoundedRectangle (r, 3.0f, 1.0f);
    }
}

void BounceLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool highlighted, bool down)
{
    const float box = 14.0f;
    drawTickBox (g, b, 1.0f, (b.getHeight() - box) * 0.5f, box, box, b.getToggleState(), b.isEnabled(), highlighted, down);
    g.setColour (theme::ink.withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.4f));
    g.setFont (theme::font (13.0f));
    g.drawText (b.getButtonText(), Rectangle<int> ((int) box + 8, 0, b.getWidth() - (int) box - 8, b.getHeight()), Justification::centredLeft, true);
}

void BounceLookAndFeel::drawPopupMenuBackground (Graphics& g, int width, int height)
{
    g.fillAll (theme::panel2);
    g.setColour (theme::line);
    g.drawRect (0, 0, width, height, 1);
}

// ───────── botones normales: pastilla como las del instrumento ─────────
void BounceLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    if (down) r = r.reduced (0.5f);
    const bool on = b.getToggleState();
    const float a = b.isEnabled() ? 1.0f : 0.4f;
    Colour fill = Colours::transparentBlack, outline = theme::line;
    if (on) { fill = theme::acc.withAlpha (0.18f); outline = theme::acc; }
    else if (highlighted) fill = theme::panel2;
    g.setColour (fill.withMultipliedAlpha (a)); g.fillRoundedRectangle (r, 7.0f);
    g.setColour (outline.withMultipliedAlpha (a)); g.drawRoundedRectangle (r, 7.0f, 1.0f);
}

void BounceLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour ((b.getToggleState() ? theme::inkStrong : theme::ink).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.4f));
    g.drawText (b.getButtonText(), b.getLocalBounds().reduced (6, 0), Justification::centred, true);
}

// ───────── barra de la ventana de la aplicación ─────────
void BounceLookAndFeel::drawDocumentWindowTitleBar (DocumentWindow& w, Graphics& g, int width, int height, int, int, const Image*, bool)
{
    g.setColour (theme::bg); g.fillRect (0, 0, width, height);
    g.setColour (theme::lineSoft); g.drawHorizontalLine (height - 1, 0.0f, (float) width);
    g.setColour (w.isActiveWindow() ? theme::mute : theme::faint);
    g.setFont (theme::font (13.0f, true));
    g.drawText (w.getName(), 0, 0, width, height, Justification::centred, true);
}

namespace
{
// botones de la ventana: círculos discretos que se colorean al pasar el ratón
class WinButton : public Button
{
public:
    explicit WinButton (int t) : Button (t == DocumentWindow::closeButton ? "close" : t == DocumentWindow::minimiseButton ? "minimise" : "maximise"), type (t) {}
    void paintButton (Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().withSizeKeepingCentre (12.0f, 12.0f);
        const Colour hot = type == DocumentWindow::closeButton ? theme::acc : theme::mute;
        g.setColour (over || down ? hot : theme::line); g.fillEllipse (r);
        if (over || down)
        {
            g.setColour (theme::bg);
            auto c = r.reduced (3.5f);
            if (type == DocumentWindow::closeButton) { g.drawLine ({ c.getTopLeft(), c.getBottomRight() }, 1.3f); g.drawLine ({ c.getBottomLeft(), c.getTopRight() }, 1.3f); }
            else if (type == DocumentWindow::minimiseButton) g.drawLine (c.getX(), c.getCentreY(), c.getRight(), c.getCentreY(), 1.3f);
            else g.drawRect (c, 1.2f);
        }
    }
private:
    int type;
};
} // namespace

Button* BounceLookAndFeel::createDocumentWindowButton (int buttonType) { return new WinButton (buttonType); }

void BounceLookAndFeel::positionDocumentWindowButtons (DocumentWindow&, int titleBarX, int titleBarY, int titleBarW, int titleBarH,
                                                    Button* minimise, Button* maximise, Button* close, bool)
{
    // a la derecha, en el orden cerrar · minimizar · maximizar contado desde el borde
    const int s = titleBarH, y = titleBarY;
    int x = titleBarX + titleBarW - s - 4;
    for (auto* b : { close, maximise, minimise })
        if (b != nullptr) { b->setBounds (x, y, s, s); x -= s - 2; }
}

void BounceLookAndFeel::drawAlertBox (Graphics& g, AlertWindow& a, const Rectangle<int>& textArea, TextLayout& layout)
{
    auto r = a.getLocalBounds().toFloat();
    g.setColour (theme::panel); g.fillRoundedRectangle (r, 10.0f);
    g.setColour (theme::line); g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);
    layout.draw (g, textArea.toFloat());
}

void BounceLookAndFeel::drawScrollbar (Graphics& g, ScrollBar&, int x, int y, int width, int height, bool vertical,
                                    int thumbStart, int thumbSize, bool over, bool down)
{
    Rectangle<float> t = vertical ? Rectangle<float> ((float) x + width * 0.3f, (float) thumbStart, width * 0.4f, (float) thumbSize)
                                  : Rectangle<float> ((float) thumbStart, (float) y + height * 0.3f, (float) thumbSize, height * 0.4f);
    g.setColour (over || down ? theme::mute : theme::line);
    g.fillRoundedRectangle (t, std::min (t.getWidth(), t.getHeight()) * 0.5f);
}

void BounceLookAndFeel::fillTextEditorBackground (Graphics& g, int width, int height, TextEditor&)
{
    g.setColour (theme::panel2); g.fillRoundedRectangle (0, 0, (float) width, (float) height, 6.0f);
}

void BounceLookAndFeel::drawTextEditorOutline (Graphics& g, int width, int height, TextEditor& t)
{
    g.setColour (t.hasKeyboardFocus (true) ? theme::acc : theme::line);
    g.drawRoundedRectangle (0.5f, 0.5f, width - 1.0f, height - 1.0f, 6.0f, 1.0f);
}
