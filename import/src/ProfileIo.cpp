#include "riffimport/ProfileIo.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <stdexcept>

#include <nlohmann/json.hpp>

#include "riffimport/Corpus.h"

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace riff::style
{
namespace
{
// ---- writing ----

json distToJson (const Distribution& d)
{
    json counts = json::object();
    for (const auto& [k, v] : d.counts)
        counts[k] = v;
    json sources = json::object();
    for (const auto& [k, m] : d.sources)
    {
        json arr = json::array();
        for (const auto& [song, w] : m)
            arr.push_back (json::array ({ song, w }));
        sources[k] = std::move (arr);
    }
    return { { "counts", counts }, { "sources", sources } };
}

json groupsToJson (const Groups& g)
{
    json o = json::object();
    for (const auto& [name, d] : g)
        o[name] = distToJson (d);
    return o;
}

json settingsToJson (const ProfileSettings& s)
{
    return { { "shrinkK", s.shrinkK }, { "albumCap", s.albumCap }, { "gestureMin", s.gestureMin },
             { "gestureMax", s.gestureMax }, { "contrastPrior", s.contrastPrior }, { "markerZ", s.markerZ },
             { "bootstrapRounds", s.bootstrapRounds }, { "seed", s.seed } };
}

json bandToJson (const BandProfile& b)
{
    json songs = json::array();
    for (const auto& s : b.songs)
        songs.push_back ({ { "path", s.path }, { "titel", s.titel }, { "album", s.album },
                           { "qualitaet", s.qualitaet }, { "weight", s.weight }, { "riffs", s.riffs } });
    json riffs = json::array();
    for (const auto& r : b.riffs)
        riffs.push_back ({ { "song", r.song }, { "firstBar", r.firstBar }, { "barCount", r.barCount },
                           { "section", r.section }, { "plays", r.plays }, { "type", r.type },
                           { "vector", r.vector }, { "rifftext", r.rifftext } });
    json markers = json::array();
    for (const auto& m : b.markers)
        markers.push_back ({ { "group", m.group }, { "key", m.key }, { "z", m.z }, { "bandShare", m.bandShare },
                             { "genreShare", m.genreShare }, { "songs", m.songs }, { "text", m.text } });
    json gestures = json::array();
    for (const auto& g : b.gestures)
        gestures.push_back ({ { "key", g.key }, { "text", g.text }, { "length", g.length }, { "count", g.count },
                              { "songs", g.songs }, { "weight", g.weight } });
    json types = json::array();
    for (const auto& t : b.types)
        types.push_back ({ { "name", t.name }, { "medoid", t.medoid }, { "riffs", t.riffs },
                           { "silhouette", t.silhouette }, { "templateOnly", t.templateOnly } });
    json sat = json::array();
    for (const auto& p : b.saturation)
        sat.push_back ({ { "songs", p.songs }, { "divergence", p.divergence }, { "newGestures", p.newGestures } });
    json bw = json::object();
    for (const auto& [k, v] : b.bandWeight)
        bw[k] = v;
    return { { "genre", b.genre }, { "band", b.band }, { "songs", songs }, { "riffs", riffs },
             { "raw", groupsToJson (b.raw) }, { "smoothed", groupsToJson (b.smoothed) }, { "bandWeight", bw },
             { "unknown", b.unknown }, { "markers", markers }, { "gestures", gestures }, { "types", types },
             { "typeStability", b.typeStability },
             { "axes", { { "hell", b.axes.hell }, { "energie", b.axes.energie },
                         { "verschachtelt", b.axes.verschachtelt }, { "schwer", b.axes.schwer } } },
             { "saturation", sat }, { "notes", b.notes } };
}

// ---- reading ----

[[noreturn]] void fail (const std::string& where, const char* what)
{
    throw std::runtime_error ("Profil fehlerhaft bei \"" + where + "\": " + what);
}

const json* member (const json& o, const char* key, const std::string& where)
{
    if (! o.is_object())
        fail (where, "Objekt erwartet");
    const auto it = o.find (key);
    return it == o.end() ? nullptr : &*it;
}

void read (const json& o, const char* key, const std::string& where, std::string& out)
{
    if (const auto* v = member (o, key, where))
    {
        if (! v->is_string())
            fail (where + "." + key, "Text erwartet");
        out = v->get<std::string>();
    }
}

void read (const json& o, const char* key, const std::string& where, double& out)
{
    if (const auto* v = member (o, key, where))
    {
        if (! v->is_number())
            fail (where + "." + key, "Zahl erwartet");
        out = v->get<double>();
    }
}

void read (const json& o, const char* key, const std::string& where, int& out)
{
    if (const auto* v = member (o, key, where))
    {
        if (! v->is_number_integer())
            fail (where + "." + key, "ganze Zahl erwartet");
        out = v->get<int>();
    }
}

void read (const json& o, const char* key, const std::string& where, std::uint64_t& out)
{
    if (const auto* v = member (o, key, where))
    {
        if (! v->is_number_unsigned() && ! (v->is_number_integer() && v->get<long long>() >= 0))
            fail (where + "." + key, "nicht negative ganze Zahl erwartet");
        out = v->get<std::uint64_t>();
    }
}

void read (const json& o, const char* key, const std::string& where, bool& out)
{
    if (const auto* v = member (o, key, where))
    {
        if (! v->is_boolean())
            fail (where + "." + key, "Wahrheitswert erwartet");
        out = v->get<bool>();
    }
}

void read (const json& o, const char* key, const std::string& where, std::vector<std::string>& out)
{
    if (const auto* v = member (o, key, where))
    {
        if (! v->is_array())
            fail (where + "." + key, "Liste erwartet");
        out.clear();
        for (const auto& e : *v)
        {
            if (! e.is_string())
                fail (where + "." + key, "Text erwartet");
            out.push_back (e.get<std::string>());
        }
    }
}

void read (const json& o, const char* key, const std::string& where, std::vector<int>& out)
{
    if (const auto* v = member (o, key, where))
    {
        if (! v->is_array())
            fail (where + "." + key, "Liste erwartet");
        out.clear();
        for (const auto& e : *v)
        {
            if (! e.is_number_integer())
                fail (where + "." + key, "ganze Zahl erwartet");
            out.push_back (e.get<int>());
        }
    }
}

void read (const json& o, const char* key, const std::string& where, std::vector<double>& out)
{
    if (const auto* v = member (o, key, where))
    {
        if (! v->is_array())
            fail (where + "." + key, "Liste erwartet");
        out.clear();
        for (const auto& e : *v)
        {
            if (! e.is_number())
                fail (where + "." + key, "Zahl erwartet");
            out.push_back (e.get<double>());
        }
    }
}

void read (const json& o, const char* key, const std::string& where, std::map<std::string, double>& out)
{
    if (const auto* v = member (o, key, where))
    {
        if (! v->is_object())
            fail (where + "." + key, "Objekt erwartet");
        out.clear();
        for (const auto& [k, e] : v->items())
        {
            if (! e.is_number())
                fail (where + "." + key + "." + k, "Zahl erwartet");
            out[k] = e.get<double>();
        }
    }
}

template <typename T, typename Fn>
void readList (const json& o, const char* key, const std::string& where, std::vector<T>& out, Fn fn)
{
    const auto* v = member (o, key, where);
    if (v == nullptr)
        return;
    if (! v->is_array())
        fail (where + "." + key, "Liste erwartet");
    out.clear();
    int i = 0;
    for (const auto& e : *v)
    {
        T item {};
        fn (e, where + "." + key + "[" + std::to_string (i++) + "]", item);
        out.push_back (std::move (item));
    }
}

void readDist (const json& o, const std::string& where, Distribution& d)
{
    read (o, "counts", where, d.counts);
    if (const auto* v = member (o, "sources", where))
    {
        if (! v->is_object())
            fail (where + ".sources", "Objekt erwartet");
        d.sources.clear();
        for (const auto& [k, arr] : v->items())
        {
            if (! arr.is_array())
                fail (where + ".sources." + k, "Liste erwartet");
            auto& m = d.sources[k];
            for (const auto& pr : arr)
            {
                if (! pr.is_array() || pr.size() != 2 || ! pr[0].is_number_integer() || ! pr[1].is_number())
                    fail (where + ".sources." + k, "Paar [Song, Gewicht] erwartet");
                m[pr[0].get<int>()] = pr[1].get<double>();
            }
        }
    }
}

void readGroups (const json& o, const char* key, const std::string& where, Groups& g)
{
    const auto* v = member (o, key, where);
    if (v == nullptr)
        return;
    if (! v->is_object())
        fail (where + "." + key, "Objekt erwartet");
    g.clear();
    for (const auto& [name, d] : v->items())
        readDist (d, where + "." + key + "." + name, g[name]);
}

void readBand (const json& o, const std::string& w, BandProfile& b)
{
    read (o, "genre", w, b.genre);
    read (o, "band", w, b.band);
    readList (o, "songs", w, b.songs, [] (const json& e, const std::string& p, ProfileSong& s) {
        read (e, "path", p, s.path);
        read (e, "titel", p, s.titel);
        read (e, "album", p, s.album);
        read (e, "qualitaet", p, s.qualitaet);
        read (e, "weight", p, s.weight);
        read (e, "riffs", p, s.riffs);
    });
    readList (o, "riffs", w, b.riffs, [] (const json& e, const std::string& p, ProfileRiff& r) {
        read (e, "song", p, r.song);
        read (e, "firstBar", p, r.firstBar);
        read (e, "barCount", p, r.barCount);
        read (e, "section", p, r.section);
        read (e, "plays", p, r.plays);
        read (e, "type", p, r.type);
        read (e, "vector", p, r.vector);
        read (e, "rifftext", p, r.rifftext);
    });
    readGroups (o, "raw", w, b.raw);
    readGroups (o, "smoothed", w, b.smoothed);
    read (o, "bandWeight", w, b.bandWeight);
    read (o, "unknown", w, b.unknown);
    readList (o, "markers", w, b.markers, [] (const json& e, const std::string& p, Marker& m) {
        read (e, "group", p, m.group);
        read (e, "key", p, m.key);
        read (e, "z", p, m.z);
        read (e, "bandShare", p, m.bandShare);
        read (e, "genreShare", p, m.genreShare);
        read (e, "songs", p, m.songs);
        read (e, "text", p, m.text);
    });
    readList (o, "gestures", w, b.gestures, [] (const json& e, const std::string& p, Gesture& g) {
        read (e, "key", p, g.key);
        read (e, "text", p, g.text);
        read (e, "length", p, g.length);
        read (e, "count", p, g.count);
        read (e, "songs", p, g.songs);
        read (e, "weight", p, g.weight);
    });
    readList (o, "types", w, b.types, [] (const json& e, const std::string& p, RiffType& t) {
        read (e, "name", p, t.name);
        read (e, "medoid", p, t.medoid);
        read (e, "riffs", p, t.riffs);
        read (e, "silhouette", p, t.silhouette);
        read (e, "templateOnly", p, t.templateOnly);
    });
    read (o, "typeStability", w, b.typeStability);
    if (const auto* a = member (o, "axes", w))
    {
        read (*a, "hell", w + ".axes", b.axes.hell);
        read (*a, "energie", w + ".axes", b.axes.energie);
        read (*a, "verschachtelt", w + ".axes", b.axes.verschachtelt);
        read (*a, "schwer", w + ".axes", b.axes.schwer);
    }
    readList (o, "saturation", w, b.saturation, [] (const json& e, const std::string& p, SaturationPoint& s) {
        read (e, "songs", p, s.songs);
        read (e, "divergence", p, s.divergence);
        read (e, "newGestures", p, s.newGestures);
    });
    read (o, "notes", w, b.notes);
}

// ---- report ----

std::string fixed (double v, int digits)
{
    char buf[64];
    std::snprintf (buf, sizeof buf, "%.*f", digits, v);
    return buf;
}

std::string percent (double share)
{
    return fixed (share * 100.0, 1) + " %";
}

std::string songName (const BandProfile& b, int i)
{
    if (i < 0 || i >= static_cast<int> (b.songs.size()))
        return "?";
    const auto& s = b.songs[static_cast<std::size_t> (i)];
    return s.titel.empty() ? s.path : s.titel;
}

std::string songList (const BandProfile& b, const std::vector<int>& idx)
{
    if (idx.empty())
        return "keine";
    std::string out;
    for (const int i : idx)
        out += (out.empty() ? "" : ", ") + songName (b, i);
    return out;
}

std::string axis (double v)
{
    return v < 0 ? "unbekannt" : fixed (v, 2);
}

// Underline by code points, not bytes: titles contain umlauts.
std::string underline (const std::string& title)
{
    std::size_t n = 0;
    for (const char c : title)
        if ((static_cast<unsigned char> (c) & 0xC0) != 0x80)
            ++n;
    return std::string (n, '-');
}

void heading (std::string& out, const std::string& title)
{
    out += "\n" + title + "\n" + underline (title) + "\n";
}

std::string safeName (std::string s)
{
    for (auto& c : s)
        if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|')
            c = '_';
    if (s.empty() || s == "." || s == "..")
        s = "_";
    return s;
}
}

std::string profileToJson (const StyleProfile& p)
{
    json genres = json::array();
    for (const auto& g : p.genres)
    {
        json bands = json::array();
        for (const auto& b : g.bands)
            bands.push_back (bandToJson (b));
        genres.push_back ({ { "genre", g.genre }, { "pooled", groupsToJson (g.pooled) }, { "bands", bands },
                            { "separability", g.separability }, { "chance", g.chance } });
    }
    const json root = { { "version", p.version }, { "hash", p.hash }, { "settings", settingsToJson (p.settings) },
                        { "featureNames", p.featureNames }, { "genres", genres }, { "warnings", p.warnings } };
    return root.dump (2);
}

std::optional<StyleProfile> profileFromJson (const std::string& text, std::string& error)
{
    try
    {
        const json root = json::parse (text);
        StyleProfile p;
        const StyleProfile current;
        int version = current.version;
        read (root, "version", "version", version);
        if (version > current.version)
        {
            error = "Profil stammt aus neuerer Programmversion";
            return std::nullopt;
        }
        p.version = version;
        read (root, "hash", "hash", p.hash);
        if (const auto* s = member (root, "settings", "settings"))
        {
            read (*s, "shrinkK", "settings", p.settings.shrinkK);
            read (*s, "albumCap", "settings", p.settings.albumCap);
            read (*s, "gestureMin", "settings", p.settings.gestureMin);
            read (*s, "gestureMax", "settings", p.settings.gestureMax);
            read (*s, "contrastPrior", "settings", p.settings.contrastPrior);
            read (*s, "markerZ", "settings", p.settings.markerZ);
            read (*s, "bootstrapRounds", "settings", p.settings.bootstrapRounds);
            read (*s, "seed", "settings", p.settings.seed);
        }
        read (root, "featureNames", "featureNames", p.featureNames);
        readList (root, "genres", "genres", p.genres, [] (const json& e, const std::string& w, GenreProfile& g) {
            read (e, "genre", w, g.genre);
            readGroups (e, "pooled", w, g.pooled);
            readList (e, "bands", w, g.bands, readBand);
            read (e, "separability", w, g.separability);
            read (e, "chance", w, g.chance);
        });
        read (root, "warnings", "warnings", p.warnings);
        return p;
    }
    catch (const std::runtime_error& e)
    {
        error = e.what();
    }
    catch (const json::exception& e)
    {
        error = std::string ("Profil ist kein gültiges JSON: ") + e.what();
    }
    return std::nullopt;
}

std::string bandReport (const StyleProfile& profile, const GenreProfile& genre, const BandProfile& band)
{
    std::string out;
    out += "Profil: " + band.band + "\n";
    out += "Genre: " + genre.genre + "\n";
    out += "Band: " + band.band + "\n";
    out += "Profil-Hash: " + (profile.hash.empty() ? std::string ("unbekannt") : profile.hash) + "\n";
    out += "Songs: " + std::to_string (band.songs.size()) + "\n";

    heading (out, "Songs");
    if (band.songs.empty())
        out += "keine\n";
    for (const auto& s : band.songs)
        out += "- " + (s.titel.empty() ? s.path : s.titel) + (s.album.empty() ? "" : " (" + s.album + ")")
               + ", Gewicht " + fixed (s.weight, 2) + ", " + std::to_string (s.riffs) + " Riffs\n";

    heading (out, "Riff-Arten");
    if (band.types.empty())
        out += "keine\n";
    else
        out += "Stabilität der Einteilung: " + fixed (band.typeStability, 2) + "\n";
    for (const auto& t : band.types)
    {
        out += "- " + t.name + ": " + std::to_string (t.riffs.size()) + " Riffs";
        if (t.medoid >= 0 && t.medoid < static_cast<int> (band.riffs.size()))
        {
            const auto& r = band.riffs[static_cast<std::size_t> (t.medoid)];
            out += ", Vorbild " + songName (band, r.song) + " Takt " + std::to_string (r.firstBar);
        }
        if (t.templateOnly)
            out += ", nur Vorlage";
        out += "\n";
    }

    heading (out, "Kennzeichen gegenüber " + genre.genre);
    if (band.markers.empty())
        out += "keine\n";
    for (const auto& m : band.markers)
        out += "- " + m.text + " (z " + fixed (m.z, 1) + ", Band " + percent (m.bandShare) + " gegen Genre "
               + percent (m.genreShare) + "; Songs: " + songList (band, m.songs) + ")\n";

    heading (out, "Gesten");
    if (band.gestures.empty())
        out += "keine\n";
    std::vector<const Gesture*> gs;
    for (const auto& g : band.gestures)
        gs.push_back (&g);
    std::stable_sort (gs.begin(), gs.end(), [] (const Gesture* a, const Gesture* b) { return a->weight > b->weight; });
    if (gs.size() > 20)
        gs.resize (20);
    for (const auto* g : gs)
        out += "- " + g->text + ": " + std::to_string (g->count) + "x, Songs: " + songList (band, g->songs) + "\n";

    heading (out, "Achsen");
    out += "hell: " + axis (band.axes.hell) + "\n";
    out += "energie: " + axis (band.axes.energie) + "\n";
    out += "verschachtelt: " + axis (band.axes.verschachtelt) + "\n";
    out += "schwer: " + axis (band.axes.schwer) + "\n";

    heading (out, "Sättigung");
    if (band.saturation.empty())
        out += "keine\n";
    for (const auto& s : band.saturation)
        out += "- " + std::to_string (s.songs) + " Songs: Abweichung " + fixed (s.divergence, 3) + ", "
               + std::to_string (s.newGestures) + " neue Gesten\n";

    heading (out, "Unbekannt (steht nicht in den Tabs)");
    if (band.unknown.empty())
        out += "keine\n";
    for (const auto& u : band.unknown)
        out += "- " + u + "\n";

    heading (out, "Hinweise");
    if (band.notes.empty())
        out += "keine\n";
    for (const auto& n : band.notes)
        out += "- " + n + "\n";
    return out;
}

bool writeProfile (const StyleProfile& profile, const fs::path& outDir, std::string& error)
{
    using riff::import::pathFromUtf8;
    const auto writeText = [&error] (const fs::path& file, const std::string& text) {
        std::ofstream f (file, std::ios::binary | std::ios::trunc);
        f.write (text.data(), static_cast<std::streamsize> (text.size()));
        f.flush();
        if (! f)
        {
            error = "Datei lässt sich nicht schreiben: " + riff::import::pathToUtf8 (file);
            return false;
        }
        return true;
    };
    try
    {
        std::error_code ec;
        fs::create_directories (outDir, ec);
        if (ec)
        {
            error = "Ordner lässt sich nicht anlegen: " + riff::import::pathToUtf8 (outDir);
            return false;
        }
        if (! writeText (outDir / pathFromUtf8 ("profil.json"), profileToJson (profile)))
            return false;
        for (const auto& g : profile.genres)
        {
            const auto dir = outDir / pathFromUtf8 (safeName (g.genre));
            fs::create_directories (dir, ec);
            if (ec)
            {
                error = "Ordner lässt sich nicht anlegen: " + riff::import::pathToUtf8 (dir);
                return false;
            }
            for (const auto& b : g.bands)
                if (! writeText (dir / pathFromUtf8 (safeName (b.band) + ".txt"), bandReport (profile, g, b)))
                    return false;
        }
    }
    catch (const fs::filesystem_error& e)
    {
        error = std::string ("Dateifehler: ") + e.what();
        return false;
    }
    return true;
}
}
