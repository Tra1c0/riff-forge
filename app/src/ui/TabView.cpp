#include "ui/TabView.h"

#include "state/ParamTable.h"

#include <algorithm>
#include <cmath>

namespace riffapp
{
namespace
{
constexpr int kBand = 32, kFooter = 32, kInset = 12;

/** Rests of the rhythm row, drawn around (x, y). */
void drawRest (juce::Graphics& g, int type, float x, float y)
{
    if (type <= 2)
    {
        g.fillRect (x - 4, type == 1 ? y - 4 : y - 1, 8.0f, 3.0f);
        g.fillRect (x - 7, type == 1 ? y - 4.5f : y + 1.5f, 14.0f, 1.0f);
        return;
    }
    juce::Path p;
    if (type == 4)
    {
        p.startNewSubPath (x - 2, y - 8);
        p.lineTo (x + 2.5f, y - 3);
        p.lineTo (x - 1.5f, y + 1);
        p.lineTo (x + 2.5f, y + 5);
        p.quadraticTo (x - 4, y + 3, x - 0.5f, y + 8.5f);
        g.strokePath (p, juce::PathStrokeType (1.5f));
        return;
    }
    const int hooks = type == 8 ? 1 : type == 16 ? 2 : 3;
    p.startNewSubPath (x + 3.5f, y - 5);
    p.lineTo (x - 0.5f, y + 7);
    for (int i = 0; i < hooks; ++i)
    {
        const float hy = y - 5 + (float) i * 4, hx = x + 3.5f - (float) i * 1.3f;
        g.fillEllipse (hx - 7, hy - 1.5f, 3, 3);
        p.startNewSubPath (hx - 5.5f, hy + 1);
        p.quadraticTo (hx - 2, hy + 2.5f, hx, hy);
    }
    g.strokePath (p, juce::PathStrokeType (1.3f));
}

int beamsOf (int type) { return type >= 32 ? 3 : type >= 16 ? 2 : type >= 8 ? 1 : 0; }

juce::StringArray stringNames (const riff::Instrument& inst)
{
    auto names = juce::StringArray::fromTokens (juce::String (riff::tuningText (inst)), " ", {});
    for (auto& n : names)
        n = n.trimCharactersAtEnd ("-0123456789");
    return names;
}
}

TabView::TabView (Session& session, AudioEngine& engine)
    : session_ (session), engine_ (engine), canvas_ (*this), issues_ ("issues", de ("Prüfliste"), AppButton::Kind::Secondary)
{
    setComponentID ("tabView");
    canvas_.setTitle ("Tabulatur");
    view_.setViewedComponent (&canvas_, false);
    view_.setScrollBarsShown (true, true);
    view_.setWantsKeyboardFocus (false);
    addAndMakeVisible (view_);
    issues_.setTooltip (de ("Zeigt, welche Stellen des Imports nachzuprüfen sind."));
    issues_.onClick = [this] { if (onShowIssues) onShowIssues(); };
    addChildComponent (issues_);
    session_.addListener (this);
    rebuild();
    startTimerHz (60);
}

TabView::~TabView() { session_.removeListener (this); }

void TabView::sessionChanged (unsigned changes)
{
    if ((changes & Session::RiffChanged) != 0)
    {
        if (! editing_)
            selected_ = -1;
        resized();                              // the note about an old file may come or go
    }
    else if ((changes & (Session::ParamsChanged | Session::PresetsChanged)) != 0)
        placeBarButtons();                      // a lock may switch them off
}

void TabView::rebuild()
{
    // The scroll bar keeps its place, so the rows do not change when it appears.
    const int visible = view_.getWidth() - view_.getScrollBarThickness();
    const int width = visible - 2 * kInset;
    if (session_.hasRiff() && width > 0)
    {
        const auto& r = session_.result();
        // The layers belong to the recipe, not to a stored riff of another version.
        const bool layers = ! session_.legacyRiff();
        layout_ = layoutTab (r.riff, layers ? std::span<const riff::SlotPlan> (r.layers.rhythm.slots) : std::span<const riff::SlotPlan>(),
                             layers ? std::span<const riff::Tick> (r.layers.rhythm.cycleStarts) : std::span<const riff::Tick>(), (float) width);
        selected_ = juce::jlimit (-1, (int) r.riff.events.size() - 1, selected_);
    }
    else
    {
        layout_ = {};
        selected_ = -1;
    }
    hardBars_.clear();
    if (session_.hasRiff())
        for (const auto& v : session_.result().playability.violations)
            if (v.kind == riff::ViolationKind::ShiftsPerBar)
                hardBars_.insert (v.bar);
    playhead_.reset();

    float right = 0;
    for (const auto& s : layout_.systems)
        right = std::max (right, s.bounds.getRight());
    canvas_.setSize (juce::jmax (visible, (int) std::ceil (right) + 2 * kInset),
                     juce::jmax (view_.getHeight(), (int) std::ceil (layout_.totalHeight) + 2 * kInset));
    placeBarButtons();
    describe();
    repaint();
    canvas_.repaint();
}

void TabView::placeBarButtons()
{
    if (session_.importedRiff())                // nothing to regenerate bar by bar: leave the headers clean
    {
        barButtons_.clear();
        return;
    }
    const bool on = session_.canRegenerateBar();
    const bool polymeter = session_.hasRiff() && ! session_.result().layers.rhythm.cycleStarts.empty();
    const auto tip = on ? de ("Nur diesen Takt neu erzeugen")
                     : session_.legacyRiff() ? de ("Bei einem Riff von einem anderen Programmstand nicht verfügbar.")
                     : polymeter ? de ("Bei Polymeter nicht verfügbar, weil der Zyklus über Taktgrenzen läuft.")
                                 : de ("Alles ist gesperrt. Eine Sperre lösen, um neu zu erzeugen.");
    int n = 0;
    for (const auto& s : layout_.systems)
        for (const auto& b : s.bars)
        {
            if (n == barButtons_.size())
            {
                auto* button = barButtons_.add (new AppButton ("regenBar" + juce::String (n), "neu", AppButton::Kind::Secondary));
                button->onClick = [this, n]
                {
                    if (onRegenerateBar)
                        onRegenerateBar (n);
                    else
                        session_.regenerateBar (n);
                };
                button->setTitle ("Takt " + juce::String (n + 1) + " neu erzeugen");
                canvas_.addAndMakeVisible (button);
            }
            auto* button = barButtons_[n++];
            button->setEnabled (on);
            button->setTooltip (tip);
            // Right behind the label "Takt n", so the button reads as part of its own bar.
            const auto h = b.header.translated ((float) kInset, (float) kInset).toNearestInt();
            const int labelWidth = textWidth (Look::of (*this).label(), "Takt " + juce::String (b.barIndex + 1)) + 8;
            button->setBounds (h.getX() + 2 + labelWidth, h.getY() + 2, 40, 20);
        }
    barButtons_.removeLast (barButtons_.size() - n);
}

void TabView::selectEvent (int index)
{
    const int count = session_.hasRiff() ? (int) session_.result().riff.events.size() : 0;
    selected_ = index >= 0 && index < count ? index : -1;
    for (const auto& s : layout_.systems)
        for (const auto& f : s.frets)
            if (f.eventIndex == selected_ && selected_ >= 0)
            {
                revealSystem (s);
                break;
            }
    describe();
    canvas_.repaint();
    repaint (getLocalBounds().removeFromBottom (kFooter));
}

void TabView::describe()
{
    // The notation is painted, so a screen reader gets the same facts as text.
    juce::String text;
    if (session_.hasRiff())
    {
        text = headline() + ". " + juce::String ((int) session_.result().riff.events.size()) + de (" Ereignisse.");
        if (selected_ >= 0)
            text << " " << selectionText() << ".";
        text << de (" Pfeiltasten wählen einen Ton.");
    }
    else
        text = de ("Noch kein Riff.");
    canvas_.setDescription (text);
}

void TabView::revealSystem (const TabSystem& s)
{
    const int top = (int) s.bounds.getY() + kInset, bottom = (int) std::ceil (s.bounds.getBottom()) + kInset;
    const auto pos = view_.getViewPosition();
    if (top < pos.y || bottom > pos.y + view_.getMaximumVisibleHeight())
        view_.setViewPosition (pos.x, juce::jmax (0, top - kInset));
}

void TabView::showBar (int bar)
{
    for (const auto& s : layout_.systems)
        for (const auto& b : s.bars)
            if (b.barIndex == bar)
                return revealSystem (s);
}

void TabView::edit (riff::EditKind kind, int value)
{
    const juce::ScopedValueSetter<bool> guard (editing_, true);
    session_.edit ({ kind, selected_, value });
    repaint();
}

bool TabView::keyPressed (const juce::KeyPress& key)
{
    const int count = session_.hasRiff() ? (int) session_.result().riff.events.size() : 0;
    if (count == 0 || key.getModifiers().isAnyModifierKeyDown())
        return false;
    const int code = key.getKeyCode();
    if (code == juce::KeyPress::leftKey || code == juce::KeyPress::rightKey)
    {
        const int step = code == juce::KeyPress::rightKey ? 1 : -1;
        selectEvent (selected_ < 0 ? (step > 0 ? 0 : count - 1) : juce::jlimit (0, count - 1, selected_ + step));
        return true;
    }
    if (selected_ < 0 || session_.legacyRiff())
        return false;
    const auto letter = juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) code);
    if (letter == 'm')
        edit (riff::EditKind::TogglePalmMute);
    else if (letter == 'a')
        edit (riff::EditKind::ToggleAccent);
    else if (code == juce::KeyPress::deleteKey)
        edit (riff::EditKind::MakeRest);
    else if (code == juce::KeyPress::upKey || code == juce::KeyPress::downKey)
    {
        if (! session_.result().riff.events[(size_t) selected_].notes.empty())
            edit (riff::EditKind::Transpose, code == juce::KeyPress::upKey ? 1 : -1);
    }
    else if (code == juce::KeyPress::escapeKey)
        selectEvent (-1);
    else
        return false;
    return true;
}

