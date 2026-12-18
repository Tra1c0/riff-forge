#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "riffimport/Extract.h"
#include "riffimport/Songsterr.h"

namespace riff::import
{
/** UTF-8 helpers so that paths with umlauts and spaces survive on Windows too. */
std::string pathToUtf8 (const std::filesystem::path&);
std::filesystem::path pathFromUtf8 (const std::string&);

/** Stable 64-bit hash (FNV-1a) as 16 lowercase hex digits. */
std::string hashHex (const std::string& bytes);

/** Reads and decodes one Songsterr PDF. nullopt with a German message in error if it fails. */
std::optional<Song> importPdfFile (const std::filesystem::path& pdfPath, std::string& error);

/** The check list ("pruefen") of a song as text, shared by the single-file tool and the corpus import. */
std::string pruefenReport (const Song&);

/** Writes the rifftext (without drums) and the check list. false and a message in error if a file cannot be written. */
bool writeSongFiles (const Song&, const std::filesystem::path& rifftextPath, const std::filesystem::path& pruefenPath,
                     std::string& error);

/** One song of the corpus: the content of its meta file plus where it lives. */
struct CorpusSong
{
    std::string path;           // relative to the root, '/' separators, the .rifftext (or .pdf if no rifftext)
    std::string genre;
    std::string band;
    std::string titel;
    std::string quelle = "songsterr-pdf";   // "songsterr-pdf" | "rifftext"
    std::string qualitaet = "unbekannt";    // "unbekannt" | "offiziell" | "geprueft" | "community" | "ki"
    bool cover = false;
    std::string spur = "rhythmus";          // "rhythmus" | "lead" | "beides"
    std::string album;
    std::vector<Section> abschnitte;        // firstBar = takt
    std::string pdfHash;
    std::string importHash;
    bool bearbeitet = false;
    int zuPruefen = 0;
    int takte = 0;
    int anschlaege = 0;
    int teile = 0;              // parts the extraction found (riffs, fills, solos, ...)
    int riffFamilien = 0;       // riff families that count for the band profile; 0 for a lead track
    std::string duplikatVon;    // path of the first song of the duplicate group; empty if none
};

struct CorpusMessage
{
    std::string path;           // relative to the root; empty = whole corpus
    std::string text;
};

struct CorpusBand
{
    std::string genre;
    std::string band;
    int songs = 0;
    int takte = 0;
    int zuPruefen = 0;
    int bearbeitet = 0;
    int duplikate = 0;
    int warnungen = 0;
    int riffFamilien = 0;
};

struct CorpusResult
{
    bool rootMissing = false;
    std::vector<CorpusSong> songs;      // sorted by path
    std::vector<CorpusBand> baender;    // sorted by genre, band
    std::vector<CorpusMessage> warnings;
    std::vector<CorpusMessage> errors;
};

/** The review list of the extracted parts ("teile") of a song as text: kind, bars, plays, reasons. */
std::string teileReport (const Extraction&);

/** Riff families of an extraction that count for a band profile (kind Riff, each family once). */
int countRiffFamilies (const Extraction&);

/** Imports every <root>/<genre>/<band>/<song>.pdf (or user-made .rifftext), writes .rifftext, .pruefen.txt,
    .teile.txt and .meta.json next to it and <root>/index.json. Never overwrites a rifftext the author edited. Deletes nothing. */
CorpusResult importCorpus (const std::filesystem::path& root);

/** Transposition-invariant fingerprint: (interval to the lowest note of the previous event, duration) per event. */
std::vector<std::pair<int, int>> fingerprint (const Riff&);

/** Lowercase title without bracket groups, punctuation, whitespace and the word "live". */
std::string normalisedTitle (const std::string& title);
}
