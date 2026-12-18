#include "riffimport/Corpus.h"

#include <algorithm>
#include <cstddef>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

#include <nlohmann/json.hpp>

#include "riffcore/RiffText.h"
#include "riffcore/Time.h"

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace riff::import
{
std::string pathToUtf8 (const fs::path& p)
{
    const auto s = p.generic_u8string();
    return std::string (reinterpret_cast<const char*> (s.data()), s.size());
}

fs::path pathFromUtf8 (const std::string& s)
{
    return fs::path (std::u8string (reinterpret_cast<const char8_t*> (s.data()), s.size()));
}

std::string hashHex (const std::string& bytes)
{
    std::uint64_t h = 14695981039346656037ull;
    for (const char c : bytes)
    {
        h ^= static_cast<unsigned char> (c);
        h *= 1099511628211ull;
    }
    static const char* digits = "0123456789abcdef";
    std::string out (16, '0');
    for (int i = 15; i >= 0; --i)
    {
        out[static_cast<std::size_t> (i)] = digits[h & 15u];
        h >>= 4;
    }
    return out;
}

namespace
{
bool readFile (const fs::path& p, std::string& out)
{
    std::ifstream in (p, std::ios::binary);
    if (! in)
        return false;
    std::stringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return true;
}

bool writeFile (const fs::path& p, const std::string& text)
{
    std::ofstream out (p, std::ios::binary);
    out << text;
    return static_cast<bool> (out);
}

std::string lower (std::string s)
{
    for (auto& c : s)
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char> (c - 'A' + 'a');
    return s;
}
}

std::optional<Song> importPdfFile (const fs::path& pdfPath, std::string& error)
{
    std::string bytes;
    if (! readFile (pdfPath, bytes))
    {
        error = "Datei nicht lesbar: " + pathToUtf8 (pdfPath);
        return std::nullopt;
    }
    std::string pdfError;
    const auto doc = pdf::read (bytes, pdfError);
    if (! doc)
    {
        error = "Kein lesbares PDF: " + pdfError;
        return std::nullopt;
    }
    std::vector<Issue> fatal;
    auto song = readSongsterr (*doc, fatal);
    if (! song)
    {
        error = fatal.empty() ? std::string ("Keine Tabulatur gefunden") : fatal.front().message;
        return std::nullopt;
    }
    return song;
}

std::string pruefenReport (const Song& song)
{
    std::ostringstream report;
    report << "Titel: " << song.title << "\n";
    report << "Takte: " << song.riff.bars.size() << ", Anschläge: " << song.riff.events.size() << "\n\n";
    report << "Abschnitte:\n";
    for (const auto& s : song.sections)
        report << "  Takt " << s.firstBar << ": " << s.name << "\n";
    report << "\nZu prüfen (" << song.issues.size() << "):\n";
    for (const auto& i : song.issues)
    {
        report << "  ";
        if (i.bar > 0)
            report << "Takt " << i.bar;
        if (i.string > 0)
            report << ", Saite " << i.string;
        report << (i.bar > 0 || i.string > 0 ? ": " : "") << i.message << "\n";
    }
    return report.str();
}

bool writeSongFiles (const Song& song, const fs::path& rifftextPath, const fs::path& pruefenPath, std::string& error)
{
    if (! writeFile (rifftextPath, printRiffText (song.riff, false)))
    {
        error = "Nicht schreibbar: " + pathToUtf8 (rifftextPath);
        return false;
    }
    if (! writeFile (pruefenPath, pruefenReport (song)))
    {
        error = "Nicht schreibbar: " + pathToUtf8 (pruefenPath);
        return false;
    }
    return true;
}

namespace
{
/** A length in sixteenths, written as quarters where it divides ("3 Viertel", "7 Sechzehntel"). */
std::string lengthText (Tick t)
{
    if (t % kQuarter == 0)
        return std::to_string (t / kQuarter) + " Viertel";
    if (t % kEighth == 0)
        return std::to_string (t / kEighth) + " Achtel";
    if (t % kSixteenth == 0)
        return std::to_string (t / kSixteenth) + " Sechzehntel";
    return std::to_string (t) + " Ticks";
}
}

std::string teileReport (const Extraction& ex)
{
    std::ostringstream r;
    r << "Teile: " << ex.parts.size() << ", Familien: " << ex.families << ", Riff-Familien: " << countRiffFamilies (ex)
      << "\n";
    r << "Nur Teile der Art Riff zählen fürs Bandprofil. Was falsch eingeordnet ist, hier melden.\n\n";
    for (const auto& p : ex.parts)
    {
        int plays = 0;
        for (const auto& o : p.occurrences)
            plays += o.repeats;
        r << "Takt " << p.firstBar;
        if (p.barCount > 1)
            r << "-" << (p.firstBar + p.barCount - 1);
        r << ": " << partKindName (p.kind);
        if (p.family >= 0)
            r << ", Familie " << (p.family + 1);
        r << ", " << plays << "x gespielt";
        if (! p.barAligned)
            r << ", Zyklus " << lengthText (p.length) << " gegen die Taktstriche";
        if (! p.section.empty())
            r << " [" << p.section << "]";
        r << "\n";
        if (p.occurrences.size() > 1)
        {
            r << "    Stellen:";
            for (const auto& o : p.occurrences)
            {
                r << " T" << o.firstBar;
                if (o.repeats > 1)
                    r << " x" << o.repeats;
                if (o.transpose != 0)
                    r << " (" << (o.transpose > 0 ? "+" : "") << o.transpose << ")";
            }
            r << "\n";
        }
        for (const auto& why : p.reasons)
            r << "    " << why << "\n";
    }
    return r.str();
}

int countRiffFamilies (const Extraction& ex)
{
    std::set<int> fams;
    int once = 0;
    for (const auto& p : ex.parts)
        if (p.kind == PartKind::Riff)
        {
            if (p.family >= 0)
                fams.insert (p.family);
            else
                ++once;
        }
    return static_cast<int> (fams.size()) + once;
}

std::vector<std::pair<int, int>> fingerprint (const Riff& riff)
{
    std::vector<std::pair<int, int>> fp;
    int prev = -1;
    for (const auto& e : riff.events)
    {
        int low = -1;
        for (const auto& n : e.notes)
            if (n.midi >= 0 && (low < 0 || n.midi < low))
                low = n.midi;
        int interval = 0;
        if (low >= 0)
        {
            if (prev >= 0)
                interval = low - prev;
            prev = low;
        }
        fp.emplace_back (interval, static_cast<int> (e.duration));
    }
    return fp;
}

std::string normalisedTitle (const std::string& title)
{
    // Drop bracket groups first, then split into words; bytes >= 0x80 (UTF-8) count as letters.
    std::string flat;
    int depth = 0;
    for (const char c : title)
    {
        if (c == '(' || c == '[')
            ++depth;
        else if ((c == ')' || c == ']') && depth > 0)
            --depth;
        else if (depth == 0)
            flat += c;
    }
    std::string out, word;
    auto flush = [&] {
        if (word != "live")
            out += word;
        word.clear();
    };
    for (const char c : lower (flat))
    {
        const bool alnum = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || static_cast<unsigned char> (c) >= 0x80;
        if (alnum)
            word += c;
        else
            flush();
    }
    flush();
    return out;
}

namespace
{
json sectionsToJson (const std::vector<Section>& s)
{
    json a = json::array();
    for (const auto& x : s)
        a.push_back ({ { "takt", x.firstBar }, { "name", x.name } });
    return a;
}

std::vector<Section> sectionsFromJson (const json& a)
{
    std::vector<Section> out;
    if (! a.is_array())
        return out;
    for (const auto& x : a)
        if (x.is_object())
            out.push_back ({ x.value ("name", std::string()), x.value ("takt", 1) });
    return out;
}

json toJson (const CorpusSong& s)
{
    return { { "titel", s.titel }, { "genre", s.genre }, { "band", s.band }, { "quelle", s.quelle },
             { "qualitaet", s.qualitaet }, { "cover", s.cover }, { "spur", s.spur }, { "album", s.album },
             { "abschnitte", sectionsToJson (s.abschnitte) }, { "pdfHash", s.pdfHash }, { "importHash", s.importHash },
             { "bearbeitet", s.bearbeitet }, { "zuPruefen", s.zuPruefen }, { "takte", s.takte },
             { "anschlaege", s.anschlaege }, { "teile", s.teile }, { "riffFamilien", s.riffFamilien } };
}

/** Fills s from the meta file content; missing or mistyped keys keep their defaults. */
void fromJson (const json& j, CorpusSong& s)
{
    auto str = [&] (const char* key, std::string& dst) {
        if (j.contains (key) && j[key].is_string())
            dst = j[key].get<std::string>();
    };
    auto num = [&] (const char* key, int& dst) {
        if (j.contains (key) && j[key].is_number_integer())
            dst = j[key].get<int>();
    };
    auto flag = [&] (const char* key, bool& dst) {
        if (j.contains (key) && j[key].is_boolean())
            dst = j[key].get<bool>();
    };
    str ("titel", s.titel);
    str ("quelle", s.quelle);
    str ("qualitaet", s.qualitaet);
    flag ("cover", s.cover);
    str ("spur", s.spur);
    str ("album", s.album);
    if (j.contains ("abschnitte"))
        s.abschnitte = sectionsFromJson (j["abschnitte"]);
    str ("pdfHash", s.pdfHash);
    str ("importHash", s.importHash);
    flag ("bearbeitet", s.bearbeitet);
    num ("zuPruefen", s.zuPruefen);
    num ("takte", s.takte);
    num ("anschlaege", s.anschlaege);
    num ("teile", s.teile);
    num ("riffFamilien", s.riffFamilien);
}

std::vector<fs::path> sortedChildren (const fs::path& dir, bool directories)
{
    std::vector<fs::path> out;
    std::error_code ec;
    for (fs::directory_iterator it (dir, ec), end; ! ec && it != end; it.increment (ec))
    {
        std::error_code ec2;
        if (directories ? it->is_directory (ec2) : it->is_regular_file (ec2))
            out.push_back (it->path());
    }
    std::sort (out.begin(), out.end(), [] (const fs::path& a, const fs::path& b) { return pathToUtf8 (a) < pathToUtf8 (b); });
    return out;
}

struct Entry
{
    CorpusSong song;
    std::vector<std::pair<int, int>> print;
};

class Importer
{
public:
    explicit Importer (const fs::path& r) : root (r) {}

    CorpusResult run()
    {
        std::error_code ec;
        if (! fs::is_directory (root, ec))
        {
            result.rootMissing = true;
            result.errors.push_back ({ {}, "Korpus-Ordner fehlt: " + pathToUtf8 (root) });
            return result;
        }
        for (const auto& genreDir : sortedChildren (root, true))
            for (const auto& bandDir : sortedChildren (genreDir, true))
                importBand (pathToUtf8 (genreDir.filename()), pathToUtf8 (bandDir.filename()), bandDir);
        std::sort (result.songs.begin(), result.songs.end(), [] (const CorpusSong& a, const CorpusSong& b) { return a.path < b.path; });
        totals();
        writeIndex();
        return result;
    }

private:
    fs::path root;
    CorpusResult result;

    std::string relative (const fs::path& p) const
    {
        return pathToUtf8 (p.lexically_relative (root));
    }

    void warn (const std::string& path, const std::string& text) { result.warnings.push_back ({ path, text }); }
    void error (const std::string& path, const std::string& text) { result.errors.push_back ({ path, text }); }

    void importBand (const std::string& genre, const std::string& band, const fs::path& dir)
    {
        // Stems with a pdf and/or a rifftext, in sorted order.
        std::set<std::string> stems;
        for (const auto& f : sortedChildren (dir, false))
        {
            const auto ext = lower (pathToUtf8 (f.extension()));
            if (ext == ".pdf" || ext == ".rifftext")
                stems.insert (pathToUtf8 (f.stem()));
        }
        std::vector<Entry> entries;
        for (const auto& stem : stems)
            if (auto e = importSong (genre, band, dir, stem))
                entries.push_back (std::move (*e));

        // Duplicate groups inside the band: the first entry in path order stays, later ones point to it.
        std::map<std::vector<std::pair<int, int>>, std::string> byPrint;
        std::map<std::string, std::string> byTitle;
        for (auto& e : entries)
        {
            std::string first;
            if (! e.print.empty())
            {
                const auto it = byPrint.find (e.print);
                if (it != byPrint.end())
                    first = it->second;
                else
                    byPrint[e.print] = e.song.path;
            }
            const auto title = normalisedTitle (e.song.titel);
            if (! title.empty())
            {
                const auto it = byTitle.find (title);
                if (it != byTitle.end())
                {
                    if (first.empty())
                        first = it->second;
                }
                else
                    byTitle[title] = e.song.path;
            }
            e.song.duplikatVon = first;
            result.songs.push_back (e.song);
        }
    }

    std::optional<Entry> importSong (const std::string& genre, const std::string& band, const fs::path& dir, const std::string& stem)
    {
        const auto pdfPath = dir / pathFromUtf8 (stem + ".pdf");
        const auto textPath = dir / pathFromUtf8 (stem + ".rifftext");
        const auto metaPath = dir / pathFromUtf8 (stem + ".meta.json");
        const auto checkPath = dir / pathFromUtf8 (stem + ".pruefen.txt");
        const auto partsPath = dir / pathFromUtf8 (stem + ".teile.txt");
        std::error_code ec;
        const bool hasPdf = fs::is_regular_file (pdfPath, ec);
        const bool hasText = fs::is_regular_file (textPath, ec);
        const std::string rel = relative (hasText ? textPath : pdfPath);

        Entry entry;
        CorpusSong& s = entry.song;
        s.path = relative (textPath);
        s.genre = genre;
        s.band = band;
        s.titel = stem;
        s.quelle = hasPdf ? "songsterr-pdf" : "rifftext";

        // Meta file: defaults when missing; invalid JSON is reported and never overwritten.
        json oldMeta = json::object();
        bool hasMeta = false;
        std::string metaBytes;
        if (fs::is_regular_file (metaPath, ec) && readFile (metaPath, metaBytes))
        {
            const auto parsed = json::parse (metaBytes, nullptr, false);
            if (parsed.is_discarded() || ! parsed.is_object())
            {
                error (relative (metaPath), "Meta-Datei ist kein gültiges JSON, Song übersprungen");
                return std::nullopt;
            }
            oldMeta = parsed;
            hasMeta = true;
            fromJson (parsed, s);
        }
        s.genre = genre;
        s.band = band;
        if (! hasPdf)
            s.quelle = "rifftext";

        std::string text;
        if (hasPdf)
        {
            std::string bytes;
            if (! readFile (pdfPath, bytes))
            {
                error (rel, "PDF nicht lesbar");
                return std::nullopt;
            }
            const auto newPdfHash = hashHex (bytes);
            std::string existing;
            const bool haveText = hasText && readFile (textPath, existing);
            const bool edited = haveText && (! hasMeta || s.importHash.empty() || hashHex (existing) != s.importHash);
            if (edited)
            {
                s.bearbeitet = true;
                if (s.pdfHash != newPdfHash && ! s.pdfHash.empty())
                    warn (rel, "PDF neuer als deine Korrektur");
                s.pdfHash = newPdfHash;
                text = existing;
            }
            else if (haveText && s.pdfHash == newPdfHash)
            {
                s.bearbeitet = false;
                text = existing;    // nothing changed, no need to decode the PDF again
            }
            else
            {
                std::string err;
                const auto song = importPdfFile (pdfPath, err);
                if (! song)
                {
                    error (rel, err);
                    return std::nullopt;
                }
                if (! writeSongFiles (*song, textPath, checkPath, err))
                {
                    error (rel, err);
                    return std::nullopt;
                }
                text = printRiffText (song->riff, false);
                s.pdfHash = newPdfHash;
                s.importHash = hashHex (text);
                s.bearbeitet = false;
                s.abschnitte = song->sections;
                s.zuPruefen = static_cast<int> (song->issues.size());
                if (! hasMeta || s.titel.empty() || s.titel == stem)
                    s.titel = song->title.empty() ? stem : song->title;
            }
        }
        else if (! readFile (textPath, text))
        {
            error (rel, "Rifftext nicht lesbar");
            return std::nullopt;
        }

        std::vector<RiffTextError> errs;
        const auto riff = parseRiffText (text, errs);
        if (riff)
        {
            s.takte = static_cast<int> (riff->bars.size());
            s.anschlaege = static_cast<int> (riff->events.size());
            entry.print = fingerprint (*riff);

            // Riff extraction: the review list beside the song, counts into the meta file. A lead track is
            // listed too, but none of its parts count for the band profile.
            const auto ex = extractParts (*riff, s.abschnitte);
            s.teile = static_cast<int> (ex.parts.size());
            s.riffFamilien = s.spur == "lead" ? 0 : countRiffFamilies (ex);
            const auto report = teileReport (ex);
            std::string oldReport;
            if (! (readFile (partsPath, oldReport) && oldReport == report))
                if (! writeFile (partsPath, report))
                    error (relative (partsPath), "Teile-Liste nicht schreibbar");
        }
        else
        {
            warn (rel, "Rifftext nicht lesbar" + (errs.empty() ? std::string() : ": Zeile " + std::to_string (errs.front().line) + " " + errs.front().message));
            if (! hasPdf)
                s.zuPruefen = 1;
        }

        // Merge into the old object so that unknown keys survive, then write only on change.
        json meta = oldMeta;
        const json fresh = toJson (s);
        for (const auto& [k, v] : fresh.items())
            meta[k] = v;
        if (! hasMeta || meta != oldMeta)
            if (! writeFile (metaPath, meta.dump (2) + "\n"))
                error (relative (metaPath), "Meta-Datei nicht schreibbar");
        return entry;
    }

    void totals()
    {
        std::map<std::pair<std::string, std::string>, CorpusBand> bands;
        for (const auto& s : result.songs)
        {
            auto& b = bands[{ s.genre, s.band }];
            b.genre = s.genre;
            b.band = s.band;
            ++b.songs;
            b.takte += s.takte;
            b.zuPruefen += s.zuPruefen;
            b.bearbeitet += s.bearbeitet ? 1 : 0;
            b.duplikate += s.duplikatVon.empty() ? 0 : 1;
            if (s.duplikatVon.empty())
                b.riffFamilien += s.riffFamilien;
        }
        for (const auto& w : result.warnings)
        {
            const auto a = w.path.find ('/');
            const auto b = a == std::string::npos ? a : w.path.find ('/', a + 1);
            if (b != std::string::npos)
            {
                const auto it = bands.find ({ w.path.substr (0, a), w.path.substr (a + 1, b - a - 1) });
                if (it != bands.end())
                    ++it->second.warnungen;
            }
        }
        for (auto& [k, b] : bands)
            result.baender.push_back (b);
    }

    void writeIndex()
    {
        json songs = json::array();
        for (const auto& s : result.songs)
        {
            json j = toJson (s);
            j["pfad"] = s.path;
            j["duplikatVon"] = s.duplikatVon;
            songs.push_back (j);
        }
        json bands = json::array();
        for (const auto& b : result.baender)
            bands.push_back ({ { "genre", b.genre }, { "band", b.band }, { "songs", b.songs }, { "takte", b.takte },
                               { "zuPruefen", b.zuPruefen }, { "bearbeitet", b.bearbeitet }, { "duplikate", b.duplikate },
                               { "riffFamilien", b.riffFamilien } });
        const json index = { { "songs", songs }, { "baender", bands } };
        if (! writeFile (root / "index.json", index.dump (2) + "\n"))
            error ("index.json", "Index nicht schreibbar");
    }
};
}

CorpusResult importCorpus (const fs::path& root)
{
    return Importer (root).run();
}
}
