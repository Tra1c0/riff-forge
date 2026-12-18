#include "ui/HintLine.h"

namespace riffapp
{
Hint hintFor (const Session& s, bool hasDevice)
{
    // An imported tab is no old file; it is only a warning while the check list is not empty.
    Hint h { juce::String::fromUTF8 (s.notice().c_str()), s.importedRiff() ? ! s.importIssues().empty() : s.legacyRiff() };
    if (s.hasRiff() && ! s.legacyRiff())
        for (const auto& v : s.result().playability.violations)
            if (v.kind == riff::ViolationKind::ShiftsPerBar)
            {
                h.warn = true;
                h.text << (h.text.isEmpty() ? "" : " ") << de ("Schwer zu spielen: Takt ") << v.bar + 1 << de (" hat mehr als ")
                       << s.request().params.playability.maxShiftsPerBar
                       << de (" Lagenwechsel. Takt neu erzeugen oder den Grenzwert unter „Spielbarkeit“ erhöhen.");
                break;
            }
    if (h.text.isNotEmpty())
        return h;
    if (! hasDevice)
        return { de ("Kein Audiogerät gefunden. Wiedergabe ist aus, Erzeugen und Export funktionieren. Gerät wählen unter „Audio“."), true };
    if (s.hasRiff())
        return { de ("Bereit. Leertaste startet die Wiedergabe, Strg+G erzeugt neu."), false };
    return { de ("Kein Riff geladen."), false };
}

HintLine::HintLine() { setComponentID ("hintLine"); }

void HintLine::show (const Hint& h, bool hasDevice, bool dirty)
{
    hint_ = h;
    hasDevice_ = hasDevice;
    dirty_ = dirty;
    setTooltip (h.text);
    repaint();
}

void HintLine::paint (juce::Graphics& g)
{
    const auto& s = Look::of (*this);
    g.fillAll (s.background);
    if (hint_.warn)
        g.fillAll (s.warnSoft);
    g.setColour (s.line);
    g.fillRect (getLocalBounds().removeFromTop (1));

    auto area = getLocalBounds().withTrimmedTop (1).reduced (metrics::margin, 0);
    g.setFont (s.label());
    const auto right = [&] (const juce::String& text, juce::Colour dot)
    {
        auto box = area.removeFromRight (textWidth (s.label(), text) + 14);
        area.removeFromRight (metrics::margin);
        g.setColour (dot);
        g.fillEllipse (box.removeFromLeft (12).toFloat().withSizeKeepingCentre (6, 6).translated (-3, 0));
        g.setColour (s.textSecondary);
        g.drawText (text, box, juce::Justification::centredLeft, false);
    };
    if (dirty_)
        right (de ("Ungespeicherte Änderungen"), s.textSecondary);
    if (! hasDevice_)
        right (de ("Kein Audiogerät"), s.warn);
    Look::drawIcon (g, hint_.warn ? Icon::Warning : Icon::Info, area.removeFromLeft (16).toFloat().withSizeKeepingCentre (14, 14),
                    hint_.warn ? s.warn : s.textSecondary, s.iconStroke);
    area.removeFromLeft (metrics::gap);
    g.setColour (hint_.warn ? s.text : s.textSecondary);
    g.drawText (hint_.text, area, juce::Justification::centredLeft, true);
}
}
