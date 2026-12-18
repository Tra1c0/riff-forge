#include "ui/InfoPanel.h"

#include "state/ExplainText.h"
#include "state/ParamTable.h"

#include <algorithm>

namespace riffapp
{
namespace
{
constexpr int kTabs = 44, kLeft = 16, kRight = 10, kHeading = 30, kMetricRow = 52, kFactRow = 24;

const char* groupOf (const std::string& stage)
{
    static const std::pair<const char*, const char*> table[] = { { "form", "Form" }, { "rhythm", "Rhythmus" }, { "pitch", "Töne" },
                                                                 { "fretboard", "Griffbrett" }, { "technique", "Technik" }, { "drums", "Drums" } };
    for (const auto& [id, name] : table)
        if (stage == id)
            return name;
    return "Spätere Änderungen";
}

struct MetricText
{
    const char* id;
    const char* name;
    const char* help;
};
constexpr MetricText kMetrics[] = {
    { "lhlPerBar", "Synkopierung (LHL je Takt)", "Wie stark der Rhythmus gegen den Schlag gespielt wird. 0 heißt: alles sitzt auf dem Schlag. LHL steht für Longuet-Higgins und Lee." },
    { "wnbd", "Abstand zum Schlag (WNBD)", "Wie weit die Anschläge im Mittel neben dem nächsten Schlag liegen. Höher heißt synkopierter." },
    { "ioiEntropy", "Vielfalt der Notenabstände", "Wie abwechslungsreich die Abstände zwischen den Anschlägen sind. 0 heißt: alle Abstände sind gleich." },
    { "pitchClassEntropy", "Vielfalt der Tonklassen", "Wie viele verschiedene Töne vorkommen und wie gleichmäßig sie verteilt sind. 0 heißt: nur ein Ton." },
    { "grooveConsistency", "Gleichmäßigkeit der Takte", "Wie ähnlich sich aufeinanderfolgende Takte im Rhythmus sind. 1 heißt: alle Takte sind gleich." },
    { "playabilityCostPerNote", "Griffaufwand je Note", "Wie viel die Greifhand je Note zu tun hat: Lagenwechsel, Spannweite und Saitenwechsel. Höher heißt schwerer." } };

juce::String decimal (double v, int places) { return juce::String (v, places).replaceCharacter ('.', ','); }

juce::TextLayout layoutText (const juce::String& text, const juce::Font& font, juce::Colour colour, int width)
{
    juce::AttributedString a;
    a.append (text, font, colour);
    a.setLineSpacing (2);
    juce::TextLayout l;
    l.createLayout (a, (float) width);
    return l;
}

std::vector<std::pair<juce::String, juce::String>> playabilityFacts (const riff::PlayabilityReport& p, const riff::PlayabilityParams& limits)
{
    const bool notes = p.noteEvents > 0;
    const auto none = de ("–");
    return { { de ("Höchster Bund"), notes ? juce::String (p.maxFret) : none },
             { de ("Größte Spannweite"), notes ? juce::String (p.maxSpan) + (p.maxSpan == 1 ? " Bund" : de (" Bünde")) : none },
             { de ("Schnellste Anschläge"), p.peakNpsX10 > 0 ? decimal (p.peakNpsX10 / 10.0, 1) + de (" Töne/s") : none },
             { de ("Lagenwechsel je Takt"), notes ? juce::String (p.maxShiftsInBar) + " (Grenze " + juce::String (limits.maxShiftsPerBar) + ")" : none } };
}
}

std::vector<ExplanationRow> mergeRepeats (std::vector<ExplanationRow> rows)
{
    std::vector<ExplanationRow> out;
    std::vector<int> bars;                  // bars of the entry being built, in order, without repeats
    int first = 0;                          // index in rows of the first member
    const auto flush = [&] (std::size_t last)
    {
        if (last < (std::size_t) first)
            return;
        auto row = rows[(std::size_t) first];
        row.count = (int) (last - (std::size_t) first + 1);
        row.bar = bars.empty() ? -1 : bars.front();
        if (row.count > 1)
        {
            juce::String where;
            if (! bars.empty())
            {
                bool run = bars.size() >= 3;
                for (std::size_t k = 1; k < bars.size(); ++k)
                    run = run && bars[k] == bars[k - 1] + 1;
                juce::StringArray names;
                for (const auto b : bars)
                    names.add (juce::String (b + 1));
                if (bars.size() == 1)
                    where = "Takt " + names[0] + ", " + juce::String (row.count) + de ("-mal");
                else
                    where = juce::String (row.count) + de ("-mal, Takt ") + (run ? names[0] + " bis " + names[names.size() - 1] : names.joinIntoString (", "));
            }
            else
                where = juce::String (row.count) + de ("-mal");
            const auto base = row.text.endsWithChar ('.') ? row.text.dropLastCharacters (1) : row.text;
            row.text = base + " (" + where + ").";
        }
        out.push_back (std::move (row));
    };
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        const bool joins = i > (std::size_t) first && rows[i].group == rows[(std::size_t) first].group
                           && rows[i].text == rows[(std::size_t) first].text && rows[i].source == rows[(std::size_t) first].source;
        if (i > 0 && ! joins)
        {
            flush (i - 1);
            first = (int) i;
            bars.clear();
        }
        if (rows[i].bar >= 0 && std::find (bars.begin(), bars.end(), rows[i].bar) == bars.end())
            bars.push_back (rows[i].bar);
    }
    if (! rows.empty())
        flush (rows.size() - 1);
    return out;
}

