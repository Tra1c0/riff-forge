#include "riffimport/EvalReport.h"

#include <algorithm>
#include <cstdio>
#include <sstream>

#include <nlohmann/json.hpp>

namespace riff::style
{
namespace
{
std::string fmt (double v, int digits)
{
    // -1 marks "not measured" (no held-back songs, one band only): show a dash instead of a number.
    if (v < 0)
        return "-";
    char buf[64];
    std::snprintf (buf, sizeof (buf), "%.*f", digits, v);
    return buf;
}

std::string percent (double v) { return fmt (v * 100.0, 0) + " %"; }

std::string pad (std::string s, std::size_t width)
{
    // Count code points, not bytes, so umlauts align.
    std::size_t len = 0;
    for (unsigned char c : s)
        if ((c & 0xC0) != 0x80)
            ++len;
    if (len < width)
        s.append (width - len, ' ');
    return s;
}

std::string padLeft (const std::string& s, std::size_t width)
{
    std::size_t len = 0;
    for (unsigned char c : s)
        if ((c & 0xC0) != 0x80)
            ++len;
    return len < width ? std::string (width - len, ' ') + s : s;
}

nlohmann::json toJson (const BandEval& b)
{
    nlohmann::json features = nlohmann::json::array();
    for (const auto& f : b.features)
        features.push_back ({ { "name", f.name }, { "overlapGenerated", f.overlapGenerated }, { "overlapTraining", f.overlapTraining },
                              { "klGenerated", f.klGenerated }, { "klTraining", f.klTraining } });
    nlohmann::json groups = nlohmann::json::array();
    for (const auto& g : b.groups)
        groups.push_back ({ { "group", g.group }, { "jsGenerated", g.jsGenerated }, { "jsTraining", g.jsTraining } });
    return { { "genre", b.genre }, { "band", b.band }, { "trainSongs", b.trainSongs }, { "heldOutSongs", b.heldOutSongs },
             { "trainRiffs", b.trainRiffs }, { "heldOutRiffs", b.heldOutRiffs }, { "generatedRiffs", b.generatedRiffs },
             { "failedRequests", b.failedRequests }, { "features", features }, { "groups", groups },
             { "meanOverlapGenerated", b.meanOverlapGenerated }, { "meanOverlapTraining", b.meanOverlapTraining },
             { "meanJsGenerated", b.meanJsGenerated }, { "meanJsTraining", b.meanJsTraining },
             { "diversityGenerated", b.diversityGenerated }, { "diversityReal", b.diversityReal },
             { "nearDuplicatePairs", b.nearDuplicatePairs }, { "generatedAttributed", b.generatedAttributed },
             { "heldOutAttributed", b.heldOutAttributed }, { "chance", b.chance }, { "longestCopy", b.longestCopy },
             { "overlap", b.overlap }, { "verdict", b.verdict } };
}
}

std::string evalReportText (const EvalReport& report, const EvalSettings& settings)
{
    std::ostringstream o;
    o << "Bewertung der Stilerzeugung\n===========================\n\n"
         "Überlappung nahe am Trainingswert heißt: erzeugte Riffs streuen wie echte. "
         "Zuordnung weit über dem Zufall heißt: die Band ist erkennbar.\n\n";

    for (const auto& b : report.bands)
    {
        o << "== " << b.genre << " / " << b.band << " ==\n";
        o << "Songs: " << b.trainSongs << " Training, " << b.heldOutSongs << " zurückgehalten; Riffs: " << b.trainRiffs << " Training, "
          << b.heldOutRiffs << " zurückgehalten, " << b.generatedRiffs << " erzeugt, " << b.failedRequests << " Anfragen fehlgeschlagen\n";
        o << "Einstellungen: Stärke " << fmt (settings.request.signature, 2) << ", Abstand " << fmt (settings.request.distance, 2)
          << ", jeder " << settings.holdOutEvery << ". Song zurückgehalten, " << settings.generated << " erzeugt\n\n";

        auto features = b.features;
        std::stable_sort (features.begin(), features.end(), [] (const FeatureCompare& x, const FeatureCompare& y)
                          { return x.overlapTraining - x.overlapGenerated > y.overlapTraining - y.overlapGenerated; });
        o << "Merkmale (größte Lücke zuerst)\n" << pad ("  Merkmal", 42) << padLeft ("Überl. erz.", 12) << padLeft ("Überl. Tr.", 12)
          << padLeft ("KL erz.", 10) << padLeft ("KL Tr.", 10) << "\n";
        for (const auto& f : features)
            o << pad ("  " + f.name, 42) << padLeft (fmt (f.overlapGenerated, 2), 12) << padLeft (fmt (f.overlapTraining, 2), 12)
              << padLeft (fmt (f.klGenerated, 2), 10) << padLeft (fmt (f.klTraining, 2), 10) << "\n";

        auto groups = b.groups;
        std::stable_sort (groups.begin(), groups.end(), [] (const GroupCompare& x, const GroupCompare& y)
                          { return x.jsGenerated - x.jsTraining > y.jsGenerated - y.jsTraining; });
        o << "\nGruppen (größte Abweichung zuerst)\n" << pad ("  Gruppe", 42) << padLeft ("JS erz.", 12) << padLeft ("JS Tr.", 12) << "\n";
        for (const auto& g : groups)
            o << pad ("  " + g.group, 42) << padLeft (fmt (g.jsGenerated, 3), 12) << padLeft (fmt (g.jsTraining, 3), 12) << "\n";

        o << "\nMittelwerte: Überlappung erzeugt " << fmt (b.meanOverlapGenerated, 2) << " / Training " << fmt (b.meanOverlapTraining, 2)
          << ", JS erzeugt " << fmt (b.meanJsGenerated, 3) << " / Training " << fmt (b.meanJsTraining, 3) << "\n";
        o << "Vielfalt: erzeugt " << fmt (b.diversityGenerated, 2) << ", echt " << fmt (b.diversityReal, 2) << "; Beinahe-Duplikate: "
          << b.nearDuplicatePairs << " Paare\n";
        if (b.generatedAttributed < 0)
            o << "Zuordnung: nur eine Band im Genre\n";
        else
            o << "Zuordnung: erzeugt " << percent (b.generatedAttributed) << ", zurückgehalten " << percent (b.heldOutAttributed)
              << ", Zufall " << percent (b.chance) << "\n";
        o << "Kopierschutz: längste Übernahme " << b.longestCopy << " Anschläge, Überschneidung " << percent (b.overlap) << "\n";
        o << "\nUrteil\n";
        for (const auto& v : b.verdict)
            o << "  " << v << "\n";
        o << "\n";
    }

    if (! report.warnings.empty())
    {
        o << "Warnungen\n";
        for (const auto& w : report.warnings)
            o << "  " << w << "\n";
    }
    return o.str();
}

std::string evalReportJson (const EvalReport& report)
{
    nlohmann::json bands = nlohmann::json::array();
    for (const auto& b : report.bands)
        bands.push_back (toJson (b));
    nlohmann::json j = { { "bands", bands }, { "warnings", report.warnings } };
    return j.dump (2);
}
}
