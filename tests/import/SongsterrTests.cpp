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
    // A font whose codes 1..4 read f, u, l, T, for marks written as text.
    const std::string cmap = "/CIDInit /ProcSet findresource begin 12 dict begin begincmap\n"
                             "4 beginbfchar\n<0001> <0066>\n<0002> <0075>\n<0003> <006C>\n<0004> <0054>\nendbfchar\nendcmap end end\n";
    std::vector<std::string> objs { "<</Type /Catalog /Pages 2 0 R>>", "<</Type /Pages /Kids [3 0 R] /Count 1 /MediaBox [0 0 595 842]>>",
                                    "<</Type /Page /Parent 2 0 R /Contents 4 0 R /Resources <</Font <</F1 5 0 R>>>>>>",
                                    "<</Length " + std::to_string (c.size()) + ">> stream\n" + c + "\nendstream",
                                    "<</Type /Font /Subtype /Type0 /BaseFont /AAAAAA+Test /Encoding /Identity-H /ToUnicode 6 0 R"
                                    " /DescendantFonts [7 0 R]>>",
                                    "<</Length " + std::to_string (cmap.size()) + ">> stream\n" + cmap + "\nendstream",
                                    "<</Type /Font /Subtype /CIDFontType2 /DW 500>>" };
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

/** A "1" of straight segments, centred on (cx, cy), in the proportions of the tab font. */
std::string one (double cx, double cy)
{
    const double w = 4.3 / 8, h = 6.7 / 12;
    const std::vector<std::pair<double, double>> cells { { 5, 0 }, { 8, 0 }, { 8, 12 }, { 5, 12 }, { 5, 5 }, { 2, 5 }, { 0, 4 }, { 0, 3 }, { 3, 1.5 } };
    std::string c;
    for (std::size_t i = 0; i < cells.size(); ++i)
        c += num (cx - 2.15 + cells[i].first * w) + " " + num (cy + 3.35 - cells[i].second * h) + (i == 0 ? " m " : " l ");
    return c + "h f\n";
}

/** Text in the test font: f u l T. */
std::string text (double x, double y, const std::string& word)
{
    std::string codes;
    for (const char ch : word)
        codes += ch == 'f' ? "0001" : ch == 'u' ? "0002" : ch == 'l' ? "0003" : "0004";
    return "BT /F1 6 Tf " + num (x) + " " + num (y) + " Td <" + codes + "> Tj ET\n";
}

/** Arc over the lowest line from x0 to x1, filled crescent. */
std::string arcOver (double x0, double x1)
{
    const double y = kLow + 4, m = (x0 + x1) / 2;
    return num (x0) + " " + num (y) + " m " + num (m) + " " + num (y + 6) + " " + num (m) + " " + num (y + 6) + " " + num (x1) + " " + num (y) + " c "
           + num (m) + " " + num (y + 4.5) + " " + num (m) + " " + num (y + 4.5) + " " + num (x0) + " " + num (y) + " c h f\n";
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

TEST_CASE ("songsterr: diamonds, slides, accents and legato arcs become techniques", "[import]")
{
    // 100: harmonic 0 (diamond before it) with an accent. 140: 0 slid into.
    // 180: 1 hammered from 140 under an arc. 220: 0 pulled off from 180 under the same arc.
    const std::string diamond = num (92.5) + " " + num (kLow) + " m " + num (94.5) + " " + num (kLow + 2) + " l " + num (96.5) + " " + num (kLow)
                                + " l " + num (94.5) + " " + num (kLow - 2) + " l h f\n";
    const std::string slide = num (110) + " " + num (kLow + 0.5) + " m " + num (137) + " " + num (kLow - 1) + " l " + num (137) + " "
                              + num (kLow - 2.5) + " l " + num (110) + " " + num (kLow - 1) + " l h f\n";
    const std::string accent = num (97) + " " + num (kTop + 9) + " m " + num (103) + " " + num (kTop + 7) + " l " + num (97) + " " + num (kTop + 5)
                               + " l S\n";
    std::string extra = diamond + slide + accent + one (180, kLow) + arcOver (142, 218);
    for (const double x : { 100.0, 140.0, 180.0, 220.0 })
        extra += stem (x, 1.5);
    const auto song = readPage (tabPage ({ { 100, 0 }, { 140, 0 }, { 220, 0 } }, { 40, 400 }, extra));
    REQUIRE (song.riff.events.size() == 4);
    const auto& e = song.riff.events;
    CHECK (e[0].artic == (Accent | Harmonic));
    CHECK (e[1].artic == SlideIn);
    CHECK (e[2].notes.at (0).fret == 1);
    CHECK (e[2].artic == HammerOn);
    CHECK (e[3].artic == PullOff);
    CHECK (issueText (song) == "");
}

TEST_CASE ("songsterr: bend amounts and T above the staff mark the note below", "[import]")
{
    // "full" over the tip of a bend from the note at 60; "T" over the note at 140.
    std::string extra = text (72, kTop + 14, "full") + text (139, kTop + 14, "T");
    for (const double x : { 60.0, 100.0, 140.0, 180.0 })
        extra += stem (x, 1.5);
    const auto song = readPage (tabPage ({ { 60, 0 }, { 100, 0 }, { 140, 0 }, { 180, 0 } }, { 40, 400 }, extra));
    REQUIRE (song.riff.events.size() == 4);
    CHECK ((song.riff.events[0].artic & Bend) != 0);
    CHECK ((song.riff.events[1].artic & Bend) == 0);
    CHECK ((song.riff.events[2].artic & Tap) != 0);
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