void TabView::updatePlayhead()
{
    auto& seq = engine_.sequencer();
    std::optional<juce::Point<float>> now;
    if (seq.isPlaying())
        now = playheadAt (layout_, (riff::Tick) seq.positionTicks());
    if (now == playhead_)
        return;
    const auto strip = [this] (const std::optional<juce::Point<float>>& p)
    {
        if (p)
            canvas_.repaint ((int) p->x + kInset - 3, (int) p->y + kInset, 7, (int) layout_.systems.front().bounds.getHeight() + 1);
    };
    strip (playhead_);
    const bool newSystem = now && (! playhead_ || playhead_->y != now->y);
    playhead_ = now;
    strip (playhead_);
    if (newSystem)
        for (const auto& s : layout_.systems)
            if (s.bounds.getY() == now->y)
                revealSystem (s);
}

juce::String TabView::headline() const
{
    if (! session_.hasRiff())
        return {};
    const auto& r = session_.result();
    const auto dot = de (" · ");
    juce::String text;
    if (session_.importedRiff())
        text << (session_.importTitle().empty() ? de ("Importierter Tab") : juce::String::fromUTF8 (session_.importTitle().c_str())) << dot;
    else if (const auto* p = session_.preset())
        text << juce::String::fromUTF8 (p->name.c_str()) << dot;
    text << (int) r.riff.bars.size() << (r.riff.bars.size() == 1 ? " Takt" : " Takte");
    if (! session_.legacyRiff())
        if (const auto* d = findParam ("form.schema"))
            for (std::size_t i = 0; i < d->values.size(); ++i)
                if (d->values[i] == riff::Json (riff::enumName (r.layers.rhythm.schema)))
                    text << dot << "Schema " << d->choices[(int) i];
    juce::StringArray sigs;
    for (const auto& b : r.riff.bars)
        sigs.addIfNotAlreadyThere (juce::String (b.sig.num) + "/" + juce::String (b.sig.den));
    text << dot << sigs.joinIntoString (", ") << dot << juce::String (riff::tuningText (r.riff.instrument));
    return text;
}

