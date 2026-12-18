#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdio>

#include "riffcore/RiffText.h"
#include "riffimport/Songsterr.h"

using namespace riff;

namespace
{
std::string num (double v)
{
    char b[32];
    std::snprintf (b, sizeof b, "%.2f", v);
    return b;
}

/** A self-made page in the layout of a Songsterr export (no real tab): six string lines 8 pt apart,
    bar lines, zeros centred on the lowest line, stems below. Coordinates are PDF user space (y up). */
std::string tabPage (const std::vector<std::pair<double, int>>& notes, const std::vector<double>& barXs, const std::string& extra = {})
{
    const double top = 700, gap = 8, x0 = 40, x1 = 400;
    std::string c;
    for (int k = 0; k < 6; ++k)
        c += num (x0) + " " + num (top - k * gap) + " m " + num (x1) + " " + num (top - k * gap) + " l\n";
    for (const double x : barXs)
        c += num (x) + " " + num (top) + " m " + num (x) + " " + num (top - 5 * gap) + " l\n";
    c += "S\n";
    const double low = top - 5 * gap;
    for (const auto& [x, stem] : notes)
    {
        // "0": outer and inner ellipse, as the tab font draws it.
        auto ellipse = [&] (double cx, double cy, double rx, double ry) {
            const double k = 0.5523;
            c += num (cx + rx) + " " + num (cy) + " m ";
            c += num (cx + rx) + " " + num (cy + k * ry) + " " + num (cx + k * rx) + " " + num (cy + ry) + " " + num (cx) + " " + num (cy + ry) + " c ";
            c += num (cx - k * rx) + " " + num (cy + ry) + " " + num (cx - rx) + " " + num (cy + k * ry) + " " + num (cx - rx) + " " + num (cy) + " c ";
            c += num (cx - rx) + " " + num (cy - k * ry) + " " + num (cx - k * rx) + " " + num (cy - ry) + " " + num (cx) + " " + num (cy - ry) + " c ";
            c += num (cx + k * rx) + " " + num (cy - ry) + " " + num (cx + rx) + " " + num (cy - k * ry) + " " + num (cx + rx) + " " + num (cy) + " c h\n";
        };
        ellipse (x, low, 2.15, 3.35);
        ellipse (x, low, 0.85, 2.3);
        c += "f\n";
        if (stem > 0)
            c += num (x) + " " + num (low - 1.5 * gap) + " m " + num (x) + " " + num (low - (stem == 2 ? 2.25 : 3.0) * gap) + " l S\n";
    }
    c += extra;
    std::vector<std::string> objs { "<</Type /Catalog /Pages 2 0 R>>", "<</Type /Pages /Kids [3 0 R] /Count 1 /MediaBox [0 0 595 842]>>",
                                    "<</Type /Page /Parent 2 0 R /Contents 4 0 R>>",
                                    "<</Length " + std::to_string (c.size()) + ">> stream\n" + c + "\nendstream" };
    std::string out = "%PDF-1.4\n";
    for (std::size_t i = 0; i < objs.size(); ++i)
        out += std::to_string (i + 1) + " 0 obj\n" + objs[i] + "\nendobj\n";
    return out + "trailer\n<</Root 1 0 R>>\n%%EOF\n";
}
}

TEST_CASE ("songsterr: frets, stems and bars of a drawn tab page", "[import]")
{
    // Bar 1: four quarters (full stems). Bar 2: a half (short stem) and two quarters.
    const auto pdfText = tabPage ({ { 60, 1 }, { 100, 1 }, { 140, 1 }, { 180, 1 }, { 240, 2 }, { 320, 1 }, { 360, 1 } }, { 40, 220, 400 });
    std::string error;
    const auto doc = pdf::read (pdfText, error);
    REQUIRE (doc);
    std::vector<import::Issue> fatal;
    const auto song = import::readSongsterr (*doc, fatal);
    REQUIRE (song);
    CHECK (fatal.empty());
    REQUIRE (song->riff.bars.size() == 2);
    CHECK (song->riff.bars[0].sig == TimeSig { 4, 4 });
    CHECK (song->riff.bars[1].start == kWhole);
    REQUIRE (song->riff.events.size() == 7);
    CHECK (song->riff.events[0].duration == kQuarter);
    CHECK (song->riff.events[4].onset == kWhole);
    CHECK (song->riff.events[4].duration == kHalf);
    CHECK (song->riff.events[6].onset == kWhole + kHalf + kQuarter);
    const auto& n = song->riff.events[0].notes.at (0);
    CHECK (n.string == 0);
    CHECK (n.fret == 0);
    CHECK (n.midi == 40);
    CHECK (checkInvariants (song->riff).empty());
    std::vector<RiffTextError> errors;
    CHECK (parseRiffText (printRiffText (song->riff, false), errors));
}

TEST_CASE ("songsterr: a short bar is flagged, not stretched silently", "[import]")
{
    // Bar 2 stays empty and reads as a whole-bar rest.
    const auto pdfText = tabPage ({ { 60, 1 }, { 100, 1 }, { 140, 1 } }, { 40, 220, 400 });
    std::string error;
    const auto doc = pdf::read (pdfText, error);
    REQUIRE (doc);
    std::vector<import::Issue> fatal;
    const auto song = import::readSongsterr (*doc, fatal);
    REQUIRE (song);
    REQUIRE (song->riff.bars.size() == 2);
    CHECK (song->riff.bars[0].sig == TimeSig { 4, 4 });
    CHECK (song->riff.events.size() == 3);
    const bool flagged = std::any_of (song->issues.begin(), song->issues.end(), [] (const import::Issue& i) {
        return i.bar == 1 && i.message.find ("3/4") != std::string::npos;
    });
    CHECK (flagged);
}

