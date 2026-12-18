#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "riffcore/Model.h"
#include "riffcore/Performance.h"
#include "riffimport/StyleGenerate.h"

namespace riffapp::hoertest
{
/** Blind listening test: real riffs of the private profile against riffs generated from it. No UI code here. */
using Generator = std::function<riff::style::StyleResult (const riff::style::StyleProfile&, const riff::style::StyleRequest&)>;

enum class Source { Real = 0, Generated = 1 };
enum Criterion { Stiltreue = 0, Groove, Spielbarkeit, Eigenstaendigkeit, kCriteria };

/** The criterion names as shown to the user. */
const char* criterionName (int criterion);

struct Setup
{
    std::string genre;
    std::vector<std::string> bands;     // bands of the genre that take part
    int perBand = 4;                    // real riffs and generated riffs, each
    double signature = 1.0;
    double distance = 0.0;
    std::uint64_t seed = 1;
};

struct Trial
{
    Source source = Source::Real;
    std::string band;
    std::string song;                   // real riffs only; shown in the reveal, never during the test
    int firstBar = 0;                   // real riffs only (1-based)
    int barCount = 0;
    riff::Riff riff;                    // drums removed; held in memory only
};

struct Built
{
    std::vector<Trial> trials;          // already in test order
    std::vector<std::string> bands;     // bands that really have trials
    int failedRequests = 0;             // generator calls without a usable riff
    int unreadableReal = 0;             // real riffs whose rifftext did not parse
    std::vector<std::string> notes;     // German remarks about shortages
};

/** Chooses real riffs (barCount <= 4) and asks the generator with seeds seed+i, per band. Both sides are cut to the
    same size per band, then all trials are shuffled. Deterministic for equal input. */
Built buildTrials (const riff::style::StyleProfile&, const Setup&, const Generator&);

struct Ratings
{
    std::array<int, kCriteria> score {};    // 1..5, 0 = not rated
    int wouldPlay = -1;                     // -1 not answered, 0 no, 1 yes
    std::string guess;                      // "" not answered, kDontKnow, or a band name
    bool complete (bool asksBand) const;
};
inline constexpr const char* kDontKnow = "?";

struct Group
{
    std::string band;                       // empty = all bands
    std::array<int, 2> trials {};           // per Source
    std::array<std::array<double, kCriteria>, 2> mean {};      // -1 = nothing rated
    std::array<double, 2> playShare { -1, -1 };                // share of "yes" among the answers, -1 = no answer
    std::array<int, 2> playYes {}, playAnswers {};
    std::array<int, 2> guessRight {}, guessAnswers {};         // "weiss nicht" counts as an answer, and as wrong
};

struct Summary
{
    Group overall;
    std::vector<Group> bands;
    double chance = -1;                     // 1 / bands, -1 for a single band
};

/** One run: the trials, the ratings the user gives (changeable until the summary) and the evaluation. */
class Test
{
public:
    Test (Built, Setup, std::string profileHash);

    std::size_t size() const { return built_.trials.size(); }
    const Trial& trial (std::size_t i) const { return built_.trials[i]; }
    Ratings& ratings (std::size_t i) { return ratings_[i]; }
    const Ratings& ratings (std::size_t i) const { return ratings_[i]; }
    const Built& built() const { return built_; }
    const Setup& setup() const { return setup_; }
    const std::vector<std::string>& bands() const { return built_.bands; }
    /** Only with two or more bands in the test. */
    bool asksBand() const { return built_.bands.size() >= 2; }
    /** "Riff 3 von 16": the only thing the test shows about a trial. */
    std::string label (std::size_t i) const;
    int incomplete() const;

    Summary summarize() const;
    /** Plain German text: means, shares, band guessing and the reveal per trial. */
    std::string summaryText() const;
    /** Settings, profile hash and per trial source, band, ratings, guess. Never the riffs themselves. */
    std::string toJson (const std::string& createdAt) const;

private:
    Built built_;
    Setup setup_;
    std::string profileHash_;
    std::vector<Ratings> ratings_;
};

/** Two passes of the riff without drums, bpm of the riff itself; identical for every trial but the riff. */
std::shared_ptr<const riff::Performance> performanceFor (const Trial&);

/** <profile file>/../../hoertest: private folder next to the profile folder. */
std::filesystem::path resultsDirFor (const std::filesystem::path& profileFile);
/** dir/"hoertest <timestamp>.json", numbered if it exists; never an existing file. */
std::filesystem::path freshResultPath (const std::filesystem::path& dir, const std::string& timestamp);
/** Writes the JSON to a fresh file; empty path if that failed. */
std::filesystem::path writeResult (const Test&, const std::filesystem::path& dir, const std::string& timestamp);

/** What the window needs to play a trial; the owner decides what the audio engine does. */
struct Player
{
    std::function<void (std::shared_ptr<const riff::Performance>, int bpm)> play;
    std::function<void()> stop;
    std::function<bool()> playing;
};

struct Context
{
    riff::style::StyleProfile profile;
    std::string genre;
    double signature = 1.0, distance = 0.0;
    std::uint64_t seed = 1;
    Generator generator;
    Player player;
    std::filesystem::path resultsDir;
    std::function<std::string()> timestamp;     // "yyyy-mm-dd hh-mm"
};
}