juce::String TabView::selectionText() const
{
    if (selected_ < 0 || ! session_.hasRiff())
        return {};
    const auto& r = session_.result().riff;
    const auto onset = r.events[(size_t) selected_].onset;
    for (std::size_t i = 0; i < r.bars.size(); ++i)
        if (const auto& b = r.bars[i]; onset >= b.start && onset < b.start + b.sig.barTicks())
        {
            auto beat = juce::String (1.0 + (double) (onset - b.start) / b.sig.beatTicks(), 2).replaceCharacter ('.', ',');
            beat = beat.trimCharactersAtEnd ("0").trimCharactersAtEnd (",");
            return "Auswahl: Takt " + juce::String ((int) i + 1) + ", Schlag " + beat;
        }
    return {};
}

// --- drawing -----------------------------------------------------------------

void TabView::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop (metrics::panelHeader + (session_.legacyRiff() ? kBand : 0));
    area.removeFromBottom (kFooter);
    view_.setBounds (area);
    placeIssuesButton();
    rebuild();
}

void TabView::placeIssuesButton()
{
    issues_.setVisible (session_.importedRiff());
    if (! session_.importedRiff())
        return;
    const int w = issues_.idealWidth();
    issues_.setBounds (getWidth() - metrics::margin - w, metrics::panelHeader + (kBand - metrics::control + 4) / 2, w, metrics::control - 4);
}