namespace
{
constexpr double kTop = 700, kGap = 8, kLow = kTop - 5 * kGap;

/** Filled rectangle, PDF user space. */
std::string rect (double x, double y, double w, double h)
{
    return num (x) + " " + num (y) + " " + num (w) + " " + num (h) + " re f\n";
}

/** Dead-note x of straight segments only, centred on (cx, cy). */
std::string deadNote (double cx, double cy)
{
    const double a = 2.15, b = 3.35, t = 1.1;
    const std::vector<std::pair<double, double>> pts { { -a, b }, { -a + t, b }, { 0, 0.9 }, { a - t, b }, { a, b }, { 0.55, 0 },
                                                       { a, -b }, { a - t, -b }, { 0, -0.9 }, { -a + t, -b }, { -a, -b }, { -0.55, 0 } };
    std::string c;
    for (std::size_t i = 0; i < pts.size(); ++i)
        c += num (cx + pts[i].first) + " " + num (cy + pts[i].second) + (i == 0 ? " m " : " l ");
    return c + "h f\n";
}

std::string stem (double x, double length)
{
    return num (x) + " " + num (kLow - 1.5 * kGap) + " m " + num (x) + " " + num (kLow - (1.5 + length) * kGap) + " l S\n";
}

std::string issueText (const import::Song& song)
{
    std::string t;
    for (const auto& i : song.issues)
        if (i.bar > 0)
            t += std::to_string (i.bar) + ": " + i.message + "\n";
    return t;
}

import::Song readPage (const std::string& pdfText)
{
    std::string error;
    const auto doc = pdf::read (pdfText, error);
    REQUIRE (doc);
    std::vector<import::Issue> fatal;
    const auto song = import::readSongsterr (*doc, fatal);
    REQUIRE (song);
    return *song;
}
}

TEST_CASE ("songsterr: a dead-note x drawn from straight lines becomes a dead stroke", "[import]")
{
    const auto song = readPage (tabPage ({ { 60, 1 }, { 140, 1 }, { 180, 1 } }, { 40, 400 }, deadNote (100, kLow) + stem (100, 1.5)));
    REQUIRE (song.riff.events.size() == 4);
    const auto& dead = song.riff.events[1];
    CHECK (dead.onset == kQuarter);
    CHECK ((dead.artic & Dead) != 0);
    CHECK (dead.notes.at (0).fret == 0);
    CHECK ((song.riff.events[0].artic & Dead) == 0);
    CHECK (issueText (song) == "");
}

TEST_CASE ("songsterr: a stem after a tie arc continues the note before", "[import]")
{
    // Quarter at 60 tied over a fretless stem at 100: one half note, then two quarters.
    const std::string arc = num (62) + " " + num (kLow - 1) + " m " + num (80) + " " + num (kLow - 5) + " " + num (90) + " " + num (kLow - 5)
                            + " " + num (98) + " " + num (kLow - 1) + " c " + num (90) + " " + num (kLow - 3.5) + " " + num (80) + " "
                            + num (kLow - 3.5) + " " + num (62) + " " + num (kLow - 1) + " c h f\n";
    const auto song = readPage (tabPage ({ { 60, 1 }, { 140, 1 }, { 180, 1 } }, { 40, 400 }, arc + stem (100, 1.5)));
    REQUIRE (song.riff.events.size() == 3);
    CHECK (song.riff.events[0].duration == kHalf);
    CHECK (song.riff.events[1].onset == kHalf);
    CHECK (issueText (song) == "");
}

TEST_CASE ("songsterr: a double bar line of filled rectangles splits bars", "[import]")
{
    const std::string doubleBar = rect (218.5, kLow, 0.66, 5 * kGap) + rect (221.2, kLow, 0.66, 5 * kGap);
    const auto song = readPage (tabPage ({ { 60, 1 }, { 100, 1 }, { 140, 1 }, { 180, 1 }, { 240, 1 }, { 280, 1 }, { 320, 1 }, { 360, 1 } },
                                         { 40, 400 }, doubleBar));
    REQUIRE (song.riff.bars.size() == 2);
    CHECK (song.riff.events.size() == 8);
    CHECK (issueText (song) == "");
}

TEST_CASE ("songsterr: a square dot after a stem lengthens the note", "[import]")
{
    // Dotted half (short stem, square dot) and a quarter.
    const auto song = readPage (tabPage ({ { 60, 2 }, { 300, 1 } }, { 40, 400 }, rect (62.6, kLow - 2.1 * kGap, 1.32, 1.32)));
    REQUIRE (song.riff.events.size() == 2);
    CHECK (song.riff.events[0].duration == kHalf + kQuarter);
    CHECK (issueText (song) == "");
}

TEST_CASE ("songsterr: a page without a tab staff is refused with a reason", "[import]")
{
    const std::string page = "%PDF-1.4\n1 0 obj\n<</Type /Catalog /Pages 2 0 R>>\nendobj\n"
                             "2 0 obj\n<</Type /Pages /Kids [3 0 R] /Count 1 /MediaBox [0 0 100 100]>>\nendobj\n"
                             "3 0 obj\n<</Type /Page /Parent 2 0 R /Contents 4 0 R>>\nendobj\n"
                             "4 0 obj\n<</Length 15>> stream\n0 0 m 10 10 l S\nendstream\nendobj\ntrailer\n<</Root 1 0 R>>\n";
    std::string error;
    const auto doc = pdf::read (page, error);
    REQUIRE (doc);
    std::vector<import::Issue> fatal;
    CHECK_FALSE (import::readSongsterr (*doc, fatal));
    REQUIRE (fatal.size() == 1);
}