juce::String verdictText (riff::Verdict v)
{
    switch (v)
    {
        case riff::Verdict::Within: return "im Zielbereich";
        case riff::Verdict::Below: return "darunter";
        case riff::Verdict::Above: return de ("darüber");
        case riff::Verdict::NoTarget: break;
    }
    return "kein Ziel";
}

InfoPanel::InfoPanel (Session& s)
    : session_ (s), explainTab_ ("tabExplain", de ("Erklärung"), AppButton::Kind::Segment), metricsTab_ ("tabMetrics", "Messwerte", AppButton::Kind::Segment),
      explainList_ (*this), metricList_ (*this)
{
    setComponentID ("infoPanel");
    explainList_.setTitle (de ("Erklärung"));
    metricList_.setTitle ("Messwerte");
    explainTab_.setTooltip (de ("Warum das Riff so ist: jede Entscheidung mit ihrer Quelle"));
    metricsTab_.setTooltip (de ("Zahlen zum Riff und der übliche Bereich des Genres"));
    explainTab_.onClick = [this] { showTab (false); };
    metricsTab_.onClick = [this] { showTab (true); };
    explainView_.setViewedComponent (&explainList_, false);
    metricsView_.setViewedComponent (&metricList_, false);
    for (auto* v : { &explainView_, &metricsView_ })
    {
        v->setScrollBarsShown (true, false);
        addChildComponent (v);
    }
    addAndMakeVisible (explainTab_);
    addAndMakeVisible (metricsTab_);
    session_.addListener (this);
    showTab (false);
    refresh();
}

InfoPanel::~InfoPanel() { session_.removeListener (this); }

void InfoPanel::showTab (bool metrics)
{
    explainTab_.setToggleState (! metrics, juce::dontSendNotification);
    metricsTab_.setToggleState (metrics, juce::dontSendNotification);
    explainView_.setVisible (! metrics);
    metricsView_.setVisible (metrics);
    repaint();
}

void InfoPanel::sessionChanged (unsigned changes)
{
    if ((changes & (Session::RiffChanged | Session::PresetsChanged)) != 0)
        refresh();
}