void TabView::paint (juce::Graphics& g)
{
    const auto& s = Look::of (*this);
    g.fillAll (s.panel);
    auto area = getLocalBounds();
    auto head = area.removeFromTop (metrics::panelHeader);
    g.setColour (s.line);
    g.fillRect (head.removeFromBottom (1));
    head = head.reduced (metrics::margin, 0);
    g.setColour (s.text);
    g.setFont (s.title());
    g.drawText ("Riff", head.removeFromLeft (textWidth (s.title(), "Riff") + 12), juce::Justification::centredLeft, false);
    g.setColour (s.textSecondary);
    g.setFont (s.label());
    g.drawText (headline(), head, juce::Justification::centredLeft, true);

    if (session_.legacyRiff())
    {
        auto band = area.removeFromTop (kBand);
        g.setColour (s.accentSoft);
        g.fillRect (band);
        g.setColour (s.accentLine);
        g.fillRect (band.removeFromBottom (1));
        band = band.reduced (metrics::margin, 0);
        Look::drawIcon (g, Icon::Info, band.removeFromLeft (14).toFloat(), s.accent, s.iconStroke);
        band.removeFromLeft (metrics::gap);
        g.setColour (s.text);
        g.setFont (s.label());
        if (session_.importedRiff())
        {
            band.removeFromRight (issues_.getWidth() + metrics::gap);
            const auto n = (int) session_.importIssues().size();
            g.drawText (de ("Importierter Tab, ") + (n == 0 ? de ("nichts zu prüfen.") : juce::String (n) + (n == 1 ? de (" Stelle zu prüfen.") : de (" Stellen zu prüfen.")))
                            + de (" „Neu erzeugen“ ersetzt ihn."),
                        band, juce::Justification::centredLeft, true);
        }
        else
            g.drawText (de ("Diese Datei stammt von einem anderen Programmstand. „Neu erzeugen“ ersetzt das gespeicherte Riff."), band,
                        juce::Justification::centredLeft, true);
    }

    auto foot = area.removeFromBottom (kFooter);
    g.setColour (s.line);
    g.fillRect (foot.removeFromTop (1));
    foot = foot.reduced (metrics::margin, 0);
    g.setFont (s.label());
    g.setColour (s.textSecondary);
    if (! session_.hasRiff())
        return;
    if (session_.legacyRiff())
        return g.drawText (session_.styleRiff()      ? de ("Nur ansehen und abspielen: Ein Riff aus dem Stilprofil lässt sich hier nicht bearbeiten.")
                                                   : session_.importedRiff() ? de ("Nur ansehen und abspielen: Ein importierter Tab lässt sich hier nicht bearbeiten.")
                                                   : de ("Nur ansehen und abspielen: Dieses Riff lässt sich nicht bearbeiten."), foot, juce::Justification::centredLeft, true);
    if (selected_ < 0)
        return g.drawText (session_.request().mode == riff::Mode::RhythmOnly ? de ("Nur Rhythmus: Anschläge ohne Bundzahlen. Für Töne „Gekoppelt“ wählen.") : de ("Eine Bundzahl anklicken, um den Ton zu ändern."), foot, juce::Justification::centredLeft, true);

    const auto text = selectionText();
    g.drawText (text, foot.removeFromLeft (textWidth (s.label(), text) + 2), juce::Justification::centredLeft, false);
    const std::pair<const char*, const char*> keys[] = { { "M", "Palm-Mute" }, { "A", "Akzent" }, { "Entf", "Pause" }, { "↑↓", "Ton" },
                                                         { "←→", "Nachbar" } };
    int width = 0;
    const auto keyWidth = [&] (const char* k) { return textWidth (s.small (true), de (k)) + 10; };
    for (const auto& [k, label] : keys)
        width += keyWidth (k) + 5 + textWidth (s.label(), de (label)) + 12;
    foot.removeFromLeft (juce::jmax (8, foot.getWidth() - width + 10));
    for (const auto& [k, label] : keys)
    {
        const auto box = foot.removeFromLeft (keyWidth (k)).withSizeKeepingCentre (keyWidth (k), 18).toFloat().reduced (0.5f);
        g.setColour (s.border);
        g.drawRoundedRectangle (box, s.radiusSmall, 1);
        g.setColour (s.text);
        g.setFont (s.small (true));
        g.drawText (de (k), box, juce::Justification::centred, false);
        foot.removeFromLeft (5);
        g.setColour (s.textSecondary);
        g.setFont (s.label());
        g.drawText (de (label), foot.removeFromLeft (textWidth (s.label(), de (label)) + 2), juce::Justification::centredLeft, false);
        foot.removeFromLeft (10);
    }
}

