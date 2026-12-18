#pragma once

#include "state/Session.h"
#include "ui/Widgets.h"

namespace riffapp
{
struct Hint
{
    juce::String text;
    bool warn = false;
};

/** What the hint line says: the session's notice and the first playability warning, otherwise the device message. */
Hint hintFor (const Session&, bool hasDevice);

/** Line at the bottom: what happened last; on the right the missing audio device and unsaved changes. */
class HintLine : public juce::Component, public juce::SettableTooltipClient
{
public:
    HintLine();
    void show (const Hint&, bool hasDevice, bool dirty);
    const juce::String& text() const { return hint_.text; }
    void paint (juce::Graphics&) override;

private:
    Hint hint_;
    bool hasDevice_ = true, dirty_ = false;
};
}