void InfoPanel::refresh()
{
    rows_.clear();
    metrics_.clear();
    if (session_.hasRiff())
    {
        // A riff from the style profile brings its own German lines instead of the generator's explanation.
        for (const auto& line : session_.styleLines())
        {
            ExplanationRow row;
            row.group = de ("Stil aus Profil");
            row.text = juce::String::fromUTF8 (line.c_str());
            rows_.push_back (std::move (row));
        }
        for (const auto& e : session_.styleRiff() ? riff::Explanation() : session_.result().riff.explanation)
        {
            ExplanationRow row;
            row.group = de (groupOf (e.stage));
            // The source gets a line of its own, so it leaves the sentence.
            const auto full = explainText (e, session_.sources());
            const int cut = full.lastIndexOf (" (Quelle: ");
            row.text = cut >= 0 ? full.substring (0, cut) + "." : full;
            row.source = cut >= 0 ? full.substring (cut + 10).upToLastOccurrenceOf (")", false, false) : sourceName (e.source);
            row.sourceTip = sourceDetails (session_.sources(), e.source);
            row.bar = e.bar;
            rows_.push_back (std::move (row));
        }
        // Groups in a fixed order, entries inside a group as the generator made them.
        const juce::StringArray order { de ("Stil aus Profil"), "Form", "Rhythmus", de ("Töne"), "Griffbrett", "Technik", "Drums", de ("Spätere Änderungen") };
        std::stable_sort (rows_.begin(), rows_.end(), [&] (const auto& a, const auto& b) { return order.indexOf (a.group) < order.indexOf (b.group); });
        rows_ = mergeRepeats (std::move (rows_));

        const auto* preset = session_.preset();
        for (const auto& m : riff::metricRows (session_.result().metrics, preset != nullptr ? preset->targets : riff::MetricTargets {}))
        {
            MetricLine line { juce::String (m.id), {}, decimal (m.value, 2), verdictText (m.verdict), m };
            for (const auto& t : kMetrics)
                if (m.id == t.id)
                {
                    line.name = de (t.name);
                    line.help = de (t.help);
                }
            metrics_.push_back (std::move (line));
        }
    }
    // The lists are painted, so a screen reader gets their content as text.
    juce::String spoken;
    for (const auto& row : rows_)
        spoken << row.text << " " << row.source << ". ";
    explainList_.setDescription (spoken.isEmpty() ? de ("Noch keine Erklärung.") : spoken);
    spoken = {};
    for (const auto& m : metrics_)
        spoken << m.name << ": " << m.value << ", " << m.verdict << ". ";
    metricList_.setDescription (spoken.isEmpty() ? de ("Noch keine Messwerte.") : spoken);
    arrange();
}

juce::StringArray InfoPanel::warningTexts() const
{
    juce::StringArray out;
    for (const auto& v : session_.result().playability.violations)
    {
        const char* what = "";
        switch (v.kind)
        {
            case riff::ViolationKind::Span: what = "zu große Spannweite"; break;
            case riff::ViolationKind::MaxFret: what = "Bund über der Grenze"; break;
            case riff::ViolationKind::DownpickSpeed: what = "zu schnell für Abschläge"; break;
            case riff::ViolationKind::AlternateSpeed: what = "zu schnell für Wechselschlag"; break;
            case riff::ViolationKind::Unsolved: what = "Ton ohne Griff"; break;
            case riff::ViolationKind::ShiftsPerBar: what = "viele Lagenwechsel"; break;
        }
        out.addIfNotAlreadyThere ("Takt " + juce::String (v.bar + 1) + ": " + de (what));
    }
    return out;
}

void InfoPanel::arrange()
{
    const int width = explainView_.getWidth() - explainView_.getScrollBarThickness();
    if (width <= 0)
        return;
    explainList_.arrange (width);
    metricList_.arrange (width);
    repaint();
}

void InfoPanel::paint (juce::Graphics& g)
{
    const auto& s = Look::of (*this);
    g.fillAll (s.panel);
    g.setColour (s.line);
    g.fillRect (0, 0, 1, getHeight());
    const auto frame = explainTab_.getBounds().getUnion (metricsTab_.getBounds()).expanded (2).toFloat();
    g.setColour (s.raised);
    g.fillRoundedRectangle (frame, s.radius + 1);
    g.setColour (s.border);
    g.drawRoundedRectangle (frame.reduced (0.5f), s.radius + 1, s.borderWidth);
    if (! session_.hasRiff())
    {
        g.setColour (s.textSecondary);
        g.setFont (s.body());
        g.drawFittedText (de ("Hier steht, warum das Riff so ist, sobald es eins gibt."), getLocalBounds().reduced (24), juce::Justification::centred, 3, 1.0f);
    }
}

void InfoPanel::resized()
{
    auto area = getLocalBounds().withTrimmedLeft (1);
    auto top = area.removeFromTop (kTabs).reduced (12, (kTabs - metrics::control) / 2).reduced (2);
    explainTab_.setBounds (top.removeFromLeft (top.getWidth() / 2));
    metricsTab_.setBounds (top);
    explainView_.setBounds (area);
    metricsView_.setBounds (area);
    arrange();
}

