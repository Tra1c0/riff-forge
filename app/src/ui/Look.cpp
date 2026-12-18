#include "ui/Look.h"

#include "ui/Widgets.h"

#include <functional>
#include <map>
#include <mutex>

namespace riffapp
{
namespace
{
// Segoe UI exists on every Windows. Elsewhere (Linux build for tests and screenshots) it is missing and JUCE
// would draw no text at all, so fall back to the system sans serif and its nearest styles.
juce::String findFamily (const juce::String& wanted)
{
    const auto names = juce::Font::findAllTypefaceNames();
    if (names.contains (wanted))
        return wanted;
    // getDefaultSansSerifFontName() is only a placeholder name; a concrete family is needed here.
    for (const juce::String candidate : { "Noto Sans", "DejaVu Sans", "Liberation Sans", "Inter", "FreeSans" })
        if (names.contains (candidate))
            return candidate;
    return names.isEmpty() ? wanted : names[0];
}

juce::String findStyle (const juce::String& family, bool strong)
{
    const auto styles = juce::Font::findAllTypefaceStyles (family);
    static constexpr const char* strongStyles[] = { "Semibold", "SemiBold", "Bold" };
    static constexpr const char* plainStyles[] = { "Regular", "Book", "Normal" };
    for (const char* s : strong ? strongStyles : plainStyles)
        if (styles.contains (s))
            return s;
    return styles.isEmpty() ? juce::String ("Regular") : styles[0];
}

// Typeface lists are costly to query, so each answer is kept. std::string keys avoid juce::String objects
// that outlive the JUCE instance in tests.
std::string cached (const std::string& key, const std::function<juce::String()>& find)
{
    static std::mutex lock;
    static std::map<std::string, std::string> cache;
    const std::scoped_lock guard (lock);
    if (const auto it = cache.find (key); it != cache.end())
        return it->second;
    return cache[key] = find().toStdString();
}

juce::String installedFamily (const juce::String& wanted)
{
    return juce::String (cached ("family:" + wanted.toStdString(), [&] { return findFamily (wanted); }));
}

juce::String installedStyle (const juce::String& family, bool strong)
{
    return juce::String (cached ("style:" + family.toStdString() + (strong ? ":1" : ":0"), [&] { return findStyle (family, strong); }));
}
} // namespace

juce::String Style::resolvedFontName() const
{
    return installedFamily (fontName);
}

juce::Font Style::font (float size, bool strong) const
{
    const auto family = resolvedFontName();
    return juce::Font (juce::FontOptions().withName (family).withStyle (installedStyle (family, strong)).withPointHeight (size));
}

int textWidth (const juce::Font& font, const juce::String& text)
{
    return juce::GlyphArrangement::getStringWidthInt (font, text);
}

const Style& Look::of (const juce::Component& c)
{
    static const Style fallback;
    const auto* look = dynamic_cast<const Look*> (&c.getLookAndFeel());
    return look != nullptr ? look->style_ : fallback;
}

Look::Look (Style s) : style_ (std::move (s))
{
    setDefaultSansSerifTypefaceName (style_.resolvedFontName());
    setColourScheme ({ style_.panel, style_.raised, style_.raised, style_.border, style_.text, style_.selected, style_.text,
                       style_.selected, style_.text });
    const std::pair<int, juce::Colour> table[] = {
        { juce::ResizableWindow::backgroundColourId, style_.background },
        { juce::Label::textColourId, style_.text },
        { juce::TextEditor::backgroundColourId, style_.raised },
        { juce::TextEditor::textColourId, style_.text },
        { juce::TextEditor::highlightColourId, style_.accent.withAlpha (0.35f) },
        { juce::TextEditor::highlightedTextColourId, style_.text },
        { juce::CaretComponent::caretColourId, style_.accent },
        { juce::ComboBox::textColourId, style_.text },
        { juce::PopupMenu::backgroundColourId, style_.raised },
        { juce::PopupMenu::textColourId, style_.text },
        { juce::PopupMenu::headerTextColourId, style_.textSecondary },
        { juce::PopupMenu::highlightedBackgroundColourId, style_.selected },
        { juce::PopupMenu::highlightedTextColourId, style_.text },
        { juce::TooltipWindow::backgroundColourId, style_.raised },
        { juce::TooltipWindow::textColourId, style_.text },
        { juce::TooltipWindow::outlineColourId, style_.border },
        { juce::ScrollBar::thumbColourId, style_.border },
        { juce::TextButton::textColourOffId, style_.text },
        { juce::TextButton::textColourOnId, style_.text },
        { juce::ListBox::backgroundColourId, style_.raised },
        { juce::ListBox::outlineColourId, style_.border },
        { juce::ListBox::textColourId, style_.text },
        { juce::AlertWindow::backgroundColourId, style_.raised },
        { juce::AlertWindow::textColourId, style_.text },
        { juce::AlertWindow::outlineColourId, style_.border } };
    for (const auto& [id, colour] : table)
        setColour (id, colour);
}

// --- icons -------------------------------------------------------------------

void Look::drawIcon (juce::Graphics& g, Icon icon, juce::Rectangle<float> area, juce::Colour colour, float stroke)
{
    juce::Path line, fill;                      // drawn on a 16 x 16 field
    const auto poly = [&line] (std::initializer_list<juce::Point<float>> points, bool close = false)
    {
        bool first = true;
        for (const auto p : points)
        {
            if (first)
                line.startNewSubPath (p);
            else
                line.lineTo (p);
            first = false;
        }
        if (close)
            line.closeSubPath();
    };
    const float pi = juce::MathConstants<float>::pi;
    switch (icon)
    {
        case Icon::None: return;
        case Icon::Open:
            poly ({ { 2.0f, 13.0f }, { 2.0f, 3.5f }, { 6.0f, 3.5f }, { 7.5f, 5.5f }, { 14.0f, 5.5f }, { 14.0f, 13.0f } }, true);
            break;
        case Icon::Save:
            poly ({ { 8.0f, 2.0f }, { 8.0f, 10.0f } });
            poly ({ { 4.8f, 7.0f }, { 8.0f, 10.2f }, { 11.2f, 7.0f } });
            poly ({ { 2.5f, 10.5f }, { 2.5f, 13.5f }, { 13.5f, 13.5f }, { 13.5f, 10.5f } });
            break;
        case Icon::Export:
            poly ({ { 8.0f, 10.5f }, { 8.0f, 2.3f } });
            poly ({ { 4.8f, 5.3f }, { 8.0f, 2.1f }, { 11.2f, 5.3f } });
            poly ({ { 2.5f, 9.5f }, { 2.5f, 13.5f }, { 13.5f, 13.5f }, { 13.5f, 9.5f } });
            break;
        case Icon::Import:
            poly ({ { 2.0f, 8.0f }, { 9.0f, 8.0f } });
            poly ({ { 6.2f, 4.8f }, { 9.4f, 8.0f }, { 6.2f, 11.2f } });
            poly ({ { 9.5f, 2.5f }, { 13.5f, 2.5f }, { 13.5f, 13.5f }, { 9.5f, 13.5f } });
            break;
        case Icon::Sliders:
            poly ({ { 2.0f, 5.0f }, { 8.0f, 5.0f } });
            poly ({ { 12.0f, 5.0f }, { 14.0f, 5.0f } });
            poly ({ { 2.0f, 11.0f }, { 4.0f, 11.0f } });
            poly ({ { 8.0f, 11.0f }, { 14.0f, 11.0f } });
            line.addEllipse (8, 3, 4, 4);
            line.addEllipse (4, 9, 4, 4);
            break;
        case Icon::LockOpen:
        case Icon::LockClosed:
            line.addRoundedRectangle (3.0f, 7.0f, 10.0f, 7.0f, 1.5f);
            line.startNewSubPath (5, 7);
            line.lineTo (5, 5);
            line.addCentredArc (8, 5, 3, 3, 0, -pi / 2, icon == Icon::LockClosed ? pi / 2 : pi * 0.3f);
            if (icon == Icon::LockClosed)
                line.lineTo (11, 7);
            break;
        case Icon::Rewind:
            poly ({ { 3.5f, 3.0f }, { 3.5f, 13.0f } });
            fill.addTriangle (13, 3, 13, 13, 5.5f, 8);
            break;
        case Icon::Play: fill.addTriangle (4, 2.5f, 4, 13.5f, 13.5f, 8); break;
        case Icon::Stop: fill.addRoundedRectangle (3.5f, 3.5f, 9.0f, 9.0f, 1.0f); break;
        case Icon::Loop:
            poly ({ { 11.0f, 1.8f }, { 13.2f, 4.0f }, { 11.0f, 6.2f } });
            poly ({ { 2.5f, 7.5f }, { 2.5f, 6.0f }, { 4.5f, 4.0f }, { 13.0f, 4.0f } });
            poly ({ { 5.0f, 9.8f }, { 2.8f, 12.0f }, { 5.0f, 14.2f } });
            poly ({ { 13.5f, 8.5f }, { 13.5f, 10.0f }, { 11.5f, 12.0f }, { 3.0f, 12.0f } });
            break;
        case Icon::Metronome:
            poly ({ { 5.8f, 2.0f }, { 10.2f, 2.0f }, { 13.0f, 14.0f }, { 3.0f, 14.0f } }, true);
            poly ({ { 8.0f, 11.0f }, { 12.5f, 4.0f } });
            break;
        case Icon::Volume:
            poly ({ { 2.0f, 6.0f }, { 4.5f, 6.0f }, { 8.0f, 3.0f }, { 8.0f, 13.0f }, { 4.5f, 10.0f }, { 2.0f, 10.0f } }, true);
            line.addCentredArc (8, 8, 3, 3, 0, pi * 0.22f, pi * 0.78f, true);
            line.addCentredArc (8, 8, 5.8f, 5.8f, 0, pi * 0.22f, pi * 0.78f, true);
            break;
        case Icon::Undo:
            poly ({ { 5.5f, 2.5f }, { 2.5f, 5.5f }, { 5.5f, 8.5f } });
            line.startNewSubPath (2.8f, 5.5f);
            line.lineTo (9.5f, 5.5f);
            line.addCentredArc (9.5f, 9.5f, 4, 4, 0, 0, pi);
            line.lineTo (6, 13.5f);
            break;
        case Icon::Redo:
            poly ({ { 10.5f, 2.5f }, { 13.5f, 5.5f }, { 10.5f, 8.5f } });
            line.startNewSubPath (13.2f, 5.5f);
            line.lineTo (6.5f, 5.5f);
            line.addCentredArc (6.5f, 9.5f, 4, 4, 0, 0, -pi);
            line.lineTo (10, 13.5f);
            break;
        case Icon::Grip:
            for (const float y : { 3.5f, 8.0f, 12.5f })
                for (const float x : { 5.5f, 10.5f })
                    fill.addEllipse (x - 1.1f, y - 1.1f, 2.2f, 2.2f);
            break;
        case Icon::ChevronDown: poly ({ { 4.0f, 6.2f }, { 8.0f, 10.2f }, { 12.0f, 6.2f } }); break;
        case Icon::ChevronRight: poly ({ { 6.2f, 4.0f }, { 10.2f, 8.0f }, { 6.2f, 12.0f } }); break;
        case Icon::Search:
            line.addEllipse (2.5f, 2.5f, 8, 8);
            poly ({ { 9.5f, 9.5f }, { 13.5f, 13.5f } });
            break;
        case Icon::Warning:
            poly ({ { 8.0f, 2.0f }, { 14.5f, 13.5f }, { 1.5f, 13.5f } }, true);
            poly ({ { 8.0f, 6.3f }, { 8.0f, 9.6f } });
            fill.addEllipse (7.2f, 10.8f, 1.6f, 1.6f);
            break;
        case Icon::Info:
            line.addEllipse (2, 2, 12, 12);
            poly ({ { 8.0f, 7.4f }, { 8.0f, 11.0f } });
            fill.addEllipse (7.2f, 4.5f, 1.6f, 1.6f);
            break;
    }
    const float scale = juce::jmin (area.getWidth(), area.getHeight()) / 16.0f;
    const auto t = juce::AffineTransform::scale (scale).translated (area.getCentreX() - 8 * scale, area.getCentreY() - 8 * scale);
    g.setColour (colour);
    if (! line.isEmpty())
        g.strokePath (line, juce::PathStrokeType (stroke / scale, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), t);
    if (! fill.isEmpty())
        g.fillPath (fill, t);
}

// --- buttons -----------------------------------------------------------------

void Look::drawAppButton (juce::Graphics& g, const AppButton& b, bool over, bool down)
{
    const auto& s = style_;
    using Kind = AppButton::Kind;
    const bool on = b.getToggleState();
    const bool enabled = b.isEnabled();
    over = over && enabled;
    down = down && enabled;
    const float alpha = enabled ? 1.0f : s.disabledAlpha;
    const auto area = b.getLocalBounds().toFloat();
    const auto box = area.reduced (s.borderWidth * 0.5f);

    juce::Colour fill = juce::Colours::transparentBlack, outline = juce::Colours::transparentBlack;
    juce::Colour ink = s.text, iconInk = s.textSecondary;
    float radius = s.radius;
    switch (b.kind())
    {
        case Kind::Primary:
            fill = down ? s.accent.darker (0.15f) : over ? s.accent.brighter (0.12f) : s.accent;
            ink = iconInk = s.accentInk;
            break;
        case Kind::Secondary:
            fill = over ? s.hover : s.raised;
            outline = s.border;
            iconInk = s.text;
            break;
        case Kind::Ghost:
            fill = over ? s.hover : fill;
            ink = iconInk = over ? s.text : s.textSecondary;
            break;
        case Kind::Toggle:
            fill = on || over ? s.raised : fill;
            outline = on ? s.accentLine : s.border;
            ink = on ? s.text : s.textSecondary;
            iconInk = on ? s.accent : s.textSecondary;
            break;
        case Kind::Segment:
            fill = on ? s.selected : over ? s.hover : fill;
            ink = on ? s.text : s.textSecondary;
            radius = s.radiusSmall;
            break;
        case Kind::Header:
            fill = over ? s.hover : fill;
            radius = 0;
            break;
    }
    if (down && b.kind() != Kind::Primary)
        fill = s.selected;
    if (! fill.isTransparent())
    {
        g.setColour (fill.withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (outline.isTransparent() ? area : box, radius);
    }
    if (! outline.isTransparent())
    {
        g.setColour (outline.withMultipliedAlpha (alpha));
        g.drawRoundedRectangle (box, radius, s.borderWidth);
    }
    if (b.showsFocus())
    {
        g.setColour (b.kind() == Kind::Primary ? s.text : s.accent);
        g.drawRoundedRectangle (area.reduced (s.focusWidth * 0.5f), radius, s.focusWidth);
    }

    const auto font = b.textFont();
    const auto text = b.getButtonText();
    const int iconSize = b.icon() == Icon::None ? 0 : 16;
    const int between = iconSize > 0 && text.isNotEmpty() ? 6 : 0;
    auto content = b.getLocalBounds();
    if (b.kind() == Kind::Header)
        content = content.withTrimmedLeft (10).withTrimmedRight (metrics::margin);
    else
    {
        const int wanted = iconSize + between + (text.isEmpty() ? 0 : textWidth (font, text) + 1);
        content = content.withSizeKeepingCentre (juce::jmin (wanted, content.getWidth() - 4), content.getHeight());
    }
    if (iconSize > 0)
    {
        drawIcon (g, b.icon(), content.removeFromLeft (iconSize).toFloat().withSizeKeepingCentre (16, 16),
                  iconInk.withMultipliedAlpha (alpha), s.iconStroke);
        content.removeFromLeft (between);
    }
    if (b.detail().isNotEmpty())
    {
        g.setColour (s.textMuted);
        g.setFont (s.label());
        g.drawText (b.detail(), content, juce::Justification::centredRight, false);
    }
    g.setColour (ink.withMultipliedAlpha (alpha));
    g.setFont (font);
    g.drawText (text, content, juce::Justification::centredLeft, true);
}

void Look::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto& s = style_;
    const bool focus = b.hasKeyboardFocus (true);
    const auto box = b.getLocalBounds().toFloat().reduced (0.75f);
    g.setColour (down ? s.selected : over ? s.hover : s.panel);
    g.fillRoundedRectangle (box, s.radius);
    g.setColour (focus ? s.accent : s.border);
    g.drawRoundedRectangle (box, s.radius, focus ? s.focusWidth : s.borderWidth);
}

juce::Font Look::getTextButtonFont (juce::TextButton&, int) { return style_.body(); }

void Look::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    const auto& s = style_;
    const bool on = b.getToggleState();
    const float alpha = b.isEnabled() ? 1.0f : s.disabledAlpha;
    auto area = b.getLocalBounds().toFloat();
    const auto box = area.removeFromLeft (30).withSizeKeepingCentre (30, 16);
    g.setColour ((on ? s.textSecondary : over && b.isEnabled() ? s.border : s.track).withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (box, 8);
    g.setColour ((on ? s.background : s.textSecondary).withMultipliedAlpha (alpha));
    g.fillEllipse (box.getX() + (on ? 16.0f : 2.0f), box.getY() + 2, 12, 12);
    if (b.hasKeyboardFocus (true))
    {
        g.setColour (s.accent);
        g.drawRoundedRectangle (box.reduced (0.75f), 8, s.focusWidth);
    }
    area.removeFromLeft (8);
    g.setColour ((on ? s.text : s.textSecondary).withMultipliedAlpha (alpha));
    g.setFont (s.label());
    g.drawText (b.getButtonText(), area, juce::Justification::centredLeft, true);
}

// --- fields ------------------------------------------------------------------

void Look::drawComboBox (juce::Graphics& g, int width, int height, bool down, int, int, int, int, juce::ComboBox& c)
{
    const auto& s = style_;
    const float alpha = c.isEnabled() ? 1.0f : s.disabledAlpha;
    const bool focus = c.hasKeyboardFocus (true);
    const auto box = juce::Rectangle<float> (0, 0, (float) width, (float) height).reduced (focus ? 0.75f : 0.5f);
    g.setColour ((c.isEnabled() && (down || c.isMouseOver (true)) ? s.hover : s.raised).withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (box, s.radius);
    g.setColour ((focus ? s.accent : s.border).withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (box, s.radius, focus ? s.focusWidth : s.borderWidth);
    drawIcon (g, Icon::ChevronDown, { (float) width - 22, ((float) height - 14) / 2, 14, 14 },
              s.textSecondary.withMultipliedAlpha (alpha), s.iconStroke);
}

juce::Font Look::getComboBoxFont (juce::ComboBox&) { return style_.body(); }

void Look::positionComboBoxText (juce::ComboBox& c, juce::Label& l)
{
    l.setBounds (1, 1, c.getWidth() - 24, c.getHeight() - 2);
    l.setBorderSize ({ 0, 7, 0, 0 });
    l.setFont (style_.body());
    l.setMinimumHorizontalScale (1.0f);
}

juce::Font Look::getPopupMenuFont() { return style_.body(); }

void Look::fillTextEditorBackground (juce::Graphics& g, int width, int height, juce::TextEditor& e)
{
    const auto& s = style_;
    g.setColour (s.raised.withMultipliedAlpha (e.isEnabled() ? 1.0f : s.disabledAlpha));
    g.fillRoundedRectangle (0, 0, (float) width, (float) height, s.radius);
}

void Look::drawTextEditorOutline (juce::Graphics& g, int width, int height, juce::TextEditor& e)
{
    const auto& s = style_;
    const bool error = (bool) e.getProperties()["error"];
    const bool focus = e.hasKeyboardFocus (true) && ! e.isReadOnly();
    const float stroke = error || focus ? s.focusWidth : s.borderWidth;
    g.setColour (error ? s.warn : focus ? s.accent : s.border.withMultipliedAlpha (e.isEnabled() ? 1.0f : s.disabledAlpha));
    g.drawRoundedRectangle (juce::Rectangle<float> (0, 0, (float) width, (float) height).reduced (stroke * 0.5f), s.radius, stroke);
}

void Look::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float pos, float, float,
                             juce::Slider::SliderStyle, juce::Slider& slider)
{
    const auto& s = style_;
    const float alpha = slider.isEnabled() ? 1.0f : s.disabledAlpha;
    const float cy = (float) y + (float) height * 0.5f;
    const juce::Rectangle<float> track ((float) x, cy - 2, (float) width, 4);
    g.setColour (s.track.withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (track, 2);
    g.setColour (s.textSecondary.withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (track.withRight (juce::jmax (track.getX(), pos)), 2);
    const juce::Rectangle<float> knob (pos - 7, cy - 7, 14, 14);
    g.setColour (s.panel);
    g.fillEllipse (knob);
    g.setColour (s.text.withMultipliedAlpha (alpha));
    g.fillEllipse (knob.reduced (1));
    if (slider.hasKeyboardFocus (true))
    {
        g.setColour (s.accent);
        g.drawEllipse (knob.reduced (1), 2);
    }
}

int Look::getSliderThumbRadius (juce::Slider&) { return 7; }
int Look::getDefaultScrollbarWidth() { return 10; }
juce::Font Look::getAlertWindowTitleFont() { return style_.font (16, true); }
juce::Font Look::getAlertWindowMessageFont() { return style_.body(); }
juce::Font Look::getAlertWindowFont() { return style_.body(); }

// --- texts of JUCE -------------------------------------------------------------

void installGermanJuceTexts()
{
    static const std::pair<const char*, const char*> table[] = {
        { "Cancel", "Abbrechen" }, { "Yes", "Ja" }, { "No", "Nein" },
        { "Audio device type:", "Treiber:" }, { "Device:", "Gerät:" }, { "Output:", "Ausgabe:" }, { "Input:", "Eingang:" },
        { "Sample rate:", "Abtastrate:" }, { "Audio buffer size:", "Puffergröße:" },
        { "Active output channels:", "Aktive Ausgänge:" }, { "Active input channels:", "Aktive Eingänge:" },
        { "(no audio output channels found)", "(keine Ausgänge gefunden)" },
        { "(no audio input channels found)", "(keine Eingänge gefunden)" },
        { "Control Panel", "Treiber-Einstellungen" }, { "Opens the device's own control panel", "Öffnet das Fenster des Audiotreibers" },
        { "Reset Device", "Gerät neu starten" },
        { "Resets the audio interface - sometimes needed after changing a device's properties in its custom control panel",
          "Startet das Audiogerät neu. Manchmal nötig, nachdem im Fenster des Treibers etwas geändert wurde." },
        { "Show advanced settings...", "Weitere Einstellungen ..." }, { "Test", "Testton" }, { "Plays a test tone", "Spielt einen Testton" },
        { "none", "keins" }, { "Error when trying to open audio device!", "Das Audiogerät ließ sich nicht öffnen." },
        { "Cut", "Ausschneiden" }, { "Copy", "Kopieren" }, { "Paste", "Einfügen" }, { "Delete", "Löschen" },
        { "Select All", "Alles auswählen" }, { "Undo", "Rückgängig" }, { "Redo", "Wiederholen" }
    };
    juce::String text ("language: German\ncountries: de\n\n");
    for (const auto& [from, to] : table)
        text << juce::String (from).quoted() << " = " << de (to).quoted() << "\n";
    juce::LocalisedStrings::setCurrentMappings (new juce::LocalisedStrings (text, true));
}
}
