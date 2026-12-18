#include "ui/ParamControls.h"

#include "riffcore/Model.h"
#include "riffcore/Time.h"

#include <algorithm>

namespace riffapp
{
namespace
{
/** Shown with one decimal: permille as percent, tenths of notes per second as notes per second. */
bool inTenths (const ParamDesc& d) { return d.unit == "%" || d.unit.startsWith ("x0,1"); }
bool isDecimal (const ParamDesc& d) { return inTenths (d) || d.ticks != TickDisplay::None; }
double msPerTick (int bpm) { return 60000.0 / (juce::jmax (1, bpm) * (double) riff::kPpq); }

/** Decimal comma, at most `places` digits, no trailing zeros. */
juce::String decimalText (double v, int places)
{
    auto text = juce::String (v, places);
    while (text.contains (".") && (text.endsWithChar ('0') || text.endsWithChar ('.')))
        text = text.dropLastCharacters (1);
    return text.replaceCharacter ('.', ',');
}
juce::String shownUnit (const ParamDesc& d) { return d.unit.startsWith ("x0,1") ? de ("Töne/s") : d.unit; }

/** Values that hand the decision to the program. fallback is used when the switch is turned off. */
struct Special
{
    int value;
    const char* text;
    int fallback;
};

std::optional<Special> specialOf (const ParamDesc& d)
{
    static const std::map<std::string, Special> table {
        { "rhythm.densityPermille", { -1, "von den Zellen bestimmt", 500 } },
        { "rhythm.syncopationTarget", { -1, "von den Zellen bestimmt", 4 } },
        { "rhythm.cellLength", { 0, "ein Takt", riff::kWhole } },
        { "pitch.rootMidi", { -1, "tiefste Leersaite", 40 } },
        { "pitch.positionFret", { -1, "automatisch", 5 } },
        { "pitch.pitchCycleLength", { 0, "wie Rhythmuszyklus", 7 } } };
    if (const auto it = table.find (d.path); it != table.end())
        return it->second;
    if (d.autoValue)
        return Special { *d.autoValue, "automatisch", d.min };
    return std::nullopt;
}

int intOf (const riff::Json& j) { return j.is_number_integer() || j.is_number_unsigned() ? j.get<int>() : 0; }

juce::String noteName (int midi)
{
    riff::Instrument i;
    i.openMidi = { midi };
    return juce::String (riff::tuningText (i));
}

// --- one number --------------------------------------------------------------

class IntEditor : public ParamEditor
{
public:
    explicit IntEditor (const ParamDesc& d) : desc_ (d), special_ (specialOf (d)), unit_ (shownUnit (d)), slider_ ("slider")
    {
        field_.setTitle (d.label);
        field_.setInputRestrictions (7, isDecimal (d) ? "0123456789,." : "-0123456789");
        field_.onCommit = [this]
        {
            const auto v = parseNumber (desc_, field_.getText(), bpm_);
            field_.setError (! v);
            if (! v)
                return onError (de ("Bitte eine Zahl von ") + shownNumber (desc_, desc_.min, bpm_) + " bis " + shownNumber (desc_, desc_.max, bpm_) + " eingeben.");
            onError ({});
            onValue (*v);
        };
        slider_.setTitle (d.label);
        const int step = desc_.ticks == TickDisplay::Quarters ? riff::k32nd : desc_.unit == "%" ? 10 : 1;
        slider_.setRange (d.min, d.max, step);
        slider_.onPreview = [this] { field_.show (shownNumber (desc_, (int) slider_.getValue(), bpm_)); };
        slider_.onCommit = [this] { onError ({}); onValue ((int) slider_.getValue()); };
        addAndMakeVisible (field_);
        addAndMakeVisible (slider_);
        if (unit_.text().isNotEmpty())
            addAndMakeVisible (unit_);
        if (special_)
        {
            automatic_.setComponentID ("automatic");
            automatic_.setButtonText (de (special_->text));
            automatic_.onClick = [this] { onError ({}); onValue (automatic_.getToggleState() ? special_->value : lastNumber_); };
            lastNumber_ = special_->fallback;
            addAndMakeVisible (automatic_);
        }
    }

    int preferredHeight() const override { return metrics::control + (special_ ? 24 : 0); }
    juce::Component* main() override { return &slider_; }

