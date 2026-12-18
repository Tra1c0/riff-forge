#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "riffcore/Time.h"
#include "riffcore/Version.h"

namespace riff
{
/** Articulation flags of an event, combined bitwise. */
enum Artic : std::uint16_t { ArticNone = 0, PalmMute = 1, Accent = 2, Staccato = 4, Dead = 8, SlideIn = 16,
                             HammerOn = 32, PullOff = 64, Bend = 128, Pinch = 256, Tap = 512, LetRing = 1024,
                             Harmonic = 2048 };

enum class Stroke : std::uint8_t { None, Down, Up };

/** Function of an event in the riff (S-GARZA2021 pedal-tone riffs: pedal vs. break-out notes). */
enum class Role : std::uint8_t { Unassigned, Pedal, Root, Break, Chord };

/** string 0 = lowest-pitched string; string and fret -1 = not solved yet. */
struct Note
{
    int midi = -1;
    int string = -1;
    int fret = -1;
    bool operator== (const Note&) const = default;
};

/** One attack. An event without notes is an attack without pitch ("rhythm only").
    Rests are the gaps between events. */
struct Event
{
    Tick onset = 0;
    Tick duration = 0;
    std::vector<Note> notes;
    std::uint16_t artic = 0;
    Stroke stroke = Stroke::None;
    Role role = Role::Unassigned;
    int slot = 0;
    bool operator== (const Event&) const = default;
};

enum class DrumVoice : std::uint8_t { Kick, Snare, HatClosed, Crash };

struct DrumHit
{
    Tick onset = 0;
    DrumVoice voice = DrumVoice::Kick;
    std::uint8_t velocity = 100;
    bool operator== (const DrumHit&) const = default;
};

/** Open-string MIDI notes from the lowest-pitched string up. */
struct Instrument
{
    std::vector<int> openMidi;
    int frets = 24;                 // PRAXIS
    int strings() const;
    bool operator== (const Instrument&) const = default;
};

/** Standard tuning for 6, 7 or 8 strings (DEF); other counts give 6 strings. */
Instrument standardTuning (int strings);
/** "D2 A2 D3 G3 B3 E4", low to high, sharps '#' or flats 'b', C4 = 60. */
std::optional<Instrument> parseTuning (std::string_view text);
/** Inverse of parseTuning, sharps written as '#'. */
std::string tuningText (const Instrument&);

/** One decision of the generator. stage is one of "form", "rhythm", "pitch", "fretboard",
    "technique", "drums", "regen"; source is a key of the source registry or PRAXIS/PRAXIS-REF/DEF. */
struct ExplainEntry
{
    std::string stage;
    std::string ruleId;
    std::string source;
    int bar = -1;
    std::map<std::string, std::string> args;
    bool operator== (const ExplainEntry&) const = default;
};

using Explanation = std::vector<ExplainEntry>;

struct Riff
{
    int engineVersion = kEngineVersion;
    std::vector<Bar> bars;
    std::vector<Event> events;
    std::vector<DrumHit> drums;
    Instrument instrument;
    int bpm = 120;                  // PRAXIS
    Explanation explanation;
    /** End of the last bar; 0 without bars. */
    Tick length() const;
    bool operator== (const Riff&) const = default;
};

/** Structural violations as messages; empty = valid. */
std::vector<std::string> checkInvariants (const Riff&);
}
