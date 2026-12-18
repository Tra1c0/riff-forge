#include "state/ListeningTest.h"

#include <algorithm>
#include <fstream>
#include <sstream>

#include "riffcore/Json.h"
#include "riffcore/Rng.h"
#include "riffcore/RiffText.h"

namespace riffapp::hoertest
{
namespace
{
constexpr std::uint32_t kStreamOrder = 9000, kStreamReal = 9100;

const char* const kNames[kCriteria] = { "Stiltreue", "Groove", "Spielbarkeit", "Eigenständigkeit" };
const char* const kKeys[kCriteria] = { "style", "groove", "playability", "originality" };

template <class T>
void shuffle (std::vector<T>& v, riff::Rng& rng)
{
    for (std::size_t i = v.size(); i > 1; --i)
        std::swap (v[i - 1], v[rng.below ((std::uint32_t) i)]);
}

std::string number (double v, int places)
{
    std::ostringstream o;
    o.imbue (std::locale::classic());
    o.setf (std::ios::fixed);
    o.precision (places);
    o << v;
    auto s = o.str();
    std::replace (s.begin(), s.end(), '.', ',');
    return s;
}

std::string percent (double share) { return share < 0 ? "–" : number (share * 100.0, 0) + " %"; }
std::string mean (double m) { return m < 0 ? "–" : number (m, 2); }

std::string pad (std::string s, std::size_t width)
{
    // Counts code points, not bytes, so umlauts do not shift the columns.
    std::size_t n = 0;
    for (const auto c : s)
        if ((static_cast<unsigned char> (c) & 0xC0) != 0x80)
            ++n;
    if (n < width)
        s.append (width - n, ' ');
    return s;
}

Group compute (const Test& t, const std::string& band)
{
    Group g;
    g.band = band;
    std::array<std::array<double, kCriteria>, 2> sum {};
    std::array<std::array<int, kCriteria>, 2> n {};
    for (std::size_t i = 0; i < t.size(); ++i)
    {
        const auto& tr = t.trial (i);
        if (! band.empty() && tr.band != band)
            continue;
        const auto s = (std::size_t) tr.source;
        const auto& r = t.ratings (i);
        ++g.trials[s];
        for (int c = 0; c < kCriteria; ++c)
            if (r.score[(std::size_t) c] > 0)
            {
                sum[s][(std::size_t) c] += r.score[(std::size_t) c];
                ++n[s][(std::size_t) c];
            }
        if (r.wouldPlay >= 0)
        {
            ++g.playAnswers[s];
            g.playYes[s] += r.wouldPlay;
        }
        if (! r.guess.empty())
        {
            ++g.guessAnswers[s];
            g.guessRight[s] += r.guess == tr.band ? 1 : 0;
        }
    }
    for (std::size_t s = 0; s < 2; ++s)
    {
        for (std::size_t c = 0; c < kCriteria; ++c)
            g.mean[s][c] = n[s][c] > 0 ? sum[s][c] / n[s][c] : -1.0;
        g.playShare[s] = g.playAnswers[s] > 0 ? (double) g.playYes[s] / g.playAnswers[s] : -1.0;
    }
    return g;
}

void writeGroup (std::ostringstream& o, const Group& g, bool withGuess, double chance)
{
    constexpr std::size_t kLabel = 20, kColumn = 18;
    o << "  " << pad ("", kLabel) << pad ("echt", kColumn) << "erzeugt\n";
    o << "  " << pad ("Riffe", kLabel) << pad (std::to_string (g.trials[0]), kColumn) << g.trials[1] << "\n";
    for (std::size_t c = 0; c < kCriteria; ++c)
        o << "  " << pad (kNames[c], kLabel) << pad (mean (g.mean[0][c]), kColumn) << mean (g.mean[1][c]) << "\n";
    o << "  " << pad ("Würde ich spielen", kLabel) << pad (percent (g.playShare[0]), kColumn) << percent (g.playShare[1]) << "\n";
    if (withGuess)
    {
        const auto share = [&] (std::size_t s)
        {
            return g.guessAnswers[s] > 0 ? percent ((double) g.guessRight[s] / g.guessAnswers[s]) + " (" + std::to_string (g.guessRight[s]) + " von "
                                                + std::to_string (g.guessAnswers[s]) + ")"
                                         : std::string ("–");
        };
        o << "  " << pad ("Band erraten", kLabel) << pad (share (0), kColumn) << pad (share (1), kColumn) << "Zufall: " << percent (chance) << "\n";
    }
}
}

const char* criterionName (int c) { return c >= 0 && c < kCriteria ? kNames[c] : ""; }

bool Ratings::complete (bool asksBand) const
{
    for (const auto s : score)
        if (s == 0)
            return false;
    return wouldPlay >= 0 && (! asksBand || ! guess.empty());
}

Built buildTrials (const riff::style::StyleProfile& profile, const Setup& setup, const Generator& generate)
{
    Built out;
    const riff::style::GenreProfile* genre = nullptr;
    for (const auto& g : profile.genres)
        if (g.genre == setup.genre)
            genre = &g;
    if (genre == nullptr || setup.perBand < 1)
    {
        out.notes.push_back ("Das Genre ist nicht im Profil oder die Anzahl ist null.");
        return out;
    }

    std::uint32_t bandIndex = 0;
    for (const auto& name : setup.bands)
    {
        const auto* band = static_cast<const riff::style::BandProfile*> (nullptr);
        for (const auto& b : genre->bands)
            if (b.band == name)
                band = &b;
        ++bandIndex;
        if (band == nullptr)
            continue;

        // Real riffs: short ones only, in an order drawn from the seed.
        std::vector<std::size_t> eligible;
        for (std::size_t i = 0; i < band->riffs.size(); ++i)
            if (band->riffs[i].barCount >= 1 && band->riffs[i].barCount <= 4 && ! band->riffs[i].rifftext.empty())
                eligible.push_back (i);
        auto rng = riff::Rng (setup.seed, kStreamReal + bandIndex);
        shuffle (eligible, rng);
        std::vector<Trial> real;
        for (const auto i : eligible)
        {
            if ((int) real.size() >= setup.perBand)
                break;
            const auto& pr = band->riffs[i];
            std::vector<riff::RiffTextError> errors;
            auto parsed = riff::parseRiffText (pr.rifftext, errors);
            if (! parsed || ! errors.empty() || parsed->bars.empty())
            {
                ++out.unreadableReal;
                continue;
            }
            Trial t;
            t.source = Source::Real;
            t.band = band->band;
            if (pr.song >= 0 && pr.song < (int) band->songs.size())
                t.song = band->songs[(std::size_t) pr.song].titel;
            t.firstBar = pr.firstBar;
            t.barCount = pr.barCount;
            t.riff = std::move (*parsed);
            t.riff.drums.clear();
            real.push_back (std::move (t));
        }

        std::vector<Trial> made;
        for (int i = 0; i < setup.perBand; ++i)
        {
            riff::style::StyleRequest q;
            q.genre = setup.genre;
            q.band = band->band;
            q.signature = setup.signature;
            q.distance = setup.distance;
            // Each band gets its own seed range, so two bands are not drawn with the same random choices.
            q.seed = setup.seed + 1000u * (std::uint64_t) (bandIndex - 1) + (std::uint64_t) i;
            const auto result = generate ? generate (profile, q) : riff::style::StyleResult {};
            if (! result.ok || result.best.riff.bars.empty())
            {
                ++out.failedRequests;
                continue;
            }
            Trial t;
            t.source = Source::Generated;
            t.band = band->band;
            t.riff = result.best.riff;
            t.riff.drums.clear();
            made.push_back (std::move (t));
        }

        const auto n = std::min (real.size(), made.size());
        if (n < (std::size_t) setup.perBand)
            out.notes.push_back (band->band + ": nur " + std::to_string (n) + " statt " + std::to_string (setup.perBand) + " Paare (echt "
                                 + std::to_string (real.size()) + ", erzeugt " + std::to_string (made.size()) + ").");
        if (n == 0)
            continue;
        out.bands.push_back (band->band);
        for (std::size_t i = 0; i < n; ++i)
        {
            out.trials.push_back (std::move (real[i]));
            out.trials.push_back (std::move (made[i]));
        }
    }

    auto order = riff::Rng (setup.seed, kStreamOrder);
    shuffle (out.trials, order);
    return out;
}

Test::Test (Built b, Setup s, std::string hash)
    : built_ (std::move (b)), setup_ (std::move (s)), profileHash_ (std::move (hash)), ratings_ (built_.trials.size())
{
}

std::string Test::label (std::size_t i) const { return "Riff " + std::to_string (i + 1) + " von " + std::to_string (size()); }

int Test::incomplete() const
{
    int n = 0;
    for (const auto& r : ratings_)
        n += r.complete (asksBand()) ? 0 : 1;
    return n;
}

Summary Test::summarize() const
{
    Summary s;
    s.overall = compute (*this, {});
    for (const auto& b : built_.bands)
        s.bands.push_back (compute (*this, b));
    s.chance = asksBand() ? 1.0 / (double) built_.bands.size() : -1.0;
    return s;
}

std::string Test::summaryText() const
{
    const auto s = summarize();
    std::ostringstream o;
    o << "Blinder Hörtest – Auswertung\n\n";
    o << "Riffe: " << size() << " (" << s.overall.trials[0] << " echt, " << s.overall.trials[1] << " erzeugt). Nicht erzeugte Anfragen: "
      << built_.failedRequests << ".\n";
    o << "Genre: " << setup_.genre << ", Signatur-Stärke " << number (setup_.signature, 2) << ", Abstand " << number (setup_.distance, 2) << ".\n";
    for (const auto& n : built_.notes)
        o << n << "\n";
    if (incomplete() > 0)
        o << incomplete() << " Riffe sind nicht vollständig bewertet; sie zählen nur mit den gegebenen Antworten.\n";
    o << "Die Kriterien sind Mittelwerte von 1 (gar nicht) bis 5 (sehr).\n";
    o << "\nGesamt\n";
    writeGroup (o, s.overall, asksBand(), s.chance);
    if (s.bands.size() > 1)
        for (const auto& g : s.bands)
        {
            o << "\nBand " << g.band << "\n";
            writeGroup (o, g, asksBand(), s.chance);
        }
    if (asksBand())
        o << "\nBand erraten: Anteil richtiger Antworten unter den Antworten; „weiß nicht“ zählt als falsch.\n";
    o << "\nAufdeckung\n";
    for (std::size_t i = 0; i < size(); ++i)
    {
        const auto& t = trial (i);
        const auto& r = ratings (i);
        o << "  " << label (i) << ": " << (t.source == Source::Real ? "echt" : "erzeugt") << ", " << t.band;
        if (t.source == Source::Real)
            o << ", „" << t.song << "“ ab Takt " << t.firstBar << " (" << t.barCount << (t.barCount == 1 ? " Takt)" : " Takte)");
        o << "\n      Bewertung:";
        for (int c = 0; c < kCriteria; ++c)
            o << " " << kNames[c] << " " << (r.score[(std::size_t) c] > 0 ? std::to_string (r.score[(std::size_t) c]) : std::string ("–")) << (c + 1 < kCriteria ? "," : "");
        o << "; würde ich spielen: " << (r.wouldPlay < 0 ? "–" : r.wouldPlay == 1 ? "ja" : "nein");
        if (asksBand())
            o << "; Tipp: " << (r.guess.empty() ? "–" : r.guess == kDontKnow ? "weiß nicht" : r.guess) << (r.guess == t.band ? " (richtig)" : "");
        o << "\n";
    }
    return o.str();
}

std::string Test::toJson (const std::string& createdAt) const
{
    using riff::Json;
    Json j;
    j["version"] = 1;
    j["created"] = createdAt;
    j["profileHash"] = profileHash_;
    j["settings"] = { { "genre", setup_.genre }, { "bands", setup_.bands }, { "perBand", setup_.perBand }, { "signature", setup_.signature },
                      { "distance", setup_.distance }, { "seed", setup_.seed } };
    j["bandsInTest"] = built_.bands;
    j["failedRequests"] = built_.failedRequests;
    j["unreadableReal"] = built_.unreadableReal;
    auto trials = Json::array();
    for (std::size_t i = 0; i < size(); ++i)
    {
        const auto& t = trial (i);
        const auto& r = ratings (i);
        Json e;
        e["index"] = i + 1;
        e["source"] = t.source == Source::Real ? "real" : "generated";
        e["band"] = t.band;
        Json ratings;
        for (int c = 0; c < kCriteria; ++c)
            ratings[kKeys[c]] = r.score[(std::size_t) c] > 0 ? Json (r.score[(std::size_t) c]) : Json (nullptr);
        e["ratings"] = ratings;
        e["wouldPlay"] = r.wouldPlay < 0 ? Json (nullptr) : Json (r.wouldPlay == 1);
        e["guess"] = r.guess.empty() ? Json (nullptr) : Json (r.guess == kDontKnow ? std::string ("unknown") : r.guess);
        trials.push_back (e);
    }
    j["trials"] = trials;
    return j.dump (2);
}

std::shared_ptr<const riff::Performance> performanceFor (const Trial& t)
{
    auto r = t.riff;
    r.drums.clear();
    return std::make_shared<const riff::Performance> (riff::buildPerformance (r, riff::Params {}, 2, 0));
}

std::filesystem::path resultsDirFor (const std::filesystem::path& profileFile)
{
    return profileFile.parent_path().parent_path() / "hoertest";
}

std::filesystem::path freshResultPath (const std::filesystem::path& dir, const std::string& timestamp)
{
    std::error_code ec;
    auto p = dir / ("hoertest " + timestamp + ".json");
    for (int n = 2; std::filesystem::exists (p, ec) && n < 1000; ++n)
        p = dir / ("hoertest " + timestamp + " (" + std::to_string (n) + ").json");
    return p;
}

std::filesystem::path writeResult (const Test& t, const std::filesystem::path& dir, const std::string& timestamp)
{
    std::error_code ec;
    std::filesystem::create_directories (dir, ec);
    const auto path = freshResultPath (dir, timestamp);
    if (std::filesystem::exists (path, ec))
        return {};
    std::ofstream out (path, std::ios::binary);
    out << t.toJson (timestamp);
    out.close();
    return out ? path : std::filesystem::path();
}
}