void TabView::Canvas::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.position.translated ((float) -kInset, (float) -kInset);
    int hit = eventAt (owner_.layout_, p);
    for (float reach = 2; hit < 0 && reach <= 4; reach += 2)        // small numbers are easier to hit with a margin
        for (const auto d : { juce::Point<float> { reach, 0 }, { -reach, 0 } })
            if (hit < 0)
                hit = eventAt (owner_.layout_, p + d);
    owner_.selectEvent (hit);
}

juce::String TabView::Canvas::getTooltip()
{
    const auto p = getMouseXYRelative().toFloat().translated ((float) -kInset, (float) -kInset);
    if (! owner_.hardBars_.contains (barHeaderAt (owner_.layout_, p)))
        return {};
    return de ("Schwer zu spielen: Die Greifhand wechselt hier öfter die Lage als eingestellt (höchstens ")
           + juce::String (owner_.session_.request().params.playability.maxShiftsPerBar) + de (" je Takt).");
}

void TabView::Canvas::paint (juce::Graphics& g)
{
    const auto& s = Look::of (*this);
    if (owner_.layout_.systems.empty())
    {
        g.setColour (s.textSecondary);
        g.setFont (s.title());
        g.drawText (de ("Preset wählen und Neu erzeugen drücken."), getLocalBounds(), juce::Justification::centred, true);
        return;
    }
    const auto clip = g.getClipBounds().toFloat().translated ((float) -kInset, (float) -kInset);
    g.addTransform (juce::AffineTransform::translation ((float) kInset, (float) kInset));
    for (const auto& sys : owner_.layout_.systems)
        if (sys.bounds.getBottom() >= clip.getY() && sys.bounds.getY() <= clip.getBottom())
        {
            paintSystem (g, sys);
            paintMarks (g, sys);
            paintNumbers (g, sys);
            paintRhythm (g, sys);
            if (owner_.playhead_ && owner_.playhead_->y == sys.bounds.getY())
            {
                g.setColour (s.accent);
                const float top = sys.bars.front().bounds.getY() + TabMetrics {}.headerHeight;
                g.fillRect (owner_.playhead_->x - 1, top, 2.0f, sys.rhythmY + 26 - top);
            }
        }
}

