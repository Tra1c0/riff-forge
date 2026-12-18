#include "ui/ParamPanel.h"

#include "riffcore/Playability.h"

#include <algorithm>

namespace riffapp
{
namespace
{
constexpr int kNameHeight = 18, kRowGap = 10, kLeft = 28, kRight = 12, kHeader = 30, kResetWidth = 22;

bool isLimit (const std::string& path) { return path.starts_with ("playability.") && path != "playability.level"; }

std::vector<std::pair<std::string, riff::Json>> limitsOf (const riff::PlayabilityParams& p)
{
    return { { "playability.maxSpan", p.maxSpan }, { "playability.maxFret", p.maxFret },
             { "playability.maxShiftsPerBar", p.maxShiftsPerBar }, { "playability.maxDownpickNpsX10", p.maxDownpickNpsX10 },
             { "playability.maxAlternateNpsX10", p.maxAlternateNpsX10 } };
}
}

// --- ParamRow ----------------------------------------------------------------

ParamRow::ParamRow (const ParamDesc& d)
    : desc_ (d), name_ (d.label), badge_ ({}, TextLabel::Tone::Muted), error_ ({}, TextLabel::Tone::Warn),
      reset_ ("reset", {}, AppButton::Kind::Ghost, Icon::Undo), editor_ (makeEditor (d))
{
    name_.setTooltip (d.help);
    badge_.setSmall (true);
    badge_.setJustification (juce::Justification::centredRight);
    error_.setSmall (true);
    reset_.setTitle (d.label + de (" zurücksetzen"));
    reset_.setTooltip (de ("Auf den Wert des Presets zurücksetzen"));
    reset_.onClick = [this] { if (onReset) onReset(); };
    editor_->onValue = [this] (const riff::Json& v) { if (onValue) onValue (v); };
    editor_->onError = [this] (const juce::String& text)
    {
        if (text == error_.text())
            return;
        error_.setText (text);
        error_.setTooltip (text);
        if (onHeightChanged)
            onHeightChanged();
    };
    addAndMakeVisible (name_);
    addAndMakeVisible (badge_);
    addChildComponent (reset_);
    addChildComponent (error_);
    addAndMakeVisible (*editor_);
}

void ParamRow::show (const FlatParams& current, const FlatParams& defaults, const riff::Preset& preset, const riff::SourceRegistry& reg)
{
    const auto value = current.find (desc_.path), original = defaults.find (desc_.path);
    if (value == current.end())
        return;
    const bool changed = original != defaults.end() && ! (original->second == value->second);
    badge_.setText (changed ? de ("geändert") : sourceBadge (preset, desc_.path));
    badge_.setTone (changed ? TextLabel::Tone::Accent : TextLabel::Tone::Muted);
    badge_.setTooltip (changed ? de ("Der Wert weicht vom Preset ab; die Quelle gilt dann nicht mehr.")
                               : sourceTooltip (preset, reg, desc_.path));
    reset_.setVisible (changed);
    error_.setText ({});
    editor_->show (value->second, current);
}

bool ParamRow::badgeBesideName (int width) const
{
    return name_.idealWidth() + 8 + badge_.idealWidth() + (reset_.isVisible() ? kResetWidth : 0) <= width - kLeft - kRight;
}

int ParamRow::heightFor (int width) const
{
    return kNameHeight + (badgeBesideName (width) ? 0 : kNameHeight - 2) + 2 + editor_->preferredHeight()
           + (errorText().isEmpty() ? 0 : kNameHeight) + kRowGap;
}

void ParamRow::resized()
{
    auto area = getLocalBounds().withTrimmedLeft (kLeft).withTrimmedRight (kRight).withTrimmedBottom (kRowGap);
    auto line = area.removeFromTop (kNameHeight);
    const bool beside = badgeBesideName (getWidth());
    if (! beside)
    {
        name_.setBounds (line);
        line = area.removeFromTop (kNameHeight - 2);
    }
    if (reset_.isVisible())
        reset_.setBounds (line.removeFromRight (kResetWidth).withSizeKeepingCentre (kResetWidth, line.getHeight()));
    badge_.setJustification (beside ? juce::Justification::centredRight : juce::Justification::centredLeft);
    const int badgeWidth = juce::jmin (line.getWidth(), badge_.idealWidth());
    if (beside)
    {
        badge_.setBounds (line.removeFromRight (badgeWidth));
        name_.setBounds (line.withTrimmedRight (8));
    }
    else
        badge_.setBounds (line.removeFromLeft (badgeWidth));
    area.removeFromTop (2);
    editor_->setBounds (area.removeFromTop (editor_->preferredHeight()));
    error_.setVisible (errorText().isNotEmpty());
    error_.setBounds (area);
}

// --- ParamPanel ----------------------------------------------------------------

ParamPanel::ParamPanel (Session& s)
    : session_ (s), title_ ("Parameter", TextLabel::Tone::Primary),
      reload_ ("reloadPresets", "Presets neu laden", AppButton::Kind::Secondary)
{
    setComponentID ("paramPanel");
    for (const auto& d : paramTable())
    {
        if (groups_.empty() || groups_.back().header->getButtonText() != d.group)
        {
            Group g;
            g.header = std::make_unique<AppButton> ("group" + juce::String ((int) groups_.size()), d.group, AppButton::Kind::Header);
            g.open = groups_.empty();
            g.header->onClick = [this, i = groups_.size()]
            {
                groups_[i].open = ! groups_[i].open;
                arrange();
            };
            list_.addAndMakeVisible (*g.header);
            groups_.push_back (std::move (g));
        }
        auto row = std::make_unique<ParamRow> (d);
        row->onValue = [this, &d] (const riff::Json& v) { commit (d, v); };
        row->onReset = [this, &d] { reset (d); };
        row->onHeightChanged = [this] { arrange(); };
        list_.addChildComponent (*row);
        groups_.back().rows.push_back (std::move (row));
    }
    for (auto& g : groups_)
        g.header->setDetail (juce::String ((int) g.rows.size()));

    search_.setPlaceholder ("Suchen");
    search_.setTitle ("Parameter suchen");
    search_.setSelectAllWhenFocused (false);
    search_.onTextChange = [this]
    {
        view_.setViewPosition (0, 0);
        arrange();
    };
    search_.onFocusLost = nullptr;
    search_.onEscapeKey = [this] { search_.setText ({}, true); };
    reload_.setTooltip (de ("Liest die Preset-Dateien neben dem Programm neu ein, zum Beispiel nach einer Änderung von Hand."));
    reload_.onClick = [this] { if (onReloadPresets) onReloadPresets(); };

    view_.setViewedComponent (&list_, false);
    view_.setScrollBarsShown (true, false);
    addAndMakeVisible (title_);
    addAndMakeVisible (search_);
    addAndMakeVisible (view_);
    addAndMakeVisible (reload_);
    session_.addListener (this);
    refresh();
}

ParamPanel::~ParamPanel() { session_.removeListener (this); }

ParamRow* ParamPanel::rowFor (std::string_view path)
{
    for (auto& g : groups_)
        for (auto& r : g.rows)
            if (r->desc().path == path)
                return r.get();
    return nullptr;
}

juce::Component* ParamPanel::controlFor (std::string_view path)
{
    auto* r = rowFor (path);
    return r != nullptr ? r->control() : nullptr;
}

void ParamPanel::expandAll (bool open)
{
    for (auto& g : groups_)
        g.open = open;
    arrange();
}

void ParamPanel::sessionChanged (unsigned changes)
{
    if ((changes & (Session::ParamsChanged | Session::PresetsChanged)) != 0)
        refresh();
}

void ParamPanel::refresh()
{
    const auto* preset = session_.preset();
    const bool ready = preset != nullptr && session_.hasRiff();
    if (ready)
    {
        const auto current = riff::flatten (riff::toJson (session_.request().params));
        defaults_ = riff::flatten (riff::toJson (riff::sanitize (preset->defaults)));
        for (auto& g : groups_)
            for (auto& r : g.rows)
                r->show (current, defaults_, *preset, session_.sources());
    }
    for (auto& g : groups_)
        for (auto& r : g.rows)
            r->setEnabled (ready && ! session_.legacyRiff());
    arrange();
}

void ParamPanel::arrange()
{
    const int width = view_.getWidth() - view_.getScrollBarThickness();
    if (width <= 0)
        return;
    const auto wanted = search_.getText().trim();
    int y = 4;
    for (auto& g : groups_)
    {
        int matches = 0;
        for (auto& r : g.rows)
            matches += r->desc().label.containsIgnoreCase (wanted) ? 1 : 0;
        const bool open = wanted.isNotEmpty() || g.open;
        g.header->setVisible (matches > 0);
        g.header->setIcon (open ? Icon::ChevronDown : Icon::ChevronRight);
        g.header->setTooltip (open ? "Gruppe zuklappen" : "Gruppe aufklappen");
        if (matches > 0)
        {
            g.header->setBounds (0, y, width, kHeader);
            y += kHeader;
        }
        for (auto& r : g.rows)
        {
            const bool show = open && r->desc().label.containsIgnoreCase (wanted);
            r->setVisible (show);
            if (! show)
                continue;
            const int h = r->heightFor (width);
            r->setBounds (0, y, width, h);
            r->resized();                       // badge or error may have changed at the same size
            y += h;
        }
    }
    list_.setSize (width, y + 8);
}

void ParamPanel::commit (const ParamDesc& d, const riff::Json& value)
{
    if (d.path == "playability.level")
    {
        const auto level = riff::enumFromName<riff::SkillLevel> (value.get<std::string>()).value_or (riff::SkillLevel::Custom);
        auto all = level == riff::SkillLevel::Custom ? std::vector<std::pair<std::string, riff::Json>> {} : limitsOf (riff::playabilityDefaults (level));
        all.emplace_back (d.path, value);
        session_.setParams (all);
    }
    else if (isLimit (d.path) && session_.request().params.playability.level != riff::SkillLevel::Custom)
    {
        const auto now = riff::flatten (riff::toJson (session_.request().params));
        if (! (now.at (d.path) == value))
            session_.setParams ({ { d.path, value }, { "playability.level", riff::enumName (riff::SkillLevel::Custom) } });
    }
    else
        session_.setParam (d.path, value);
    refresh();                                  // the session may have corrected the value
}

void ParamPanel::reset (const ParamDesc& d)
{
    const auto it = defaults_.find (d.path);
    const auto* preset = session_.preset();
    if (it == defaults_.end() || preset == nullptr)
        return;
    if (d.path == "playability.level")
    {
        auto all = limitsOf (preset->defaults.playability);
        all.emplace_back (d.path, it->second);
        session_.setParams (all);
    }
    else if (isLimit (d.path))
    {
        // Back on all five preset limits means back on the level of the preset.
        auto after = riff::flatten (riff::toJson (session_.request().params));
        after[d.path] = it->second;
        bool same = true;
        for (const auto& [path, value] : limitsOf (preset->defaults.playability))
            same = same && after.at (path) == value;
        session_.setParams ({ { d.path, it->second },
                              { "playability.level", same ? defaults_.at ("playability.level") : riff::Json (riff::enumName (riff::SkillLevel::Custom)) } });
    }
    else
        session_.setParam (d.path, it->second);
    refresh();
}

void ParamPanel::focusOfChildComponentChanged (FocusChangeType cause)
{
    auto* focused = getCurrentlyFocusedComponent();
    if (cause != focusChangedByTabKey || focused == nullptr || ! list_.isParentOf (focused))
        return;
    const auto area = list_.getLocalArea (focused, focused->getLocalBounds()).expanded (0, 24);
    auto pos = view_.getViewPosition();
    if (area.getY() < pos.y)
        pos.y = area.getY();
    else if (area.getBottom() > pos.y + view_.getViewHeight())
        pos.y = area.getBottom() - view_.getViewHeight();
    view_.setViewPosition (pos);
}

void ParamPanel::paint (juce::Graphics& g)
{
    const auto& s = Look::of (*this);
    g.fillAll (s.panel);
    g.setColour (s.line);
    g.fillRect (getWidth() - 1, 0, 1, getHeight());
    g.fillRect (0, metrics::panelHeader - 1, getWidth(), 1);
    g.fillRect (0, getHeight() - metrics::panelHeader, getWidth(), 1);
}

void ParamPanel::resized()
{
    auto area = getLocalBounds().withTrimmedRight (1);
    auto top = area.removeFromTop (metrics::panelHeader).withTrimmedBottom (1).withTrimmedLeft (metrics::margin).withTrimmedRight (kRight);
    title_.setBounds (top.removeFromLeft (title_.idealWidth()));
    top.removeFromLeft (metrics::gap + 4);
    search_.setBounds (top.withSizeKeepingCentre (top.getWidth(), metrics::control));
    const auto bottom = area.removeFromBottom (metrics::panelHeader).withTrimmedTop (1);
    reload_.setBounds (bottom.withTrimmedLeft (metrics::margin).withTrimmedRight (kRight).reduced (0, (bottom.getHeight() - metrics::control) / 2));
    view_.setBounds (area);
    arrange();
}
}
