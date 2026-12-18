// riffimport: reads a Songsterr PDF export and writes the tab as .rifftext plus a list of places to check.
// Usage: riffimport <tab.pdf> <out.rifftext>
// The check list goes next to the output as <out>.pruefen.txt. Nothing leaves the computer.

#include <fstream>
#include <iostream>
#include <sstream>

#include "riffcore/RiffText.h"
#include "riffimport/Songsterr.h"

int main (int argc, char** argv)
{
    if (argc != 3)
    {
        std::cerr << "Aufruf: riffimport <tab.pdf> <ausgabe.rifftext>\n";
        return 2;
    }
    std::ifstream in (argv[1], std::ios::binary);
    if (! in)
    {
        std::cerr << "Datei nicht lesbar: " << argv[1] << "\n";
        return 1;
    }
    std::stringstream bytes;
    bytes << in.rdbuf();
    std::string error;
    const auto doc = riff::pdf::read (bytes.str(), error);
    if (! doc)
    {
        std::cerr << "Kein lesbares PDF: " << error << "\n";
        return 1;
    }
    std::vector<riff::import::Issue> fatal;
    const auto song = riff::import::readSongsterr (*doc, fatal);
    if (! song)
    {
        for (const auto& f : fatal)
            std::cerr << f.message << "\n";
        return 1;
    }
    const std::string out = argv[2];
    std::ofstream (out, std::ios::binary) << riff::printRiffText (song->riff, false);

    std::ofstream report (out + ".pruefen.txt", std::ios::binary);
    report << "Titel: " << song->title << "\n";
    report << "Takte: " << song->riff.bars.size() << ", Anschläge: " << song->riff.events.size() << "\n\n";
    report << "Abschnitte:\n";
    for (const auto& s : song->sections)
        report << "  Takt " << s.firstBar << ": " << s.name << "\n";
    report << "\nZu prüfen (" << song->issues.size() << "):\n";
    for (const auto& i : song->issues)
    {
        report << "  ";
        if (i.bar > 0)
            report << "Takt " << i.bar;
        if (i.string > 0)
            report << ", Saite " << i.string;
        report << (i.bar > 0 || i.string > 0 ? ": " : "") << i.message << "\n";
    }
    std::cout << out << ": " << song->riff.bars.size() << " Takte, " << song->issues.size() << " Stellen zu prüfen (siehe "
              << out << ".pruefen.txt)\n";
    return 0;
}
