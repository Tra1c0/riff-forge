#pragma once

#include "state/Session.h"
#include "ui/ParamControls.h"

namespace riffapp
{
/** One parameter: name, source badge, reset button, editor and, after a wrong input, the reason below. */
class ParamRow : public juce::Component
{
public:
    explicit ParamRow (const ParamDesc&);

    std::function<void (const riff::Json&)> onValue;
    std::function<void()> onReset;
    std::function<void()> onHeightChanged;

    const ParamDesc& desc() const { return desc_; }
    juce::Component* control() { return editor_->main(); }
    const juce::String& errorText() const { return error_.text(); }
    const juce::String& badgeText() const { return badge_.text(); }

    void show (const FlatParams& current, const FlatParams& defaults, const riff::Preset&, const riff::SourceRegistry&);
    int heightFor (int width) const;
    void resized() override;

private:
    bool badgeBesideName (int width) const;
    const ParamDesc& desc_;
    TextLabel name_, badge_, error_;
    AppButton reset_;
    std::unique_ptr<ParamEditor> editor_;
};

/** All parameters in groups that can be folded, with search. */
class ParamPanel : public juce::Component, private Session::Listener
{
public:
    explicit ParamPanel (Session&);
    ~ParamPanel() override;

    std::function<void()> onReloadPresets;

    juce::Component* controlFor (std::string_view path);
    ParamRow* rowFor (std::string_view path);
    void expandAll (bool);

    void paint (juce::Graphics&) override;
    void resized() override;
    void focusOfChildComponentChanged (FocusChangeType) override;

private:
    struct Group
    {
        std::unique_ptr<AppButton> header;
        std::vector<std::unique_ptr<ParamRow>> rows;
        bool open = false;
    };
    void sessionChanged (unsigned) override;
    void refresh();
    void arrange();
    void commit (const ParamDesc&, const riff::Json&);
    void reset (const ParamDesc&);

    Session& session_;
    std::vector<Group> groups_;
    FlatParams defaults_;
    TextLabel title_;
    Field search_ { "search", false };
    juce::Viewport view_;
    juce::Component list_;
    AppButton reload_;
};
}
