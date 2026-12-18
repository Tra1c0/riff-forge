#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace riffapp
{
/** German text literal (UTF-8 source) as a juce::String. */
inline juce::String de (const char* utf8) { return juce::String (juce::CharPointer_UTF8 (utf8)); }

/** Fixed sizes of the layout on a 4 px grid. The same for every style. */
namespace metrics
{
inline constexpr int gap = 8;
inline constexpr int margin = 16;
inline constexpr int control = 28;
inline constexpr int primary = 32;
inline constexpr int topRow = 48;
inline constexpr int hintRow = 32;
inline constexpr int panelHeader = 44;
}

/** Everything that decides how the app looks: colours, fonts and shapes. Version 1 has one neutral style;
    another style is another value of this struct. */
struct Style
{
    juce::Colour background { 0xff121315 }, panel { 0xff1a1c1f }, raised { 0xff24272b }, hover { 0xff2f3338 },
        selected { 0xff3d4249 }, line { 0xff2f3338 }, border { 0xff454a51 }, track { 0xff3a3e44 };
    juce::Colour text { 0xffe8e5de }, textSecondary { 0xffb4b1a9 }, textMuted { 0xff9a978f };
    juce::Colour accent { 0xffe3a33e }, accentInk { 0xff1c1406 }, accentSoft { 0x24e3a33e }, accentLine { 0x8ce3a33e };
    juce::Colour warn { 0xffe8826a }, warnSoft { 0x1fe8826a };
    juce::Colour string { 0xff565b63 }, barLine { 0xff7a7f87 }, targetBand { 0xff6f747c };

    float radius = 4.0f, radiusSmall = 3.0f;
    float borderWidth = 1.0f, focusWidth = 1.5f, iconStroke = 1.5f;
    float disabledAlpha = 0.42f;

    juce::String fontName = "Segoe UI";
    /** fontName if installed, otherwise the system sans serif. */
    juce::String resolvedFontName() const;
    float sizeSmall = 11.5f, sizeLabel = 12.0f, sizeBody = 13.0f, sizeTitle = 14.5f;

    /** size is the em square in pixels, like in CSS. */
    juce::Font font (float size, bool strong = false) const;
    juce::Font small (bool strong = false) const { return font (sizeSmall, strong); }
    juce::Font label (bool strong = false) const { return font (sizeLabel, strong); }
    juce::Font body (bool strong = false) const { return font (sizeBody, strong); }
    juce::Font title() const { return font (sizeTitle, true); }
};

enum class Icon { None, Open, Save, Sliders, LockOpen, LockClosed, Rewind, Play, Stop, Loop, Metronome, Volume, Undo, Redo,
                  Export, Import, Grip, ChevronDown, ChevronRight, Search, Warning, Info };

class AppButton;

/** Draws all controls from one Style. */
class Look : public juce::LookAndFeel_V4
{
public:
    explicit Look (Style = {});

    /** Style of the look that the component uses. */
    static const Style& of (const juce::Component&);
    static void drawIcon (juce::Graphics&, Icon, juce::Rectangle<float> area, juce::Colour, float stroke);
    virtual void drawAppButton (juce::Graphics&, const AppButton&, bool over, bool down);

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int width, int height, bool down, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override;
    void fillTextEditorBackground (juce::Graphics&, int width, int height, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int width, int height, juce::TextEditor&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height, float pos, float, float,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    int getSliderThumbRadius (juce::Slider&) override;
    int getDefaultScrollbarWidth() override;
    juce::Font getAlertWindowTitleFont() override;
    juce::Font getAlertWindowMessageFont() override;
    juce::Font getAlertWindowFont() override;

private:
    Style style_;
};

/** Width of a text in whole pixels. */
int textWidth (const juce::Font&, const juce::String&);
/** German texts for the dialogs that JUCE brings along (device selection, message boxes). */
void installGermanJuceTexts();
}