    void show (const riff::Json& value, const FlatParams& all) override
    {
        const int v = intOf (value);
        if (const auto bpm = all.find ("global.bpm"); bpm != all.end())
            bpm_ = intOf (bpm->second);
        const bool automatic = special_ && v == special_->value;
        if (! automatic)
            lastNumber_ = v;
        else if (desc_.path == "pitch.rootMidi")
            if (const auto tuning = riff::parseTuning (all.at ("global.instrument.tuning").get<std::string>()))
                lastNumber_ = tuning->openMidi.front();
        automatic_.setToggleState (automatic, juce::dontSendNotification);
        field_.show (shownNumber (desc_, lastNumber_, bpm_));
        field_.setEnabled (! automatic);
        slider_.setEnabled (! automatic);
        slider_.setValue (lastNumber_, juce::dontSendNotification);
        unit_.setEnabled (! automatic);
        if (desc_.path == "pitch.rootMidi")
            unit_.setText (noteName (lastNumber_));
    }

    void resized() override
    {
        auto area = getLocalBounds();
        if (special_)
            automatic_.setBounds (area.removeFromTop (24).withTrimmedBottom (4));
        field_.setBounds (area.removeFromLeft (inTenths (desc_) ? 48 : 54));
        area.removeFromLeft (4);
        if (unit_.text().isNotEmpty())
        {
            unit_.setBounds (area.removeFromLeft (juce::jmax (18, unit_.idealWidth())));
            area.removeFromLeft (4);
        }
        slider_.setBounds (area);
    }

private:
    const ParamDesc& desc_;
    std::optional<Special> special_;
    int lastNumber_ = 0;
    int bpm_ = 120;
    Field field_ { "number" };
    TextLabel unit_;
    AppSlider slider_;
    juce::ToggleButton automatic_;
};

// --- yes/no ------------------------------------------------------------------

class BoolEditor : public ParamEditor
{
public:
    explicit BoolEditor (const ParamDesc& d)
    {
        button_.setTitle (d.label);
        button_.onClick = [this] { onValue (button_.getToggleState()); };
        addAndMakeVisible (button_);
    }
    int preferredHeight() const override { return 22; }
    juce::Component* main() override { return &button_; }
    void show (const riff::Json& v, const FlatParams&) override
    {
        const bool on = v.is_boolean() && v.get<bool>();
        button_.setToggleState (on, juce::dontSendNotification);
        button_.setButtonText (on ? "An" : "Aus");
    }
    void resized() override { button_.setBounds (getLocalBounds()); }

private:
    juce::ToggleButton button_;
};

// --- choice from a list --------------------------------------------------------

class ChoiceEditor : public ParamEditor
{
public:
    explicit ChoiceEditor (const ParamDesc& d) : desc_ (d)
    {
        box_.setTitle (d.label);
        box_.addItemList (d.choices, 1);
        box_.onChange = [this]
        {
            if (const int i = box_.getSelectedItemIndex(); i >= 0 && i < (int) desc_.values.size())
                onValue (desc_.values[(size_t) i]);
        };
        addAndMakeVisible (box_);
    }
    juce::Component* main() override { return &box_; }
    void show (const riff::Json& v, const FlatParams&) override
    {
        const auto it = std::find (desc_.values.begin(), desc_.values.end(), v);
        box_.setSelectedItemIndex (it == desc_.values.end() ? -1 : (int) (it - desc_.values.begin()), juce::dontSendNotification);
    }
    void resized() override { box_.setBounds (getLocalBounds()); }

private:
    const ParamDesc& desc_;
    juce::ComboBox box_;
};

// --- text with a format of its own -----------------------------------------------

juce::StringArray words (const juce::String& text)
{
    auto t = juce::StringArray::fromTokens (text, " ,;\t", {});
    t.removeEmptyStrings();
    return t;
}

class TextEditorBase : public ParamEditor
{
public:
    explicit TextEditorBase (const ParamDesc& d) : desc_ (d)
    {
        field_.setTitle (d.label);
        field_.setInputRestrictions (200);
        field_.onCommit = [this]
        {
            juce::String error;
            const auto v = parse (field_.getText(), error);
            field_.setError (! v);
            onError (error);
            if (v)
                onValue (*v);
        };
        addAndMakeVisible (field_);
    }
    juce::Component* main() override { return &field_; }
    void show (const riff::Json& v, const FlatParams&) override { field_.show (format (v)); }
    void resized() override { field_.setBounds (getLocalBounds().removeFromTop (metrics::control)); }

protected:
    /** Nothing plus an explanation if the text has no meaning. */
    virtual std::optional<riff::Json> parse (const juce::String&, juce::String& error) const = 0;
    virtual juce::String format (const riff::Json&) const = 0;
    const ParamDesc& desc_;
    Field field_ { "text" };
};

class PlainTextEditor : public TextEditorBase
{
public:
    using TextEditorBase::TextEditorBase;

private:
    std::optional<riff::Json> parse (const juce::String& t, juce::String&) const override { return riff::Json (t.trim().toStdString()); }
    juce::String format (const riff::Json& v) const override
    {
        return v.is_string() ? juce::String::fromUTF8 (v.get<std::string>().c_str()) : juce::String();
    }
};

class IntListEditor : public TextEditorBase
{
public:
    explicit IntListEditor (const ParamDesc& d) : TextEditorBase (d), grouping_ (d.path == "global.grouping")
    {
        if (grouping_)
            field_.setPlaceholder ("Standard der Taktart");
    }

private:
    std::optional<riff::Json> parse (const juce::String& text, juce::String& error) const override
    {
        // Limits as in the core: beats per group 1..32, steps of a plan one octave either way.
        const int lo = grouping_ ? 1 : -12, hi = grouping_ ? 32 : 12;
        auto list = riff::Json::array();
        for (const auto& w : words (text))
        {
            const auto v = parseInt (w, lo, hi);
            if (! v)
            {
                error = de ("Zahlen von ") + juce::String (lo) + " bis " + juce::String (hi) + de (", mit Komma getrennt.");
                return std::nullopt;
            }
            list.push_back (*v);
        }
        if (list.empty() && ! grouping_)
        {
            error = de ("Mindestens eine Zahl eingeben.");
            return std::nullopt;
        }
        return list;
    }
    juce::String format (const riff::Json& v) const override
    {
        juce::StringArray parts;
        for (const auto& x : v)
            parts.add (juce::String (intOf (x)));
        return parts.joinIntoString (", ");
    }
    bool grouping_;
};

class TimeSigEditor : public TextEditorBase
{
public:
    using TextEditorBase::TextEditorBase;

private:
    std::optional<riff::Json> parse (const juce::String& text, juce::String& error) const override
    {
        auto list = riff::Json::array();
        for (const auto& w : words (text))
        {
            const auto num = parseInt (w.upToFirstOccurrenceOf ("/", false, false), 1, 32);
            const auto den = parseInt (w.fromFirstOccurrenceOf ("/", false, false), 2, 16);
            if (! num || ! den || ! riff::isValidTimeSig ({ *num, *den }))
            {
                list.clear();
                break;
            }
            list.push_back (std::to_string (*num) + "/" + std::to_string (*den));
        }
        if (list.empty())
        {
            error = de ("Taktarten wie 4/4, 7/8 eingeben.");
            return std::nullopt;
        }
        return list;
    }
    juce::String format (const riff::Json& v) const override
    {
        juce::StringArray parts;
        for (const auto& x : v)
            parts.add (x.is_string() ? juce::String (x.get<std::string>()) : juce::String());
        return parts.joinIntoString (", ");
    }
};

class TuningEditor : public TextEditorBase
{
public:
    explicit TuningEditor (const ParamDesc& d) : TextEditorBase (d)
    {
        strings_.setComponentID ("strings");
        strings_.setTitle (de ("Saitenzahl"));
        for (int n = 6; n <= 8; ++n)
            strings_.addItem (juce::String (n) + " Saiten, Standard", n);
        strings_.setTextWhenNothingSelected ("Eigene Stimmung");
        strings_.onChange = [this]
        {
            if (const int n = strings_.getSelectedId(); n > 0)
            {
                onError ({});
                onValue (riff::tuningText (riff::standardTuning (n)));
            }
        };
        addAndMakeVisible (strings_);
    }
    int preferredHeight() const override { return 2 * metrics::control + 4; }
    void show (const riff::Json& v, const FlatParams& all) override
    {
        TextEditorBase::show (v, all);
        int id = 0;
        for (int n = 6; n <= 8; ++n)
            if (v.is_string() && v.get<std::string>() == riff::tuningText (riff::standardTuning (n)))
                id = n;
        strings_.setSelectedId (id, juce::dontSendNotification);
    }
    void resized() override
    {
        TextEditorBase::resized();
        strings_.setBounds (getLocalBounds().removeFromBottom (metrics::control));
    }

private:
    std::optional<riff::Json> parse (const juce::String& text, juce::String& error) const override
    {
        const auto t = riff::parseTuning (words (text).joinIntoString (" ").toStdString());
        if (! t || t->strings() < 6 || t->strings() > 8)
        {
            error = t ? de ("Es müssen 6 bis 8 Saiten sein.") : de ("Notennamen wie E2 A2 D3 eingeben.");
            return std::nullopt;
        }
        return riff::Json (riff::tuningText (*t));
    }
    juce::String format (const riff::Json& v) const override { return v.is_string() ? juce::String (v.get<std::string>()) : juce::String(); }
    juce::ComboBox strings_;
};

// --- several switches ------------------------------------------------------------

class OpListEditor : public ParamEditor
{
public:
    explicit OpListEditor (const ParamDesc& d) : desc_ (d)
    {
        for (int i = 0; i < d.choices.size(); ++i)
        {
            auto* b = buttons_.add (new juce::ToggleButton (d.choices[i]));
            b->setComponentID (juce::String (d.values[(size_t) i].get<std::string>()));
            b->onClick = [this]
            {
                auto list = riff::Json::array();
                for (int k = 0; k < buttons_.size(); ++k)
                    if (buttons_[k]->getToggleState())
                        list.push_back (desc_.values[(size_t) k]);
                onValue (list);
            };
            addAndMakeVisible (b);
        }
    }
    int preferredHeight() const override { return 24 * buttons_.size(); }
    juce::Component* main() override { return this; }
    void show (const riff::Json& v, const FlatParams&) override
    {
        for (int k = 0; k < buttons_.size(); ++k)
            buttons_[k]->setToggleState (std::find (v.begin(), v.end(), desc_.values[(size_t) k]) != v.end(), juce::dontSendNotification);
    }
    void resized() override
    {
        auto area = getLocalBounds();
        for (auto* b : buttons_)
            b->setBounds (area.removeFromTop (24).withTrimmedBottom (2));
    }

private:
    const ParamDesc& desc_;
    juce::OwnedArray<juce::ToggleButton> buttons_;
};

// --- weights per interval ----------------------------------------------------------

class WeightsEditor : public ParamEditor
{
public:
    explicit WeightsEditor (const ParamDesc& d)
    {
        static const char* names[] = { "Prime", "kl. Sekunde", "gr. Sekunde", "kl. Terz", "gr. Terz", "Quarte", "Tritonus",
                                       "Quinte", "kl. Sexte", "gr. Sexte", "kl. Septime", "gr. Septime", "Oktave" };
        static const char* full[] = { "Prime (gleicher Ton)", "kleine Sekunde", "große Sekunde", "kleine Terz", "große Terz", "Quarte",
                                      "Tritonus", "Quinte", "kleine Sexte", "große Sexte", "kleine Septime", "große Septime", "Oktave" };
        const int count = d.path == "pitch.stepWeights" ? 13 : 12;
        for (int i = 0; i < count; ++i)
        {
            auto* l = labels_.add (new TextLabel (de (names[i])));
            l->setSmall (true);
            l->setTooltip (de (full[i]) + ", " + juce::String (i) + de (" Halbtöne"));
            auto* f = fields_.add (new Field ("weight" + juce::String (i)));
            f->setTitle (de (full[i]));
            f->setInputRestrictions (5, "0123456789");
            f->onCommit = [this] { commit(); };
            addAndMakeVisible (l);
            addAndMakeVisible (f);
        }
    }
    int preferredHeight() const override { return ((fields_.size() + columns - 1) / columns) * rowHeight; }
    juce::Component* main() override { return this; }
    void show (const riff::Json& v, const FlatParams&) override
    {
        for (int i = 0; i < fields_.size(); ++i)
            fields_[i]->show (i < (int) v.size() ? juce::String (intOf (v[(size_t) i])) : juce::String());
    }
    void resized() override
    {
        const int gap = 6, w = (getWidth() - (columns - 1) * gap) / columns;
        for (int i = 0; i < fields_.size(); ++i)
        {
            juce::Rectangle<int> cell ((i % columns) * (w + gap), (i / columns) * rowHeight, w, rowHeight - 4);
            labels_[i]->setBounds (cell.removeFromTop (16));
            fields_[i]->setBounds (cell);
        }
    }

private:
    void commit()
    {
        auto list = riff::Json::array();
        bool ok = true, any = false;
        for (auto* f : fields_)
        {
            const auto v = parseInt (f->getText(), 0, 10000);
            f->setError (! v);
            ok = ok && v;
            any = any || v.value_or (0) > 0;
            list.push_back (v.value_or (0));
        }
        onError (! ok ? de ("Zahlen von 0 bis 10000 eingeben.") : ! any ? de ("Mindestens ein Wert muss über 0 liegen.") : juce::String());
        if (ok && any)
            onValue (list);
    }
    static constexpr int columns = 3, rowHeight = 46;
    juce::OwnedArray<TextLabel> labels_;
    juce::OwnedArray<Field> fields_;
};
}

juce::String shownNumber (const ParamDesc& d, int value, int bpm)
{
    if (d.ticks == TickDisplay::Quarters)
        return decimalText (value / (double) riff::kPpq, 3);
    if (d.ticks == TickDisplay::Milliseconds)
        return decimalText (value * msPerTick (bpm), 1);
    if (! inTenths (d))
        return juce::String (value);
    auto text = juce::String (value / 10);
    if (value % 10 != 0)
        text << "," << std::abs (value % 10);
    return text;
}

std::optional<int> parseNumber (const ParamDesc& d, const juce::String& raw, int bpm)
{
    if (d.ticks != TickDisplay::None)
    {
        const auto t = raw.trim().replaceCharacter ('.', ',');
        if (t.isEmpty() || t.containsOnly ("0123456789,") == false || t.indexOfChar (',') != t.lastIndexOfChar (',') || t.startsWithChar (','))
            return std::nullopt;
        const double number = t.replaceCharacter (',', '.').getDoubleValue();
        const double ticks = d.ticks == TickDisplay::Quarters ? number * riff::kPpq : number / msPerTick (bpm);
        if (ticks < d.min - 0.5 || ticks > d.max + 0.5)
            return std::nullopt;
        return juce::jlimit (d.min, d.max, juce::roundToInt (ticks));
    }
    if (! inTenths (d))
        return parseInt (raw, d.min, d.max);
    const auto t = raw.trim().replaceCharacter ('.', ',');
    const auto whole = parseInt (t.upToFirstOccurrenceOf (",", false, false), 0, 100000);
    const auto rest = t.fromFirstOccurrenceOf (",", false, false);
    const auto tenth = rest.isEmpty() ? std::optional<int> (0) : rest.length() == 1 ? parseInt (rest, 0, 9) : std::nullopt;
    if (! whole || ! tenth)
        return std::nullopt;
    const int v = *whole * 10 + *tenth;
    return v < d.min || v > d.max ? std::nullopt : std::optional<int> (v);
}

std::unique_ptr<ParamEditor> makeEditor (const ParamDesc& d)
{
    switch (d.kind)
    {
        case ParamKind::Int: return std::make_unique<IntEditor> (d);
        case ParamKind::Bool: return std::make_unique<BoolEditor> (d);
        case ParamKind::Choice: return std::make_unique<ChoiceEditor> (d);
        case ParamKind::Text: return std::make_unique<PlainTextEditor> (d);
        case ParamKind::IntList: return std::make_unique<IntListEditor> (d);
        case ParamKind::Tuning: return std::make_unique<TuningEditor> (d);
        case ParamKind::TimeSigList: return std::make_unique<TimeSigEditor> (d);
        case ParamKind::OpList: return std::make_unique<OpListEditor> (d);
        case ParamKind::Weights: return std::make_unique<WeightsEditor> (d);
    }
    return std::make_unique<PlainTextEditor> (d);
}
}
