#include <catch2/catch_test_macros.hpp>
#include <juce_core/juce_core.h>

#include "../support/GenreChecks.h"
#include "riffcore/MusicXml.h"

using namespace riff;

TEST_CASE ("musicxml output parses with JUCE and has the right shape", "[app][musicxml]")
{
    for (const std::string id : { "thrash", "slam", "djent" })
    {
        const auto preset = test::loadGenre (id);
        const auto r = generate ({ Mode::Coupled, preset.defaults, { 1, 1 } }, preset);
        const auto text = toMusicXml (r.riff, { id, 1 });
        const auto xml = juce::parseXML (juce::String::fromUTF8 (text.c_str()));
        INFO (id);
        REQUIRE (xml != nullptr);
        CHECK (xml->getTagName() == "score-partwise");
        const auto* part = xml->getChildByName ("part");
        REQUIRE (part != nullptr);
        CHECK (part->getNumChildElements() == static_cast<int> (r.riff.bars.size()));
        for (const auto* m : part->getChildIterator())
            CHECK (m->hasTagName ("measure"));
    }
}
