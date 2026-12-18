#include "ui/Widgets.h"

namespace riffapp
{
AppButton::AppButton (const juce::String& id, const juce::String& text, Kind kind, Icon icon)
    : juce::Button (text), kind_ (kind), icon_ (icon)
{
    setComponentID (id);
    setButtonText (text);
    setClickingTogglesState (kind == Kind::Toggle);
}

void AppButton::setIcon (Icon i)
{
    if (i != icon_)
    {
        icon_ = i;
        repaint();
    }
}

void AppButton::setDetail (const juce::String& d)
{
    if (d != detail_)
    {
        detail_ = d;
        repaint();
    }
}

juce::Font AppButton::textFont() const
{
    return Look::of (*this).body (kind_ == Kind::Primary || kind_ == Kind::Header || (kind_ == Kind::Segment && getToggleState()));
}

int AppButton::idealWidth() const
{
    const auto font = Look::of (*this).body (kind_ == Kind::Primary || kind_ == Kind::Segment);
    const int caption = getButtonText().isEmpty() ? 0 : textWidth (font, getButtonText()) + 1;
    const int icon = icon_ == Icon::None ? 0 : 16;
    const int pad = caption == 0 ? 6 : kind_ == Kind::Primary ? 14 : kind_ == Kind::Ghost ? 8 : 10;
    return caption + icon + (caption > 0 && icon > 0 ? 6 : 0) + 2 * pad;
}

void AppButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    if (auto* look = dynamic_cast<Look*> (&getLookAndFeel()))
        look->drawAppButton (g, *this, over, down);
}

void AppButton::focusGained (FocusChangeType cause)
{
    keyFocus_ = cause == focusChangedByTabKey;
    juce::Button::focusGained (cause);
}

void AppButton::focusLost (FocusChangeType cause)
{
    keyFocus_ = false;
    juce::Button::focusLost (cause);
}

void AppButton::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        juce::Button::mouseDown (e);
}

// --- Field -------------------------------------------------------------------

Field::Field (const juce::String& id, bool commitOnFocusLoss) : juce::TextEditor (id), commitOnFocusLoss_ (commitOnFocusLoss)
{
    setComponentID (id);
    setSelectAllWhenFocused (true);
    setScrollbarsShown (false);
    applyStyle();
    onReturnKey = [this] { commit(); };
    onEscapeKey = [this] { show (shown_); };
    onFocusLost = [this]
    {
        if (getText() == shown_)
            return;
        if (commitOnFocusLoss_)
            commit();
        else
            show (shown_);
    };
}

void Field::commit()
{
    if (onCommit)
        onCommit();
}

void Field::show (const juce::String& text)
{
    shown_ = text;
    setError (false);
    if (getText() != text)
        setText (text, false);
}

void Field::setError (bool e)
{
    if (e != hasError())
    {
        getProperties().set ("error", e);
        repaint();
    }
}

bool Field::hasError() const { return (bool) getProperties()["error"]; }

void Field::setPlaceholder (const juce::String& text)
{
    placeholder_ = text;
    applyStyle();
}

void Field::applyStyle()
{
    const auto& s = Look::of (*this);
    setFont (s.body());
    setBorder ({});
    setIndents (7, 0);
    setJustification (juce::Justification::centredLeft);
    applyColourToAllText (s.text.withMultipliedAlpha (isEnabled() ? 1.0f : s.disabledAlpha));
    setTextToShowWhenEmpty (placeholder_, s.textMuted);
}

void Field::enablementChanged()
{
    juce::TextEditor::enablementChanged();
    applyStyle();
}

void Field::lookAndFeelChanged()
{
    juce::TextEditor::lookAndFeelChanged();
    applyStyle();
}

// --- AppSlider ---------------------------------------------------------------

AppSlider::AppSlider (const juce::String& id) : juce::Slider (juce::Slider::LinearHorizontal, juce::Slider::NoTextBox)
{
    setComponentID (id);
    setWantsKeyboardFocus (true);
    setScrollWheelEnabled (false);          // the list around it scrolls
}

void AppSlider::startedDragging()
{
    dragging_ = true;
    changed_ = false;
}

void AppSlider::stoppedDragging()
{
    dragging_ = false;
    if (std::exchange (changed_, false) && onCommit)
        onCommit();
}

void AppSlider::valueChanged()
{
    changed_ = true;
    if (onPreview)
        onPreview();
    if (! dragging_ && onCommit)
        onCommit();
}

// --- TextLabel ---------------------------------------------------------------

TextLabel::TextLabel (const juce::String& text, Tone tone) : text_ (text), tone_ (tone) {}

void TextLabel::setText (const juce::String& t)
{
    if (t != text_)
    {
        text_ = t;
        repaint();
    }
}

void TextLabel::setTone (Tone t)
{
    tone_ = t;
    repaint();
}

void TextLabel::setSmall (bool b)
{
    small_ = b;
    repaint();
}

void TextLabel::setJustification (juce::Justification j)
{
    justification_ = j;
    repaint();
}

juce::Font TextLabel::font() const { return small_ ? Look::of (*this).small() : Look::of (*this).label(); }
int TextLabel::idealWidth() const { return textWidth (font(), text_) + 2; }

void TextLabel::paint (juce::Graphics& g)
{
    const auto& s = Look::of (*this);
    const juce::Colour colours[] = { s.text, s.textSecondary, s.textMuted, s.accent, s.warn };
    g.setColour (colours[(int) tone_].withMultipliedAlpha (isEnabled() ? 1.0f : s.disabledAlpha));
    g.setFont (font());
    g.drawText (text_, getLocalBounds(), justification_, true);
}

std::optional<int> parseInt (const juce::String& raw, int lo, int hi)
{
    const auto t = raw.trim();
    const bool negative = t.startsWithChar ('-');
    const auto digits = negative || t.startsWithChar ('+') ? t.substring (1) : t;
    if (digits.isEmpty() || digits.length() > 9 || ! digits.containsOnly ("0123456789"))
        return std::nullopt;
    const int v = digits.getIntValue() * (negative ? -1 : 1);
    return v < lo || v > hi ? std::nullopt : std::optional<int> (v);
}
}
