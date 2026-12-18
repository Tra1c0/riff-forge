#include "ui/BottomBar.h"

namespace riffapp
{
namespace
{
/** lo == hi: the operator takes no value. */
struct OperatorInfo
{
    riff::OpId id;
    const char* name;
    int lo, hi, start;
    const char* help;
};

constexpr OperatorInfo kOperators[] = {
    { riff::OpId::RhRotate, "Drehen", -64, 64, 1, "Dreht das Muster: Die ersten Anschläge wandern ans Ende. Wert: wie viele." },
    { riff::OpId::RhDisplace, "Verschieben", 1, 64, 1, "Schiebt den Rhythmus nach hinten. Wert: um wie viele Rasterschritte." },
    { riff::OpId::RhAugment, "Dehnen", 0, 0, 0, "Macht alle Notenwerte doppelt so lang." },
    { riff::OpId::RhDiminish, "Stauchen", 0, 0, 0, "Macht alle Notenwerte halb so lang und spielt das Muster zweimal." },
    { riff::OpId::RhFragment, "Fragment", 1, 64, 4, "Wiederholt nur den Anfang. Wert: wie viele Anschläge und Pausen." },
    { riff::OpId::RhSiorosSync, "Synkope hinzufügen", 0, 99, 0, "Zieht einen Anschlag vom Schlag weg. Wert: welche der möglichen Stellen, ab 0." },
    { riff::OpId::RhSiorosDesync, "Synkope entfernen", 0, 99, 0, "Legt einen Anschlag zurück auf den Schlag. Wert: welche der möglichen Stellen, ab 0." },
    { riff::OpId::PiSequence, "Sequenz", -12, 12, 2, "Verschiebt die Töne nach oben oder unten. Wert: um wie viele Halbtöne." },
    { riff::OpId::PiInvert, "Umkehrung", -24, 24, 0, "Spiegelt die Melodie. Wert: Spiegelachse in Halbtönen über dem Grundton." },
    { riff::OpId::PiRetrograde, "Krebs", 0, 0, 0, "Spielt die Tonfolge rückwärts." },
    { riff::OpId::PiAugment, "Töne dehnen", 0, 0, 0, "Spielt jeden Ton zweimal hintereinander." },
    { riff::OpId::PiFragment, "Tonfragment", 1, 16, 2, "Wiederholt nur die ersten Töne. Wert: wie viele." } };

const OperatorInfo& infoOf (const juce::ComboBox& box) { return kOperators[juce::jlimit (1, (int) std::size (kOperators), box.getSelectedId()) - 1]; }
}

BottomBar::BottomBar (Session& session)
    : session_ (session), operatorLabel_ ("Variation"), valueLabel_ ("Wert"), slotLabel_ ("Bereich"),
      apply_ ("apply", "Anwenden", AppButton::Kind::Secondary),
      undo_ ("undo", de ("Rückgängig"), AppButton::Kind::Ghost, Icon::Undo), redo_ ("redo", "Wiederholen", AppButton::Kind::Ghost, Icon::Redo),
      export_ ("export", "Exportieren", AppButton::Kind::Secondary, Icon::Export), drag_ (session)
{
    setComponentID ("bottomBar");
    operator_.setComponentID ("operator");
    operator_.setTitle ("Variation");
    for (std::size_t i = 0; i < std::size (kOperators); ++i)
    {
        if (i == 0)
            operator_.addSectionHeading ("Rhythmus");
        if (kOperators[i].id == riff::OpId::PiSequence)
            operator_.addSectionHeading (de ("Töne"));
        operator_.addItem (de (kOperators[i].name), (int) i + 1);
    }
    operator_.setSelectedId (1, juce::dontSendNotification);
    operator_.onChange = [this] { refreshValue (true); };
    value_.setTitle ("Wert der Variation");
    value_.setInputRestrictions (3, "-0123456789");
    value_.onCommit = [this] { apply(); };
    slot_.setComponentID ("slot");
    slot_.setTitle ("Bereich");
    slot_.setTooltip (de ("Was verändert wird: das ganze Riff oder nur ein Teil der Form."));
    apply_.onClick = [this] { apply(); };
    apply_.setTooltip (de ("Verändert das Riff mit der gewählten Variation"));
    undo_.onClick = [this] { session_.undo(); };
    undo_.setTooltip (de ("Letzten Schritt rückgängig machen (Strg+Z)"));
    undo_.setTitle (de ("Rückgängig"));
    redo_.onClick = [this] { session_.redo(); };
    redo_.setTooltip ("Schritt wiederholen (Strg+Y)");
    redo_.setTitle ("Wiederholen");
    export_.onClick = [this] { showExportMenu(); };
    export_.setTooltip (de ("Als MIDI, Noten oder Text-Tabulatur speichern (Strg+E)"));
    for (auto* c : std::initializer_list<juce::Component*> { &operatorLabel_, &operator_, &valueLabel_, &value_, &slotLabel_, &slot_, &apply_, &undo_,
                                                             &redo_, &export_, &drag_ })
        addAndMakeVisible (c);
    session_.addListener (this);
    refreshValue (true);
    refresh();
}

BottomBar::~BottomBar() { session_.removeListener (this); }

void BottomBar::refresh()
{
    const bool riffThere = session_.hasRiff();
    const bool editable = riffThere && ! session_.legacyRiff();
    const bool pitches = session_.request().mode != riff::Mode::RhythmOnly;
    for (std::size_t i = 0; i < std::size (kOperators); ++i)
        operator_.setItemEnabled ((int) i + 1, pitches || riff::isRhythmOp (kOperators[i].id));
    if (! operator_.isItemEnabled (operator_.getSelectedId()))
        operator_.setSelectedId (1, juce::sendNotificationSync);

    const auto& rhythm = session_.result().layers.rhythm;
    const auto slots = editable && rhythm.cycleStarts.empty() ? rhythm.slots : std::vector<riff::SlotPlan>();
    if (slots != slots_ || slot_.getNumItems() == 0)
    {
        slots_ = slots;
        slot_.clear (juce::dontSendNotification);
        slot_.addItem ("ganzes Riff", 1);
        for (std::size_t i = 0; i < slots.size(); ++i)
            slot_.addItem ("Teil " + juce::String ((int) i + 1) + ": " + juce::String::charToString ((juce::juce_wchar) slots[i].label)
                               + (slots[i].varied ? "'" : ""), (int) i + 2);
        slot_.setSelectedId (1, juce::dontSendNotification);
    }
    for (auto* c : std::initializer_list<juce::Component*> { &operator_, &slot_, &apply_ })
        c->setEnabled (editable);
    refreshValue (false);
    undo_.setEnabled (session_.canUndo());
    redo_.setEnabled (session_.canRedo());
    export_.setEnabled (riffThere);
    drag_.setEnabled (riffThere);
}

void BottomBar::refreshValue (bool reset)
{
    const auto& info = infoOf (operator_);
    const bool used = info.lo != info.hi;
    if (reset)
        value_.show (used ? juce::String (info.start) : juce::String());
    value_.setEnabled (used && operator_.isEnabled());
    operator_.setTooltip (de (info.help));
    value_.setTooltip (used ? de (info.help) : de ("Diese Variation braucht keinen Wert."));
}

riff::Op BottomBar::chosenOperator() const
{
    const auto& info = infoOf (operator_);
    int a = parseInt (value_.getText(), info.lo, info.hi).value_or (info.start);
    if (info.id == riff::OpId::RhDisplace)
        a *= session_.request().params.rhythm.grid;         // the core counts in ticks
    return { info.id, info.lo == info.hi ? 0 : a };
}

void BottomBar::apply()
{
    if (! apply_.isEnabled())
        return;
    const auto& info = infoOf (operator_);
    const bool ok = info.lo == info.hi || parseInt (value_.getText(), info.lo, info.hi).has_value();
    value_.setError (! ok);
    if (! ok)
        return value_.setTooltip (de ("Bitte eine Zahl von ") + juce::String (info.lo) + " bis " + juce::String (info.hi) + " eingeben.");
    const int slot = slot_.getSelectedId() - 2;             // -1 = whole riff
    if (onVariation)
        onVariation (chosenOperator(), slot);
    else
        session_.applyVariation (chosenOperator(), slot);
}

void BottomBar::showExportMenu()
{
    if (! export_.isEnabled())
        return;
    juce::PopupMenu menu;
    const auto item = [&] (const char* text, ExportKind kind)
    { menu.addItem (de (text), [safe = SafePointer<BottomBar> (this), kind] { if (safe != nullptr && safe->onExport) safe->onExport (kind); }); };
    item ("MIDI-Datei ...", ExportKind::Midi);
    item ("MusicXML mit TAB (Noten, z. B. für MuseScore) ...", ExportKind::MusicXml);
    item ("ASCII-TAB (Textdatei) ...", ExportKind::AsciiTab);
    menu.addSeparator();
    menu.addItem ("ASCII-TAB in die Zwischenablage", [safe = SafePointer<BottomBar> (this)] { if (safe != nullptr && safe->onCopyTab) safe->onCopyTab(); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (export_));
}

void BottomBar::paint (juce::Graphics& g)
{
    const auto& s = Look::of (*this);
    g.fillAll (s.panel);
    g.setColour (s.line);
    g.fillRect (0, 0, getWidth(), 1);
}

void BottomBar::resized()
{
    using namespace metrics;
    const bool narrow = getWidth() < 1240;
    undo_.setButtonText (narrow ? juce::String() : de ("Rückgängig"));
    redo_.setButtonText (narrow ? juce::String() : juce::String ("Wiederholen"));
    auto row = getLocalBounds().withTrimmedTop (1).reduced (margin, 0);
    const auto left = [&row] (juce::Component& c, int width, int after)
    {
        c.setBounds (row.removeFromLeft (width).withSizeKeepingCentre (width, control));
        row.removeFromLeft (after);
    };
    const auto right = [&row] (juce::Component& c, int width, int height, int before)
    {
        c.setBounds (row.removeFromRight (width).withSizeKeepingCentre (width, height));
        row.removeFromRight (before);
    };
    left (operatorLabel_, operatorLabel_.idealWidth(), gap);
    left (operator_, 168, 12);
    left (valueLabel_, valueLabel_.idealWidth(), gap);
    left (value_, 44, 12);
    left (slotLabel_, slotLabel_.idealWidth(), gap);
    left (slot_, 124, 12);
    left (apply_, apply_.idealWidth(), 0);
    right (drag_, drag_.idealWidth(), primary, gap);
    right (export_, export_.idealWidth(), control, narrow ? 12 : 20);
    right (redo_, redo_.idealWidth(), control, 4);
    right (undo_, undo_.idealWidth(), control, 0);
}
}
