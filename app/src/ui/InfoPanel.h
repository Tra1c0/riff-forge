#pragma once

#include "state/Session.h"
#include "ui/Widgets.h"

namespace riffapp
{
struct ExplanationRow
{
    juce::String group, text, source, sourceTip;
    int bar = -1;                       // first bar of the entry, -1 without one
    int count = 1;                      // how many identical decisions the entry stands for
};

/** Identical neighbouring entries (same group, sentence and source) become one with a count and the bars,
    e.g. "(4-mal, Takt 1 bis 4)". */
std::vector<ExplanationRow> mergeRepeats (std::vector<ExplanationRow> rows);

struct MetricLine
{
    juce::String name, help, value, verdict;
    riff::MetricRow raw;
};

/** "im Zielbereich", "darunter", "darüber", "kein Ziel" */
juce::String verdictText (riff::Verdict);

/** Right side: why the riff is the way it is, and how it measures up. */
class InfoPanel : public juce::Component, private Session::Listener
{
public:
    explicit InfoPanel (Session&);
    ~InfoPanel() override;

    std::function<void (int bar)> onShowBar;

    const std::vector<ExplanationRow>& explanationRows() const { return rows_; }
    const std::vector<MetricLine>& metricLines() const { return metrics_; }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    /** A piece of text that may explain itself when the mouse rests on it. */
    struct Piece
    {
        juce::Rectangle<int> area;
        juce::String tip;
    };
    class ExplanationList : public juce::Component, public juce::TooltipClient
    {
    public:
        explicit ExplanationList (InfoPanel& owner) : owner_ (owner) {}
        void arrange (int width);
        void paint (juce::Graphics&) override;
        juce::String getTooltip() override;

    private:
        struct Item
        {
            int row = -1;                       // -1 = heading
            juce::String heading;
            juce::TextLayout text;
            juce::Rectangle<int> area, source;
        };
        InfoPanel& owner_;
        std::vector<Item> items_;
        juce::OwnedArray<AppButton> barButtons_;
    };
    class MetricList : public juce::Component, public juce::TooltipClient
    {
    public:
        explicit MetricList (InfoPanel& owner) : owner_ (owner) {}
        void arrange (int width);
        void paint (juce::Graphics&) override;
        juce::String getTooltip() override;

    private:
        InfoPanel& owner_;
        std::vector<Piece> tips_;
        juce::TextLayout note_;
        std::vector<juce::TextLayout> warnings_;
    };

    void sessionChanged (unsigned) override;
    void refresh();
    void arrange();
    void showTab (bool metrics);
    juce::StringArray warningTexts() const;

    Session& session_;
    std::vector<ExplanationRow> rows_;
    std::vector<MetricLine> metrics_;
    AppButton explainTab_, metricsTab_;
    juce::Viewport explainView_, metricsView_;
    ExplanationList explainList_;
    MetricList metricList_;
};
}
