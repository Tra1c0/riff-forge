#include "ui/Dialogs.h"

#include "ui/TopBar.h"
#include "ui/Widgets.h"

#include <juce_audio_utils/juce_audio_utils.h>

namespace riffapp
{
namespace
{
class AudioSettings : public juce::Component
{
public:
    AudioSettings (AudioEngine& engine, AppSettings& settings, std::function<void()> onChange)
        : onChange_ (std::move (onChange)), selector_ (engine.deviceManager(), 0, 0, 1, 2, false, false, true, false)
    {
        selector_.setItemHeight (metrics::control);
        view_.setViewedComponent (&selector_, false);
        view_.setScrollBarsShown (true, false);
        addAndMakeVisible (view_);
        addAndMakeVisible (deviceTitle_);
        addAndMakeVisible (levelTitle_);
        addAndMakeVisible (soundTitle_);
        add ("masterLevel", de ("Gesamt"), de ("Lautstärke von allem zusammen"), settings.masterLevel, engine, settings);
        add ("guitarLevel", de ("Gitarre"), de ("Lautstärke der Gitarre"), settings.guitarLevel, engine, settings);
        add ("drumLevel", de ("Drums"), de ("Lautstärke des begleitenden Schlagzeugs"), settings.drumLevel, engine, settings);
        add ("clickLevel", de ("Metronom"), de ("Lautstärke des Klicks"), settings.clickLevel, engine, settings);
        add ("drive", de ("Verzerrung"), de ("Wie stark die Gitarre verzerrt ist"), settings.drive, engine, settings);
        add ("tone", de ("Klangfarbe"), de ("Links dumpf, rechts hell"), settings.tone, engine, settings);
        setSize (560, 620);
    }

    ~AudioSettings() override { view_.setViewedComponent (nullptr, false); }

    void paint (juce::Graphics& g) override
    {
        const auto& s = Look::of (*this);
        g.fillAll (s.panel);
        g.setColour (s.line);
        g.fillRect (metrics::margin, levelTitle_.getY() - metrics::gap, getWidth() - 2 * metrics::margin, 1);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (metrics::margin);
        auto lower = area.removeFromBottom (24 + 4 * 32 + 8 + 24 + 2 * 32);
        deviceTitle_.setBounds (area.removeFromTop (24));
        view_.setBounds (area.withTrimmedBottom (metrics::margin));
        selector_.setBounds (0, 0, view_.getMaximumVisibleWidth(), juce::jmax (200, selector_.getHeight()));
        levelTitle_.setBounds (lower.removeFromTop (24));
        for (int i = 0; i < rows_.size(); ++i)
        {
            if (i == 4)
            {
                lower.removeFromTop (8);
                soundTitle_.setBounds (lower.removeFromTop (24));
            }
            auto line = lower.removeFromTop (32);
            rows_[i]->name.setBounds (line.removeFromLeft (110));
            rows_[i]->value.setBounds (line.removeFromRight (48));
            rows_[i]->slider.setBounds (line.reduced (0, 2));
        }
    }

private:
    struct Row
    {
        Row (const juce::String& id, const juce::String& text) : name (text), slider (id) {}
        TextLabel name, value { {}, TextLabel::Tone::Primary };
        AppSlider slider;
    };

    void add (const juce::String& id, const juce::String& name, const juce::String& tip, float& target, AudioEngine& engine, AppSettings& settings)
    {
        auto* row = rows_.add (new Row (id, name));
        row->name.setTooltip (tip);
        row->slider.setTitle (name);
        row->slider.setTooltip (tip);
        row->slider.setRange (0.0, 1.0, 0.01);
        row->slider.setValue (target, juce::dontSendNotification);
        row->value.setJustification (juce::Justification::centredRight);
        const auto show = [row] { row->value.setText (juce::String (juce::roundToInt (row->slider.getValue() * 100)) + " %"); };
        row->slider.onPreview = [this, row, show, &target, &engine, &settings]
        {
            target = (float) row->slider.getValue();
            show();
            applySound (settings, engine.sequencer());
            if (onChange_)
                onChange_();
        };
        show();
        addAndMakeVisible (row->name);
        addAndMakeVisible (row->value);
        addAndMakeVisible (row->slider);
    }

