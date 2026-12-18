// riffimport: reads Songsterr PDF exports and writes the tabs as .rifftext plus a list of places to check.
// Usage: riffimport <tab.pdf> <out.rifftext>
//        riffimport korpus [root]      (default root: privat/korpus; layout <root>/<genre>/<band>/<song>.pdf)
// The check list goes next to the output as <out>.pruefen.txt. Nothing leaves the computer.

#include <iostream>
#include <string>

#include "riffimport/Corpus.h"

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
}

int main (int argc, char** argv)
{
    using namespace riff::import;
    if (argc >= 2 && std::string (argv[1]) == "korpus" && argc <= 3)
        return runCorpus (argc == 3 ? argv[2] : "privat/korpus");
    if (argc != 3)
    {
        std::cerr << "Aufruf: riffimport <tab.pdf> <ausgabe.rifftext>\n        riffimport korpus [ordner]\n";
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