void TabView::Canvas::paintSystem (juce::Graphics& g, const TabSystem& sys) const
{
    const auto& s = Look::of (*this);
    const float top = sys.stringY.front(), bottom = sys.stringY.back();
    const float left = sys.bars.front().bounds.getX(), right = sys.bars.back().bounds.getRight();
    const auto names = stringNames (owner_.session_.result().riff.instrument);

    g.setFont (s.small());
    for (std::size_t i = 0; i < sys.stringY.size(); ++i)
    {
        g.setColour (s.textMuted);
        g.drawText (names[(int) (sys.stringY.size() - 1 - i)], juce::Rectangle<float> (0, sys.stringY[i] - 7, left - 8, 14),
                    juce::Justification::centredRight, false);
        g.setColour (s.string);
        g.fillRect (left, sys.stringY[i] - 0.5f, right - left, 1.0f);
    }
    for (const auto& slot : sys.slots)
    {
        g.setColour (s.text);
        g.setFont (s.label (true));
        const float w = (float) textWidth (s.label (true), slot.label);
        g.drawText (slot.label, juce::Rectangle<float> (slot.x0 + 1, sys.bounds.getY(), w + 4, 16), juce::Justification::centredLeft, false);
        g.setColour (s.border);
        g.fillRect (slot.x0 + w + 8, sys.bounds.getY() + 8, std::max (0.0f, slot.x1 - slot.x0 - w - 16), 1.0f);
    }
    g.setColour (s.barLine);
    g.fillRect (left - 0.5f, top, 1.0f, bottom - top);
    for (const auto& b : sys.bars)
    {
        g.setColour (s.barLine);
        g.fillRect (b.bounds.getRight() - 0.5f, top, 1.0f, bottom - top);
        if (b.barIndex + 1 == (int) owner_.session_.result().riff.bars.size())
            g.fillRect (b.bounds.getRight() - 4, top, 2.0f, bottom - top);

        auto head = b.header.reduced (2, 0);
        const auto name = "Takt " + juce::String (b.barIndex + 1);
        g.setFont (s.label());
        g.setColour (s.textSecondary);
        g.drawText (name, head.removeFromLeft ((float) textWidth (s.label(), name) + 8), juce::Justification::centredLeft, false);
        head.removeFromLeft (40 + 8);                   // room of the "neu" button, see placeBarButtons
        if (owner_.hardBars_.contains (b.barIndex))
        {
            Look::drawIcon (g, Icon::Warning, head.removeFromLeft (14).withSizeKeepingCentre (13, 13), s.warn, s.iconStroke);
            head.removeFromLeft (4);
            const auto text = de ("viele Lagenwechsel");
            if (head.getWidth() >= (float) textWidth (s.small(), text))
            {
                g.setFont (s.small());
                g.setColour (s.warn);
                g.drawText (text, head, juce::Justification::centredLeft, false);
            }
        }
        if (b.showSig)
        {
            const auto num = b.sigText.upToFirstOccurrenceOf ("/", false, false), den = b.sigText.fromFirstOccurrenceOf ("/", false, false);
            const float mid = (top + bottom) / 2;
            g.setFont (s.font (19, true));
            g.setColour (s.text);
            const juce::Rectangle<float> box (b.bounds.getX() + 3, mid - 22, TabMetrics {}.sigWidth, 22);
            g.drawText (num, box, juce::Justification::centred, false);
            g.drawText (den, box.translated (0, 22), juce::Justification::centred, false);
        }
    }
    g.setFont (s.small());
    for (std::size_t i = 0; i < sys.cycleMarks.size(); ++i)
    {
        const auto& mark = sys.cycleMarks[i];
        const float x = mark.x - 8;
        g.setColour (s.textSecondary);
        const float dashes[] = { 3, 3 };
        g.drawDashedLine ({ x, sys.strokeY - 6, x, sys.cycleY + 14 }, dashes, 2, 1.0f);
        const auto text = "Zyklus " + juce::String (mark.number);
        const float room = (i + 1 < sys.cycleMarks.size() ? sys.cycleMarks[i + 1].x - 8 : sys.bounds.getRight()) - x - 6;
        const bool full = room >= (float) textWidth (s.small(), text);
        g.drawText (full ? text : juce::String (mark.number), juce::Rectangle<float> (x + 4, sys.cycleY, room, 14), juce::Justification::centredLeft, false);
    }
}