    std::function<void()> onChange_;
    TextLabel deviceTitle_ { de ("Ausgabegerät"), TextLabel::Tone::Primary }, levelTitle_ { de ("Lautstärken"), TextLabel::Tone::Primary },
        soundTitle_ { "Gitarrenklang", TextLabel::Tone::Primary };
    juce::AudioDeviceSelectorComponent selector_;
    juce::Viewport view_;
    juce::OwnedArray<Row> rows_;
};

class WindowDialogs : public Dialogs
{
public:
    explicit WindowDialogs (juce::Component& parent) : parent_ (&parent) {}

    void confirm (const juce::String& title, const juce::String& text, const juce::String& okText, std::function<void (bool)> done) override
    {
        show (makeMessageBox (title, text, { { okText, 1 }, { "Abbrechen", 0 } }, parent_), [done] (int r) { done (r == 1); });
    }

    void askUnsaved (std::function<void (Unsaved)> done) override
    {
        show (makeMessageBox (de ("Ungespeicherte Änderungen"), de ("Das Riff ist noch nicht gespeichert. Vorher speichern?"),
                              { { "Speichern", 1 }, { "Nicht speichern", 2 }, { "Abbrechen", 0 } }, parent_),
              [done] (int r) { done (r == 1 ? Unsaved::Save : r == 2 ? Unsaved::Discard : Unsaved::Cancel); });
    }

    void showError (const juce::String& title, const juce::String& text) override
    {
        show (makeMessageBox (title, text, { { "OK", 0 } }, parent_), [] (int) {});
    }

    void chooseFileToOpen (const juce::String& title, const juce::File& start, const juce::String& pattern,
                           std::function<void (juce::File)> done) override
    {
        choose (title, start, pattern, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, std::move (done));
    }

    void chooseFileToSave (const juce::String& title, const juce::File& suggestion, const juce::String& pattern,
                           std::function<void (juce::File)> done) override
    {
        choose (title, suggestion, pattern,
                juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                    | juce::FileBrowserComponent::warnAboutOverwriting,
                std::move (done));
    }

    void showAudioSettings (AudioEngine& engine, AppSettings& settings, std::function<void()> onChange) override
    {
        juce::DialogWindow::LaunchOptions o;
        o.dialogTitle = "Audio-Einstellungen";
        o.dialogBackgroundColour = Style {}.panel;
        if (parent_ != nullptr)
            o.dialogBackgroundColour = Look::of (*parent_).panel;
        o.content.setOwned (makeAudioSettings (engine, settings, std::move (onChange)).release());
        o.componentToCentreAround = parent_;
        o.escapeKeyTriggersCloseButton = true;
        o.useNativeTitleBar = true;
        o.resizable = false;
        o.launchAsync();
    }

private:
    static void show (std::unique_ptr<juce::AlertWindow> window, std::function<void (int)> done)
    {
        window.release()->enterModalState (true, juce::ModalCallbackFunction::create (std::move (done)), true);
    }

    void choose (const juce::String& title, const juce::File& start, const juce::String& pattern, int flags, std::function<void (juce::File)> done)
    {
        chooser_ = std::make_unique<juce::FileChooser> (title, start, pattern, true, false, parent_);
        chooser_->launchAsync (flags, [done] (const juce::FileChooser& c) { done (c.getResult()); });
    }

    juce::Component::SafePointer<juce::Component> parent_;
    std::unique_ptr<juce::FileChooser> chooser_;
};
}

std::unique_ptr<Dialogs> makeDialogs (juce::Component& parent) { return std::make_unique<WindowDialogs> (parent); }

std::unique_ptr<juce::AlertWindow> makeMessageBox (const juce::String& title, const juce::String& text, const std::vector<DialogButton>& buttons,
                                                   juce::Component* parent)
{
    auto w = std::make_unique<juce::AlertWindow> (title, text, juce::MessageBoxIconType::NoIcon, parent);
    for (std::size_t i = 0; i < buttons.size(); ++i)
        w->addButton (buttons[i].text, buttons[i].result, i == 0 ? juce::KeyPress (juce::KeyPress::returnKey) : juce::KeyPress(),
                      i + 1 == buttons.size() ? juce::KeyPress (juce::KeyPress::escapeKey) : juce::KeyPress());
    return w;
}

std::unique_ptr<juce::Component> makeAudioSettings (AudioEngine& engine, AppSettings& settings, std::function<void()> onChange)
{
    return std::make_unique<AudioSettings> (engine, settings, std::move (onChange));
}
}
