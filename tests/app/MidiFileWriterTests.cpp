#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <set>
#include <tuple>

#include "export/MidiFileWriter.h"
#include "riffcore/RiffText.h"

using namespace riffapp;

namespace
{
riff::Performance makePerf (const char* bars, int repeats = 1)
{
    std::vector<riff::RiffTextError> errors;
    auto r = riff::parseRiffText (std::string ("tuning: E2 A2 D3 G3 B3 E4\nbpm: 150\n") + bars + "\n", errors);
    REQUIRE (r.has_value());
    return riff::buildPerformance (*r, riff::Params {}, repeats, 1);
}

juce::MidiFile roundTrip (const riff::Performance& perf, const MidiExportOptions& options = {})
{
    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("riff-forge-test-roundtrip-" + juce::Uuid().toString() + ".mid"); // tests run in parallel processes
    juce::String error;
    REQUIRE (writeMidiFile (perf, file, options, error));
    juce::FileInputStream in (file);
    REQUIRE (in.openedOk());
    juce::MidiFile read;
    REQUIRE (read.readFrom (in));
    file.deleteFile();
    return read;
}

const char* kBars = "4/4 | 8:6/0m> 16:6/0m 16:5/2 4:6/3+5/5 2:x |\n7/8 | 8:6/0 #20160:r |\ndrums: K@0/110 S@6720/100 H@3360/70 C@0/115";
}

TEST_CASE ("midi: format 1 file with three tracks", "[app][midi]")
{
    const auto perf = makePerf (kBars);
    const auto f = roundTrip (perf);
    REQUIRE (f.getNumTracks() == 3);
    CHECK (f.getTimeFormat() == riff::kPpq);

    const auto* t0 = f.getTrack (0);
    int tempos = 0, sigs = 0;
    for (auto* e : *t0)
    {
        if (e->message.isTempoMetaEvent())
        {
            ++tempos;
            CHECK (std::abs (e->message.getTempoSecondsPerQuarterNote() - 60.0 / 150.0) < 1e-9);
        }
        if (e->message.isTimeSignatureMetaEvent())
        {
            int n = 0, d = 0;
            e->message.getTimeSignatureInfo (n, d);
            if (sigs == 0) { CHECK (n == 4); CHECK (d == 4); CHECK (e->message.getTimeStamp() == 0); }
            else { CHECK (n == 7); CHECK (d == 8); CHECK (e->message.getTimeStamp() == riff::kWhole); }
            ++sigs;
        }
    }
    CHECK (tempos == 1);
    CHECK (sigs == 2);
}

TEST_CASE ("midi: guitar track carries the performance notes", "[app][midi]")
{
    const auto perf = makePerf (kBars, 2);
    const auto f = roundTrip (perf);
    const auto* g = f.getTrack (1);
    REQUIRE (g != nullptr);

    bool sawName = false;
    int program = -1;
    std::vector<std::tuple<int, int, int>> ons, offs;      // tick, note, velocity
    for (auto* e : *g)
    {
        const auto& m = e->message;
        if (m.isTrackNameEvent()) { sawName = true; CHECK (m.getTextFromTextMetaEvent() == "Guitar"); }
        if (m.isProgramChange() && program < 0) { program = m.getProgramChangeNumber(); CHECK (m.getChannel() == 1); CHECK (ons.empty()); }
        if (m.isNoteOn()) { CHECK (m.getChannel() == 1); ons.emplace_back ((int) m.getTimeStamp(), m.getNoteNumber(), m.getVelocity()); }
        if (m.isNoteOff()) { CHECK (m.getChannel() == 1); offs.emplace_back ((int) m.getTimeStamp(), m.getNoteNumber(), 0); }
        if (m.isNoteOn())
            CHECK (e->noteOffObject != nullptr);
        if (m.isNoteOn() && e->noteOffObject != nullptr)
            CHECK (e->noteOffObject->message.getTimeStamp() > m.getTimeStamp());
    }
    CHECK (sawName);
    CHECK (program == 30);
    REQUIRE (ons.size() == perf.notes.size());
    REQUIRE (offs.size() == perf.notes.size());
    for (std::size_t i = 0; i < perf.notes.size(); ++i)
    {
        CHECK (std::get<0> (ons[i]) == perf.notes[i].on);
        CHECK (std::get<1> (ons[i]) == perf.notes[i].midi);
        CHECK (std::get<2> (ons[i]) == perf.notes[i].velocity);
    }
    // 84 for palm mute, 118 for the accent
    CHECK (std::get<2> (ons[0]) == 118);
}

TEST_CASE ("midi: drum track on channel 10", "[app][midi]")
{
    const auto f = roundTrip (makePerf (kBars));
    const auto* d = f.getTrack (2);
    REQUIRE (d != nullptr);
    std::set<int> notes;
    for (auto* e : *d)
    {
        if (e->message.isTrackNameEvent())
            CHECK (e->message.getTextFromTextMetaEvent() == "Drum Guide");
        if (e->message.isNoteOnOrOff())
        {
            CHECK (e->message.getChannel() == 10);
            notes.insert (e->message.getNoteNumber());
        }
    }
    CHECK (notes == std::set<int> { 36, 38, 42, 49 });
}

TEST_CASE ("midi: without drums there are two tracks", "[app][midi]")
{
    MidiExportOptions o;
    o.includeDrums = false;
    CHECK (roundTrip (makePerf (kBars), o).getNumTracks() == 2);
}

TEST_CASE ("midi: writing into a missing folder fails with a message", "[app][midi]")
{
    juce::String error;
    const auto bad = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("riff-forge-no-such-dir/x/out.mid");
    CHECK_FALSE (writeMidiFile (makePerf (kBars), bad, {}, error));
    CHECK (error.isNotEmpty());
}

TEST_CASE ("midi: temp file is created and overwritten", "[app][midi]")
{
    const auto a = writeTempMidi (makePerf (kBars, 2), "riff-forge-test-temp");
    REQUIRE (a.existsAsFile());
    CHECK (a.getFileName() == "riff-forge-test-temp.mid");
    CHECK (a.getParentDirectory().getFileName() == "riff-forge");
    const auto big = a.getSize();
    const auto b = writeTempMidi (makePerf (kBars, 1), "riff-forge-test-temp");
    CHECK (b == a);
    CHECK (b.getSize() < big);
    b.deleteFile();
}