void TabView::Canvas::paintMarks (juce::Graphics& g, const TabSystem& sys) const
{
    const auto& s = Look::of (*this);
    const juce::PathStrokeType thin (1.3f);
    for (const auto& st : sys.stems)
    {
        if (st.rest || st.continued)
            continue;
        const float x = st.x, y = sys.strokeY;
        juce::Path p;
        if (st.stroke == riff::Stroke::Down)
        {
            p.startNewSubPath (x - 3.5f, y + 4);
            p.lineTo (x - 3.5f, y - 3.5f);
            p.lineTo (x + 3.5f, y - 3.5f);
            p.lineTo (x + 3.5f, y + 4);
        }
        else if (st.stroke == riff::Stroke::Up)
        {
            p.startNewSubPath (x - 3, y - 4);
            p.lineTo (x, y + 4);
            p.lineTo (x + 3, y - 4);
        }
        g.setColour (s.textMuted);
        g.strokePath (p, thin);

        // Notes without a stroke of their own say how they are sounded.
        const char* letter = (st.artic & riff::HammerOn) != 0 ? "H" : (st.artic & riff::PullOff) != 0 ? "P" : (st.artic & riff::Tap) != 0 ? "T" : nullptr;
        if (letter != nullptr)
        {
            g.setColour (s.text);
            g.setFont (s.small (true));
            g.drawText (letter, juce::Rectangle<float> (x - 8, y - 7, 16, 14), juce::Justification::centred, false);
        }
        if ((st.artic & riff::Accent) != 0)
        {
            juce::Path a;
            a.startNewSubPath (x - 4, sys.accentY - 3.5f);
            a.lineTo (x + 4, sys.accentY);
            a.lineTo (x - 4, sys.accentY + 3.5f);
            g.setColour (s.text);
            g.strokePath (a, juce::PathStrokeType (1.6f));
        }
        else if ((st.artic & riff::Staccato) != 0)
        {
            g.setColour (s.text);
            g.fillEllipse (x - 1.5f, sys.accentY - 1.5f, 3, 3);
        }
    }
    g.setFont (s.font (10, true));
    g.setColour (s.textSecondary);
    const float label = (float) textWidth (s.font (10, true), "P.M.");
    for (const auto& pm : sys.palmMutes)
    {
        g.drawText ("P.M.", juce::Rectangle<float> (pm.x0, sys.palmMuteY - 7, label + 2, 14), juce::Justification::centredLeft, false);
        if (pm.x1 - pm.x0 > label + 8)
        {
            const float dashes[] = { 4, 3 };
            g.drawDashedLine ({ pm.x0 + label + 4, sys.palmMuteY, pm.x1, sys.palmMuteY }, dashes, 2, 1.0f);
            g.fillRect (pm.x1 - 0.5f, sys.palmMuteY, 1.0f, 5.0f);
        }
    }
}

void TabView::Canvas::paintNumbers (juce::Graphics& g, const TabSystem& sys) const
{
    const auto& s = Look::of (*this);
    const auto& events = owner_.session_.result().riff.events;
    g.setFont (s.font (12.5f, true));
    for (const auto& f : sys.frets)
    {
        const auto artic = events[(size_t) f.eventIndex].artic;
        const auto c = f.bounds.getCentre();
        g.setColour (s.panel);
        g.fillRect (f.bounds.expanded (1, 0));
        const bool cross = f.text == "x";
        g.setColour (cross ? s.textSecondary : s.text);
        g.drawText (f.text, f.bounds.expanded (6, 2), juce::Justification::centred, false);
        if ((artic & riff::SlideIn) != 0)
            g.drawLine (f.bounds.getX() - 7, c.y + 4, f.bounds.getX() - 1, c.y - 4, 1.4f);
        if ((artic & riff::Bend) != 0)
        {
            juce::Path p;
            const float x = f.bounds.getRight() + 1;
            p.startNewSubPath (x, c.y);
            p.quadraticTo (x + 5, c.y, x + 5, c.y - 8);
            g.strokePath (p, juce::PathStrokeType (1.3f));
            juce::Path head;
            head.addTriangle (x + 2.5f, c.y - 7, x + 7.5f, c.y - 7, x + 5, c.y - 11);
            g.fillPath (head);
        }
        if ((artic & (riff::Pinch | riff::Harmonic)) != 0)
        {
            juce::Path d;
            const float rx = f.bounds.getWidth() / 2 + 4, ry = 9;
            d.startNewSubPath (c.x, c.y - ry);
            d.lineTo (c.x + rx, c.y);
            d.lineTo (c.x, c.y + ry);
            d.lineTo (c.x - rx, c.y);
            d.closeSubPath();
            g.strokePath (d, juce::PathStrokeType (1.2f));
        }
    }
    if (owner_.selected_ < 0)
        return;
    juce::Rectangle<float> box;
    for (const auto& f : sys.frets)
        if (f.eventIndex == owner_.selected_)
            box = box.isEmpty() ? f.bounds : box.getUnion (f.bounds);
    if (! box.isEmpty())
    {
        g.setColour (s.accent);
        g.drawRoundedRectangle (box.expanded (3.5f, 2.5f), s.radiusSmall, hasKeyboardFocus (false) ? 2.0f : 1.5f);
    }
}