// --- explanation ---------------------------------------------------------------

void InfoPanel::ExplanationList::arrange (int width)
{
    const auto& s = Look::of (*this);
    items_.clear();
    barButtons_.clear();
    const int inner = width - kLeft - kRight;
    int y = 0;
    juce::String group;
    for (std::size_t i = 0; i < owner_.rows_.size(); ++i)
    {
        const auto& row = owner_.rows_[i];
        if (row.group != group)
        {
            group = row.group;
            Item h;
            h.heading = group;
            h.area = { kLeft, y, inner, kHeading };
            items_.push_back (std::move (h));
            y += kHeading;
        }
        Item item;
        item.row = (int) i;
        item.text = layoutText (row.text, s.font (12.5f), s.text, inner);
        const int textHeight = (int) std::ceil (item.text.getHeight());
        item.area = { kLeft, y, inner, textHeight + 6 + 18 + 7 };
        int x = kLeft;
        const int lineY = y + textHeight + 5;
        if (row.bar >= 0)
        {
            auto* b = barButtons_.add (new AppButton ("gotoBar" + juce::String (row.bar), "T" + juce::String (row.bar + 1), AppButton::Kind::Secondary));
            b->setTooltip ("Takt " + juce::String (row.bar + 1) + " in der Tabulatur zeigen");
            b->setTitle ("Takt " + juce::String (row.bar + 1) + " zeigen");
            b->onClick = [this, bar = row.bar] { if (owner_.onShowBar) owner_.onShowBar (bar); };
            b->setBounds (x, lineY, 34, 18);
            addAndMakeVisible (b);
            x += 34 + 8;
        }
        item.source = { x, lineY, juce::jmin (kLeft + inner - x, textWidth (s.small(), row.source) + 2), 18 };
        y = item.area.getBottom();
        items_.push_back (std::move (item));
    }
    setSize (width, y + 12);
}

void InfoPanel::ExplanationList::paint (juce::Graphics& g)
{
    const auto& s = Look::of (*this);
    const auto clip = g.getClipBounds();
    for (std::size_t i = 0; i < items_.size(); ++i)
    {
        const auto& it = items_[i];
        if (! it.area.intersects (clip))
            continue;
        if (it.row < 0)
        {
            g.setColour (s.textSecondary);
            g.setFont (s.label (true));
            g.drawText (it.heading, it.area.withTrimmedTop (8), juce::Justification::centredLeft, false);
            continue;
        }
        it.text.draw (g, it.area.toFloat().withTrimmedTop (2));
        g.setColour (s.textMuted);
        g.setFont (s.small());
        g.drawText (owner_.rows_[(size_t) it.row].source, it.source, juce::Justification::centredLeft, true);
        if (i + 1 < items_.size() && items_[i + 1].row >= 0)
        {
            g.setColour (s.line);
            g.fillRect (it.area.getX(), it.area.getBottom() - 2, it.area.getWidth(), 1);
        }
    }
}

juce::String InfoPanel::ExplanationList::getTooltip()
{
    const auto p = getMouseXYRelative();
    for (const auto& it : items_)
        if (it.row >= 0 && it.source.contains (p))
            return owner_.rows_[(size_t) it.row].sourceTip;
    return {};
}

// --- metrics -------------------------------------------------------------------

void InfoPanel::MetricList::arrange (int width)
{
    const auto& s = Look::of (*this);
    const int inner = width - kLeft - kRight;
    tips_.clear();
    warnings_.clear();
    note_ = {};
    if (owner_.metrics_.empty())
        return setSize (width, 1);
    int y = 4;
    for (const auto& m : owner_.metrics_)
    {
        juce::String tip = m.help;
        if (m.raw.target.set)
            tip << " Ziel: " << decimal (m.raw.target.lo, 2) << " bis " << decimal (m.raw.target.hi, 2) << " (" << sourceName (m.raw.target.source) << ").";
        tips_.push_back ({ { kLeft, y, inner, kMetricRow }, tip });
        y += kMetricRow;
    }
    y += kHeading + 4 * kFactRow + kFactRow;
    for (const auto& w : owner_.warningTexts())
    {
        warnings_.push_back (layoutText (w, s.font (12.5f), s.warn, inner));
        y += (int) std::ceil (warnings_.back().getHeight()) + 4;
    }
    note_ = layoutText (de ("Zielbereiche stammen aus eigenen Referenz-Riffs (Praxis-Default)."), s.small(), s.textMuted, inner);
    setSize (width, y + 12 + (int) std::ceil (note_.getHeight()) + 12);
}

