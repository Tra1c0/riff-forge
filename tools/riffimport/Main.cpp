// riffimport: reads Songsterr PDF exports and writes the tabs as .rifftext plus a list of places to check.
// Usage: riffimport <tab.pdf> <out.rifftext>
//        riffimport profil [korpus] [ziel]   (defaults: privat/korpus, privat/profile)
//        riffimport erzeugen <genre> <band> [--profil datei] [--ziel ordner] [--anzahl N] [--seed N] [--staerke 0..2]
//                   [--abstand 0..1] [--art N] [--frei technik:t,dauer:16T] [--kopie N]
//        riffimport bewerten [korpus] [ziel] [--anzahl N] [--zurueck N] [--staerke 0..2] [--abstand 0..1] [--seed N]
//        riffimport korpus [root]      (default root: privat/korpus; layout <root>/<genre>/<band>/<song>.pdf)
// The check list goes next to the output as <out>.pruefen.txt. Nothing leaves the computer.

#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "Args.h"
#include "riffcore/RiffText.h"
#include "riffimport/Corpus.h"
#include "riffimport/EvalReport.h"
#include "riffimport/Evaluate.h"
#include "riffimport/ProfileIo.h"
#include "riffimport/StyleGenerate.h"

namespace
{
int runCorpus (const std::string& rootText)
{
    using namespace riff::import;
    const auto result = importCorpus (pathFromUtf8 (rootText));
    if (result.rootMissing)
    {
        std::cerr << "Korpus-Ordner fehlt: " << rootText << "\n";
        return 1;
    }
    std::string genre;
    for (const auto& b : result.baender)
    {
        if (b.genre != genre)
        {
            genre = b.genre;
            std::cout << genre << "\n";
        }
        std::cout << "  " << b.band << ": " << b.songs << " Songs, " << b.takte << " Takte, " << b.riffFamilien << " Riff-Familien, " << b.zuPruefen << " zu prüfen, "
                  << b.bearbeitet << " bearbeitet, " << b.duplikate << " Duplikate, " << b.warnungen << " Warnungen\n";
    }
    for (const auto& w : result.warnings)
        std::cout << "Warnung " << w.path << ": " << w.text << "\n";
    for (const auto& e : result.errors)
        std::cerr << "Fehler " << e.path << ": " << e.text << "\n";
    std::cout << result.songs.size() << " Songs, " << result.warnings.size() << " Warnungen, " << result.errors.size()
              << " Fehler (Index: " << rootText << "/index.json)\n";
    return 0;
}

int runProfile (const std::string& rootText, const std::string& outText)
{
    using namespace riff::import;
    const auto root = pathFromUtf8 (rootText);
    std::error_code ec;
    if (! std::filesystem::is_directory (root, ec))
    {
        std::cerr << "Korpus-Ordner fehlt: " << rootText << "\n";
        return 1;
    }
    const auto profile = riff::style::buildProfile (root);
    std::string error;
    if (! riff::style::writeProfile (profile, pathFromUtf8 (outText), error))
    {
        std::cerr << error << "\n";
        return 1;
    }
    for (const auto& g : profile.genres)
    {
        std::cout << g.genre << "\n";
        for (const auto& b : g.bands)
            std::cout << "  " << b.band << ": " << b.songs.size() << " Songs, " << b.riffs.size() << " Riffs, "
                      << b.types.size() << " Riff-Arten, " << b.markers.size() << " Kennzeichen\n";
    }
    for (const auto& w : profile.warnings)
        std::cout << "Warnung: " << w << "\n";
    std::cout << "Profil geschrieben: " << outText << "/profil.json\n";
    return 0;
}

// Replaces characters that are invalid in Windows file names.
std::string safeName (std::string s)
{
    for (auto& c : s)
        if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|')
            c = '_';
    return s;
}

// Free "<stem>.rifftext" / "<stem>.txt" pair: appends " (2)", " (3)"... to the stem while either exists.
std::string freeStem (const std::filesystem::path& dir, const std::string& stem)
{
    using riff::import::pathFromUtf8;
    std::error_code ec;
    for (int n = 1;; ++n)
    {
        const auto candidate = n == 1 ? stem : stem + " (" + std::to_string (n) + ")";
        if (! std::filesystem::exists (dir / pathFromUtf8 (candidate + ".rifftext"), ec)
            && ! std::filesystem::exists (dir / pathFromUtf8 (candidate + ".txt"), ec))
            return candidate;
    }
}

bool writeText (const std::filesystem::path& p, const std::string& text)
{
    std::ofstream f (p, std::ios::binary);
    f << text;
    return static_cast<bool> (f);
}

int runGenerate (const std::vector<std::string>& args)
{
    using namespace riff::import;
    riff::cli::GenerateArgs a;
    std::string error;
    if (! riff::cli::parseGenerateArgs (args, a, error))
    {
        std::cerr << error << "\n";
        return 1;
    }
    std::ifstream in (pathFromUtf8 (a.profile), std::ios::binary);
    if (! in)
    {
        std::cerr << "Profil fehlt: " << a.profile << " – erst riffimport profil laufen lassen\n";
        return 1;
    }
    std::stringstream buffer;
    buffer << in.rdbuf();
    const auto profile = riff::style::profileFromJson (buffer.str(), error);
    if (! profile)
    {
        std::cerr << "Profil fehlt: " << a.profile << " – " << error << " – erst riffimport profil laufen lassen\n";
        return 1;
    }

    const auto dir = pathFromUtf8 (a.target) / pathFromUtf8 (safeName (a.genre)) / pathFromUtf8 (safeName (a.band));
    int written = 0;
    for (int i = 0; i < a.count; ++i)
    {
        riff::style::StyleRequest request;
        request.genre = a.genre;
        request.band = a.band;
        request.type = a.type;
        request.signature = a.signature;
        request.distance = a.distance;
        request.unlock = a.unlock;
        request.maxCopy = a.maxCopy;
        request.seed = a.seed + (std::uint64_t) i;
        const auto result = riff::style::generateFromProfile (*profile, request);
        for (const auto& p : result.problems)
            std::cerr << (result.ok ? "Hinweis (Seed " : "Problem (Seed ") << request.seed << "): " << p << "\n";
        if (! result.ok)
            continue;

        std::error_code ec;
        std::filesystem::create_directories (dir, ec);
        if (ec)
        {
            std::cerr << "Ordner nicht anlegbar: " << pathToUtf8 (dir) << "\n";
            return 1;
        }
        const auto stem = freeStem (dir, safeName (a.band) + " " + std::to_string (request.seed));
        const auto riffPath = dir / pathFromUtf8 (stem + ".rifftext");
        const auto notePath = dir / pathFromUtf8 (stem + ".txt");

        std::ostringstream note;
        for (const auto& line : result.best.explanation)
            note << line << "\n";
        note << std::fixed << std::setprecision (2) << "längste Übernahme: " << result.best.longestCopy << " Anschläge\n"
             << "Überschneidung: " << result.best.overlap << "\n"
             << "logProb: " << result.best.logProb << "\n";
        if (! writeText (riffPath, riff::printRiffText (result.best.riff, false)) || ! writeText (notePath, note.str()))
        {
            std::cerr << "Schreiben fehlgeschlagen: " << pathToUtf8 (riffPath) << "\n";
            return 1;
        }
        std::cout << pathToUtf8 (riffPath) << "  längste Übernahme " << result.best.longestCopy << ", Überschneidung "
                  << std::fixed << std::setprecision (2) << result.best.overlap << "\n";
        ++written;
    }
    return written > 0 ? 0 : 2;
}

int runEvaluate (const std::vector<std::string>& args)
{
    using namespace riff::import;
    riff::cli::EvaluateArgs a;
    std::string error;
    if (! riff::cli::parseEvaluateArgs (args, a, error))
    {
        std::cerr << error << "\n";
        return 1;
    }
    const auto root = pathFromUtf8 (a.corpus);
    std::error_code ec;
    if (! std::filesystem::is_directory (root, ec))
    {
        std::cerr << "Korpus-Ordner fehlt: " << a.corpus << "\n";
        return 1;
    }
    std::vector<std::string> readWarnings;
    const auto songs = riff::style::readCorpusInput (root, readWarnings);

    riff::style::EvalSettings settings;
    settings.generated = a.count;
    settings.holdOutEvery = a.holdOutEvery;
    settings.request.signature = a.signature;
    settings.request.distance = a.distance;
    settings.seed = a.seed;
    auto report = riff::style::evaluateCorpus (songs, settings);
    report.warnings.insert (report.warnings.begin(), readWarnings.begin(), readWarnings.end());

    const auto dir = pathFromUtf8 (a.target);
    std::filesystem::create_directories (dir, ec);
    if (ec)
    {
        std::cerr << "Ordner nicht anlegbar: " << a.target << "\n";
        return 1;
    }
    // Never overwrite: free "<stem>.txt" / "<stem>.json" pair.
    const auto base = "bewertung " + std::to_string (a.seed);
    std::string stem = base;
    for (int n = 2; std::filesystem::exists (dir / pathFromUtf8 (stem + ".txt"), ec) || std::filesystem::exists (dir / pathFromUtf8 (stem + ".json"), ec); ++n)
        stem = base + " (" + std::to_string (n) + ")";
    const auto textPath = dir / pathFromUtf8 (stem + ".txt");
    const auto jsonPath = dir / pathFromUtf8 (stem + ".json");
    if (! writeText (textPath, riff::style::evalReportText (report, settings)) || ! writeText (jsonPath, riff::style::evalReportJson (report)))
    {
        std::cerr << "Schreiben fehlgeschlagen: " << pathToUtf8 (textPath) << "\n";
        return 1;
    }

    for (const auto& b : report.bands)
    {
        std::cout << b.genre << " / " << b.band << ": " << b.generatedRiffs << " erzeugt, Überlappung " << std::fixed << std::setprecision (2)
                  << b.meanOverlapGenerated;
        if (b.meanOverlapTraining >= 0)
            std::cout << " (Training " << b.meanOverlapTraining << ")";
        else
            std::cout << " (ohne Maßstab)";
        if (b.generatedAttributed >= 0)
            std::cout << ", Zuordnung " << std::setprecision (0) << b.generatedAttributed * 100 << " % (Zufall " << b.chance * 100 << " %)";
        std::cout << "\n";
    }
    for (const auto& w : report.warnings)
        std::cout << "Warnung: " << w << "\n";
    std::cout << "Bewertung geschrieben: " << pathToUtf8 (textPath) << " und .json\n";
    return 0;
}
}

