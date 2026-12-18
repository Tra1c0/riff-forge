#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "riffimport/Songsterr.h"

namespace riff::style
{
/** Counts over named outcomes, plus the songs each count came from, so that every number of a profile can name
    its sources. Outcome keys are short ASCII words ("8tel", "sus2", "Saite+2"); song indices point into the
    BandProfile's songs; in a genre's pooled groups the songs of its bands are numbered on in band order. */
struct Distribution
{
    std::map<std::string, double> counts;
    std::map<std::string, std::map<int, double>> sources;   // outcome -> song index -> weight

    void add (const std::string& key, double weight, int song);
    void merge (const Distribution& other, double scale = 1.0);
    double total() const;
    double p (const std::string& key) const;    // share of the outcome; 0 if the distribution is empty
    bool empty() const { return counts.empty(); }
};

/** Feature group name -> distribution. A group that is missing is "no data"; a group listed in an unknown list
    is "the tabs do not say" (for example picking direction when no stroke is notated). */
using Groups = std::map<std::string, Distribution>;

struct ProfileSettings
{
    double shrinkK = 10;            // band weight per group = n / (n + shrinkK), n = riffs with data
    double albumCap = 0.34;         // no album may carry more than this share of a band's song weight
    int gestureMin = 2;             // gesture length in strokes
    int gestureMax = 6;
    double contrastPrior = 10;      // pseudo counts of the genre prior in the log-odds contrast
    double markerZ = 1.96;          // a marker needs |z| at least this
    int bootstrapRounds = 50;
    std::uint64_t seed = 1;
};

struct ProfileSong
{
    std::string path;               // corpus-relative, '/' separators
    std::string titel;
    std::string album;
    std::string qualitaet;
    double weight = 1;              // after quality weighting and the album cap
    int riffs = 0;                  // riff families taken from the song
};

/** One riff family of the corpus (its first cycle), as the profile saw it. */
struct ProfileRiff
{
    int song = -1;                  // index into BandProfile::songs
    int firstBar = 1;
    int barCount = 1;
    std::string section;
    int plays = 1;
    int type = -1;                  // index into BandProfile::types, -1 if none
    std::vector<double> vector;     // numeric feature vector for distances and clustering (see featureNames)
    std::string rifftext;           // the cycle itself; private, never exported
};

/** Something the band does clearly more or less often than its genre (log-odds with prior, Monroe et al. 2008). */
struct Marker
{
    std::string group;
    std::string key;
    double z = 0;                   // > 0: more often than the genre
    double bandShare = 0;
    double genreShare = 0;
    std::vector<int> songs;         // where it comes from
    std::string text;               // German, readable ("spielt viel öfter Sechzehntel-Triolen als das Genre")
};

/** A short sequence of strokes (2 to 6) that recurs across songs: style vocabulary, not a work. */
struct Gesture
{
    std::string key;                // tokens joined by ' '
    std::string text;               // German, readable
    int length = 0;                 // strokes
    int count = 0;
    std::vector<int> songs;
    double weight = 0;              // count share, raised for author-marked gestures
};

struct RiffType
{
    std::string name;               // author-given or generated ("Art 1")
    int medoid = -1;                // index into BandProfile::riffs
    std::vector<int> riffs;
    double silhouette = 0;
    bool templateOnly = false;      // 2 or 3 riffs: a template, not a statistic
};

/** Separate axes instead of one dial, each 0..1; -1 where the tabs do not tell. */
struct Axes
{
    double hell = -1;               // register, open strings, intervals
    double energie = -1;            // density, accents, palm mute, tempo
    double verschachtelt = -1;      // syncopation, odd groupings, cycle length, meter changes
    double schwer = -1;             // speed, stretches, position shifts, techniques
};

struct SaturationPoint
{
    int songs = 0;                  // profile built from the first n songs
    double divergence = 0;          // mean Jensen-Shannon divergence to the profile of the previous step
    int newGestures = 0;            // gestures that appeared with this step
};

struct BandProfile
{
    std::string genre;
    std::string band;
    std::vector<ProfileSong> songs;
    std::vector<ProfileRiff> riffs;
    Groups raw;                     // the band's own counts
    Groups smoothed;                // shrunk toward the genre
    std::map<std::string, double> bandWeight;   // per group: n / (n + shrinkK)
    std::vector<std::string> unknown;           // groups the tabs do not tell for this band
    std::vector<Marker> markers;
    std::vector<Gesture> gestures;
    std::vector<RiffType> types;
    double typeStability = 0;       // bootstrap Jaccard of the chosen grouping
    Axes axes;
    std::vector<SaturationPoint> saturation;
    std::vector<std::string> notes; // German remarks for the report ("nur 3 Songs: Profil noch unsicher")
};

struct GenreProfile
{
    std::string genre;
    Groups pooled;                  // all bands of the genre, each band weighted equally
    std::vector<BandProfile> bands;
    /** Leave-one-song-out nearest-medoid assignment of songs to their band; -1 if fewer than 2 bands. */
    double separability = -1;
    double chance = -1;             // what guessing would reach
};

struct StyleProfile
{
    int version = 1;
    std::string hash;               // over the corpus input and the settings
    ProfileSettings settings;
    std::vector<std::string> featureNames;      // meaning of ProfileRiff::vector
    std::vector<GenreProfile> genres;
    std::vector<std::string> warnings;
};

/** One song of the corpus as the profile reads it. skip names why it stays out ("Duplikat", "Cover",
    "Lead-Spur"); empty if it counts. */
struct InputSong
{
    std::string genre, band, path, titel, album, qualitaet;
    std::string rifftext;
    std::vector<riff::import::Section> sections;
    std::string skip;
};

/** The songs listed in <root>/index.json with their rifftext; a missing index is a warning. */
std::vector<InputSong> readCorpusInput (const std::filesystem::path& corpusRoot, std::vector<std::string>& warnings);

/** The profile of the given songs, e.g. without held-back songs for an evaluation. */
StyleProfile buildProfileFrom (const std::vector<InputSong>&, const ProfileSettings& = {});

/** Reads the corpus index and the songs under root (as written by importCorpus) and builds the profile.
    Lead tracks, covers, duplicates and parts that are not riffs stay out. Deterministic for equal input. */
StyleProfile buildProfile (const std::filesystem::path& corpusRoot, const ProfileSettings& = {});
}