void InfoPanel::MetricList::paint (juce::Graphics& g)
{
    const auto& s = Look::of (*this);
    if (owner_.metrics_.empty())
        return;
    const int inner = getWidth() - kLeft - kRight;
    for (std::size_t i = 0; i < owner_.metrics_.size(); ++i)
    {
        const auto& m = owner_.metrics_[i];
        auto area = tips_[i].area;
        g.setColour (s.line);
        g.fillRect (area.removeFromBottom (1));
        auto line = area.removeFromTop (26);
        g.setColour (s.text);
        g.setFont (s.font (12.5f, true));
        g.drawText (m.value, line.removeFromRight (48), juce::Justification::centredRight, false);
        g.setFont (s.font (12.5f));
        g.drawText (m.name, line, juce::Justification::centredLeft, true);

        const bool outside = m.raw.verdict == riff::Verdict::Below || m.raw.verdict == riff::Verdict::Above;
        auto lower = area.removeFromTop (18);
        g.setColour (outside ? s.warn : s.textSecondary);
        g.setFont (s.small());
        g.drawText (m.verdict, lower.removeFromRight (88), juce::Justification::centredRight, false);
        const auto track = lower.withTrimmedRight (8).toFloat().withSizeKeepingCentre ((float) lower.getWidth() - 8, 6);
        const auto& t = m.raw.target;
        const double end = std::max ({ m.raw.value * 1.15, t.set ? t.hi * 1.4 : 0.0, 1.0 });
        const auto at = [&] (double v) { return track.getX() + track.getWidth() * (float) juce::jlimit (0.0, 1.0, v / end); };
        g.setColour (s.track);
        g.fillRoundedRectangle (track, 3);
        if (t.set)
        {
            g.setColour (s.targetBand);
            g.fillRoundedRectangle (track.withLeft (at (t.lo)).withRight (std::max (at (t.hi), at (t.lo) + 4)), 3);
        }
        g.setColour (outside ? s.warn : s.text);
        g.fillRoundedRectangle (juce::jlimit (track.getX(), track.getRight() - 3, at (m.raw.value) - 1.5f), track.getY() - 4, 3, 14, 1);
    }

    int y = tips_.back().area.getBottom();
    g.setColour (s.textSecondary);
    g.setFont (s.label (true));
    g.drawText ("Spielbarkeit", kLeft, y + 8, inner, kHeading - 8, juce::Justification::centredLeft, false);
    y += kHeading;
    const auto fact = [&] (const juce::String& name, const juce::String& value)
    {
        g.setFont (s.font (12.5f));
        g.setColour (s.text);
        g.drawText (value, kLeft, y, inner, kFactRow, juce::Justification::centredRight, false);
        g.setColour (s.textSecondary);
        g.drawText (name, kLeft, y, inner - textWidth (s.font (12.5f), value) - 8, kFactRow, juce::Justification::centredLeft, true);
        y += kFactRow;
    };
    for (const auto& [name, value] : playabilityFacts (owner_.session_.result().playability, owner_.session_.request().params.playability))
        fact (name, value);
    fact ("Warnungen", warnings_.empty() ? juce::String ("keine") : juce::String ((int) warnings_.size()));
    for (const auto& w : warnings_)
    {
        w.draw (g, { (float) kLeft, (float) y, (float) inner, w.getHeight() });
        y += (int) std::ceil (w.getHeight()) + 4;
    }
    note_.draw (g, { (float) kLeft, (float) y + 12, (float) inner, note_.getHeight() });
}

juce::String InfoPanel::MetricList::getTooltip()
{
    const auto p = getMouseXYRelative();
    for (const auto& t : tips_)
        if (t.area.contains (p))
            return t.tip;
    return {};
}
}
