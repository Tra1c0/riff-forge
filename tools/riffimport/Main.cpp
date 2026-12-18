// riffimport: reads Songsterr PDF exports and writes the tabs as .rifftext plus a list of places to check.
// Usage: riffimport <tab.pdf> <out.rifftext>
//        riffimport profil [korpus] [ziel]   (defaults: privat/korpus, privat/profile)
//        riffimport korpus [root]      (default root: privat/korpus; layout <root>/<genre>/<band>/<song>.pdf)
// The check list goes next to the output as <out>.pruefen.txt. Nothing leaves the computer.

#include <filesystem>
#include <iostream>
#include <string>

#include "riffimport/Corpus.h"
#include "riffimport/ProfileIo.h"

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
}

int main (int argc, char** argv)
{
    using namespace riff::import;
    if (argc >= 2 && std::string (argv[1]) == "korpus" && argc <= 3)
        return runCorpus (argc == 3 ? argv[2] : "privat/korpus");
    if (argc >= 2 && std::string (argv[1]) == "profil" && argc <= 4)
        return runProfile (argc >= 3 ? argv[2] : "privat/korpus", argc == 4 ? argv[3] : "privat/profile");
    if (argc != 3)
    {
        std::cerr << "Aufruf: riffimport <tab.pdf> <ausgabe.rifftext>\n        riffimport korpus [ordner]\n        riffimport profil [korpus] [ziel]\n";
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
