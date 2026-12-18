#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <sstream>

#include "miniz.h"
#include "riffimport/Pdf.h"

using Catch::Approx;
using namespace riff;

namespace
{
std::string deflate (const std::string& raw)
{
    mz_ulong len = mz_compressBound (static_cast<mz_ulong> (raw.size()));
    std::string out (len, '\0');
    REQUIRE (mz_compress (reinterpret_cast<unsigned char*> (out.data()), &len,
                          reinterpret_cast<const unsigned char*> (raw.data()), static_cast<mz_ulong> (raw.size())) == MZ_OK);
    out.resize (len);
    return out;
}

/** Builds a PDF from object bodies (numbered from 1) with a correct xref table. */
std::string buildPdf (const std::vector<std::string>& objects, bool withXref = true)
{
    std::string out = "%PDF-1.4\n";
    std::vector<std::size_t> offsets;
    for (std::size_t i = 0; i < objects.size(); ++i)
    {
        offsets.push_back (out.size());
        out += std::to_string (i + 1) + " 0 obj\n" + objects[i] + "\nendobj\n";
    }
    const auto xref = out.size();
    if (withXref)
    {
        out += "xref\n0 " + std::to_string (objects.size() + 1) + "\n0000000000 65535 f \n";
        for (const auto o : offsets)
        {
            char line[24];
            std::snprintf (line, sizeof line, "%010zu 00000 n \n", o);
            out += line;
        }
    }
    out += "trailer\n<</Size " + std::to_string (objects.size() + 1) + " /Root 1 0 R>>\nstartxref\n"
           + std::to_string (withXref ? xref : 0) + "\n%%EOF\n";
    return out;
}

std::string stream (const std::string& dict, const std::string& data)
{
    return "<<" + dict + " /Length " + std::to_string (data.size()) + ">> stream\n" + data + "\nendstream";
}

std::vector<std::string> sampleObjects (bool compressed)
{
    // A form XObject flipped like Songsterr's output, a stroked line, a filled curve and text through ToUnicode.
    const std::string form = "0 0 m 100 0 l S\n"
                             "10 20 m 10 25 15 30 20 30 c h f\n"
                             "BT /F1 12 Tf 1 0 0 -1 0 0 Tm 5 40 Td <00010002> Tj ET\n";
    const std::string page = "1 0 0 1 50 100 cm /X1 Do\n";
    const std::string cmap = "/CIDInit /ProcSet findresource begin 12 dict begin begincmap\n"
                             "2 beginbfchar\n<0001> <0050>\n<0002> <002E>\nendbfchar\nendcmap end end\n";
    auto enc = [&] (const std::string& s, const std::string& extra = {}) {
        return compressed ? stream ("/Filter /FlateDecode" + extra, deflate (s)) : stream (extra, s);
    };
    return { "<</Type /Catalog /Pages 2 0 R>>",
             "<</Type /Pages /Kids [3 0 R] /Count 1 /MediaBox [0 0 200 300]>>",
             "<</Type /Page /Parent 2 0 R /Resources <</XObject <</X1 5 0 R>>>> /Contents 4 0 R>>",
             enc (page),
             enc (form, " /Type /XObject /Subtype /Form /Matrix [1 0 0 -1 0 0] /BBox [0 0 100 100]"
                        " /Resources <</Font <</F1 6 0 R>>>>"),
             "<</Type /Font /Subtype /Type0 /BaseFont /AAAAAA+Test /Encoding /Identity-H /ToUnicode 7 0 R"
             " /DescendantFonts [8 0 R]>>",
             enc (cmap),
             "<</Type /Font /Subtype /CIDFontType2 /DW 500 /W [1 [600 300]]>>" };
}
}

TEST_CASE ("pdf: shapes and text of a form land in page coordinates", "[import]")
{
    for (const bool compressed : { false, true })
        for (const bool xref : { true, false })
        {
            INFO ("compressed " << compressed << ", xref " << xref);
            std::string error;
            const auto doc = pdf::read (buildPdf (sampleObjects (compressed), xref), error);
            REQUIRE (doc);
            REQUIRE (doc->pages.size() == 1);
            const auto& p = doc->pages[0];
            CHECK (p.width == 200);
            CHECK (p.height == 300);
            REQUIRE (p.shapes.size() == 2);

            // Form matrix flips y; page cm moves by (50, 100); output y is measured from the top (300).
            const auto& line = p.shapes[0];
            CHECK (line.paint == pdf::Paint::Stroke);
            REQUIRE (line.subpaths.size() == 1);
            REQUIRE (line.subpaths[0].points.size() == 2);
            CHECK (line.subpaths[0].points[0].x == Approx (50));
            CHECK (line.subpaths[0].points[0].y == Approx (200));
            CHECK (line.subpaths[0].points[1].x == Approx (150));

            const auto& curve = p.shapes[1];
            CHECK (curve.paint == pdf::Paint::Fill);
            CHECK (curve.curves == 1);
            REQUIRE (curve.subpaths[0].points.size() == 4);
            CHECK (curve.subpaths[0].control == std::vector<bool> { false, true, true, false });
            CHECK (curve.subpaths[0].points[0].y == Approx (300 - (100 - 20)));
            CHECK (curve.subpaths[0].closed);

            REQUIRE (p.texts.size() == 1);
            CHECK (p.texts[0].text == "P.");
            CHECK (p.texts[0].font == "AAAAAA+Test");
            CHECK (p.texts[0].x == Approx (55));
            // Tm and the form matrix both flip y, so the text sits where a form path at y = 40 would be drawn.
            CHECK (p.texts[0].y == Approx (300 - (100 + 40)));
            CHECK (p.texts[0].size == Approx (12));
        }
}

TEST_CASE ("pdf: damaged input gives an error, not a crash", "[import]")
{
    std::string error;
    CHECK_FALSE (pdf::read ("", error));
    CHECK_FALSE (error.empty());
    CHECK_FALSE (pdf::read ("hello world", error));
    const auto good = buildPdf (sampleObjects (true));
    for (std::size_t cut = 0; cut < good.size(); cut += 37)
    {
        error.clear();
        const auto doc = pdf::read (good.substr (0, cut), error);
        CHECK ((doc.has_value() || ! error.empty()));
    }
    auto noisy = good;
    for (std::size_t i = 200; i < noisy.size(); i += 53)
        noisy[i] = static_cast<char> (noisy[i] ^ 0x5a);
    error.clear();
    const auto doc = pdf::read (noisy, error);
    CHECK ((doc.has_value() || ! error.empty()));
}

TEST_CASE ("pdf: a form that draws itself does not loop", "[import]")
{
    const std::string self = "/X1 Do 0 0 m 1 1 l S\n";
    const std::vector<std::string> objs { "<</Type /Catalog /Pages 2 0 R>>",
                                          "<</Type /Pages /Kids [3 0 R] /Count 1 /MediaBox [0 0 10 10]>>",
                                          "<</Type /Page /Parent 2 0 R /Resources <</XObject <</X1 4 0 R>>>> /Contents 5 0 R>>",
                                          stream (" /Type /XObject /Subtype /Form /Resources <</XObject <</X1 4 0 R>>>>", self),
                                          stream ("", "/X1 Do") };
    std::string error;
    const auto doc = pdf::read (buildPdf (objs), error);
    REQUIRE (doc);
    CHECK (doc->pages[0].shapes.size() == 1);
}
