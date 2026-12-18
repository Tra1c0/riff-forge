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
std::string tabPage (const std::vector<std::pair<double, int>>& notes, const std::vector<double>& barXs)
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