int main (int argc, char** argv)
{
    using namespace riff::import;
    if (argc >= 2 && std::string (argv[1]) == "erzeugen")
        return runGenerate (std::vector<std::string> (argv + 2, argv + argc));
    if (argc >= 2 && std::string (argv[1]) == "bewerten")
        return runEvaluate (std::vector<std::string> (argv + 2, argv + argc));
    if (argc >= 2 && std::string (argv[1]) == "korpus" && argc <= 3)
        return runCorpus (argc == 3 ? argv[2] : "privat/korpus");
    if (argc >= 2 && std::string (argv[1]) == "profil" && argc <= 4)
        return runProfile (argc >= 3 ? argv[2] : "privat/korpus", argc == 4 ? argv[3] : "privat/profile");
    if (argc != 3)
    {
        std::cerr << "Aufruf: riffimport <tab.pdf> <ausgabe.rifftext>\n        riffimport korpus [ordner]\n        riffimport profil [korpus] [ziel]\n"
                     "        riffimport bewerten [korpus] [ziel] [--anzahl 1..500] [--zurueck 2..20] [--staerke 0..2] [--abstand 0..1] [--seed N]\n"
                     "        riffimport erzeugen <genre> <band> [--profil datei] [--ziel ordner] [--anzahl 1..100] [--seed N]\n"
                     "                   [--staerke 0..2] [--abstand 0..1] [--art N] [--frei technik:t,dauer:16T] [--kopie N]\n";
        return 2;
    }
    std::string error;
    const auto song = importPdfFile (pathFromUtf8 (argv[1]), error);
    if (! song)
    {
        std::cerr << error << "\n";
        return 1;
    }
    const std::string out = argv[2];
    if (! writeSongFiles (*song, pathFromUtf8 (out), pathFromUtf8 (out + ".pruefen.txt"), error))
    {
        std::cerr << error << "\n";
        return 1;
    }
    std::cout << out << ": " << song->riff.bars.size() << " Takte, " << song->issues.size() << " Stellen zu prüfen (siehe "
              << out << ".pruefen.txt)\n";
    return 0;
}