void TabView::Canvas::paintRhythm (juce::Graphics& g, const TabSystem& sys) const
{
    const auto& s = Look::of (*this);
    const float top = sys.rhythmY + 4, bottom = sys.rhythmY + 24;
    const auto& stems = sys.stems;
    g.setColour (s.textSecondary);
    for (std::size_t i = 0; i < stems.size(); ++i)
    {
        const auto& st = stems[i];
        if (st.rest)
            drawRest (g, st.type, st.x, sys.rhythmY + 14);
        else if (st.type == 1)
            g.drawEllipse (st.x - 4, sys.rhythmY + 10, 8, 6, 1.4f);
        else
            g.fillRect (st.x - 0.65f, st.type == 2 ? top + 9 : top, 1.3f, bottom - (st.type == 2 ? top + 9 : top));
        for (int d = 0; d < st.dots; ++d)
            g.fillEllipse (st.x + (st.rest ? 6.0f : 3.5f) + (float) d * 4, sys.rhythmY + 12, 2.5f, 2.5f);

        const int beams = st.rest ? 0 : beamsOf (st.type);
        const bool left = i > 0 && st.beamGroup >= 0 && stems[i - 1].beamGroup == st.beamGroup;
        const bool right = i + 1 < stems.size() && st.beamGroup >= 0 && stems[i + 1].beamGroup == st.beamGroup;
        for (int k = 0; k < beams; ++k)
        {
            const float y = bottom - 3 - (float) k * 4.5f;
            if (st.beamGroup < 0)
            {
                juce::Path flag;
                flag.startNewSubPath (st.x, y + 3);
                flag.quadraticTo (st.x + 5, y + 1, st.x + 5.5f, y - 5);
                g.strokePath (flag, juce::PathStrokeType (1.4f));
            }
            else if (right && beamsOf (stems[i + 1].type) > k)
                g.fillRect (st.x - 0.65f, y, stems[i + 1].x - st.x + 1.3f, 3.0f);
            else if (! left || beamsOf (stems[i - 1].type) <= k)
                g.fillRect (right ? st.x : st.x - 6, y, 6.0f, 3.0f);
        }
        if (st.tieToNext)
        {
            const float x1 = i + 1 < stems.size() ? stems[i + 1].x - 2 : sys.bounds.getRight();
            juce::Path tie;
            tie.startNewSubPath (st.x + 2, sys.rhythmY + 3);
            tie.quadraticTo ((st.x + x1) / 2, sys.rhythmY - 3, x1, sys.rhythmY + 3);
            g.strokePath (tie, juce::PathStrokeType (1.2f));
        }
    }
    // One 3 under every triplet group.
    g.setFont (s.font (9.5f, true));
    for (std::size_t i = 0; i < stems.size();)
    {
        std::size_t end = i + 1;
        while (stems[i].beamGroup >= 0 && end < stems.size() && stems[end].beamGroup == stems[i].beamGroup)
            ++end;
        if (stems[i].triplet)
            g.drawText ("3", juce::Rectangle<float> ((stems[i].x + stems[end - 1].x) / 2 - 8, bottom, 16, 10), juce::Justification::centred, false);
        i = end;
    }
}
}
