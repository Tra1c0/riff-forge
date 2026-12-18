#pragma once

#include "ui/Look.h"

#include <functional>
#include <optional>

namespace riffapp
{
/** Button with text, icon or both. All drawing is done by Look::drawAppButton. */
class AppButton : public juce::Button
{
public:
    enum class Kind { Primary, Secondary, Ghost, Toggle, Segment, Header };

    AppButton (const juce::String& id, const juce::String& text, Kind, Icon = Icon::None);

    Kind kind() const { return kind_; }
    Icon icon() const { return icon_; }
    void setIcon (Icon);
    /** Small text at the right edge, used by headers. */
    const juce::String& detail() const { return detail_; }
    void setDetail (const juce::String&);
    juce::Font textFont() const;
    int idealWidth() const;
    /** True after the focus came by the Tab key, so a mouse click draws no ring. */
    bool showsFocus() const { return keyFocus_ && hasKeyboardFocus (false); }

    void paintButton (juce::Graphics&, bool over, bool down) override;
    void focusGained (FocusChangeType) override;
    void focusLost (FocusChangeType) override;
    /** The right button is left to menus. */
    void mouseDown (const juce::MouseEvent&) override;

private:
    Kind kind_;
    Icon icon_;
    juce::String detail_;
    bool keyFocus_ = false;
};

/** One-line field. onCommit comes on return and, if wanted, when the focus leaves after a change. */
class Field : public juce::TextEditor
{
public:
    explicit Field (const juce::String& id, bool commitOnFocusLoss = true);

    std::function<void()> onCommit;
    /** Shows a value from outside: no callback, error mark cleared. */
    void show (const juce::String&);
    void setError (bool);
    bool hasError() const;
    void setPlaceholder (const juce::String&);

    void enablementChanged() override;
    void lookAndFeelChanged() override;

private:
    void applyStyle();
    void commit();
    juce::String shown_, placeholder_;
    bool commitOnFocusLoss_;
};

/** Horizontal slider without a text box. onCommit comes once per change: at the end of a drag or at once. */
class AppSlider : public juce::Slider
{
public:
    explicit AppSlider (const juce::String& id);
    std::function<void()> onCommit;         // value is final
    std::function<void()> onPreview;        // every value, also while dragging
    void startedDragging() override;
    void stoppedDragging() override;
    void valueChanged() override;

private:
    bool dragging_ = false, changed_ = false;
};

/** Plain text in the label font of the style. */
class TextLabel : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum class Tone { Primary, Secondary, Muted, Accent, Warn };
    explicit TextLabel (const juce::String& text = {}, Tone = Tone::Secondary);
    void setText (const juce::String&);
    const juce::String& text() const { return text_; }
    void setTone (Tone);
    void setSmall (bool);
    void setJustification (juce::Justification);
    int idealWidth() const;
    void paint (juce::Graphics&) override;

private:
    juce::Font font() const;
    juce::String text_;
    Tone tone_;
    bool small_ = false;
    juce::Justification justification_ { juce::Justification::centredLeft };
};

/** Whole number; nothing for other text or values outside lo..hi. */
std::optional<int> parseInt (const juce::String&, int lo, int hi);
}
