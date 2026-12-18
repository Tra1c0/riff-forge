#pragma once

#include "state/ParamTable.h"
#include "ui/Widgets.h"

#include <map>
#include <memory>

namespace riffapp
{
/** Every parameter value by its path, as riff::flatten gives it. */
using FlatParams = std::map<std::string, riff::Json>;

/** Editor for the value of one parameter, chosen by its kind. */
class ParamEditor : public juce::Component
{
public:
    ParamEditor() { setComponentID ("editor"); }

    std::function<void (const riff::Json&)> onValue;            // a valid new value
    std::function<void (const juce::String&)> onError;          // empty = input is fine again

    virtual int preferredHeight() const { return metrics::control; }
    /** Shows a value from the session; calls nothing back. */
    virtual void show (const riff::Json& value, const FlatParams& all) = 0;
    /** The control that stands for the parameter. */
    virtual juce::Component* main() = 0;
};

std::unique_ptr<ParamEditor> makeEditor (const ParamDesc&);

/** Value as text in the unit that the screen shows ("34,5" for 345 permille), and back. */
/** bpm is only used where the value is shown in milliseconds. */
juce::String shownNumber (const ParamDesc&, int value, int bpm = 120);
std::optional<int> parseNumber (const ParamDesc&, const juce::String&, int bpm = 120);
}
