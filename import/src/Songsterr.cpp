#include "riffimport/Songsterr.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <numeric>
#include <set>

namespace riff::import
{
namespace
{
using pdf::Point;
using pdf::Subpath;

// ---------------------------------------------------------------------------
// Geometry

struct Box
{
    double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
    void add (Point p) { x0 = std::min (x0, p.x); y0 = std::min (y0, p.y); x1 = std::max (x1, p.x); y1 = std::max (y1, p.y); }
    void add (const Box& b) { x0 = std::min (x0, b.x0); y0 = std::min (y0, b.y0); x1 = std::max (x1, b.x1); y1 = std::max (y1, b.y1); }
    double w() const { return x1 - x0; }
    double h() const { return y1 - y0; }
    double cx() const { return (x0 + x1) / 2; }
    double cy() const { return (y0 + y1) / 2; }
    bool contains (const Box& b, double tol) const
    {
        return b.x0 >= x0 - tol && b.x1 <= x1 + tol && b.y0 >= y0 - tol && b.y1 <= y1 + tol;
    }
};

Box boxOf (const Subpath& s)
{
    Box b;
    for (const auto& p : s.points)
        b.add (p);
    return b;
}

struct HLine { double y, x0, x1; };
struct VLine { double x, y0, y1; };
struct Glyph { Box box; std::vector<Subpath> outline; bool curved = false; char digit = '?'; };
struct Word { std::string text; double x0, x1, y, size; };

/** Bezier outlines flattened into polygons. */
std::vector<std::vector<Point>> flatten (const std::vector<Subpath>& outline)
{
    std::vector<std::vector<Point>> polys;
    for (const auto& sp : outline)
    {
        std::vector<Point> poly;
        if (sp.points.empty())
            continue;
        poly.push_back (sp.points[0]);
        for (std::size_t i = 1; i < sp.points.size();)
        {
            if (sp.control[i] && i + 2 < sp.points.size())
            {
                const auto p0 = poly.back(), c1 = sp.points[i], c2 = sp.points[i + 1], p3 = sp.points[i + 2];
                for (int k = 1; k <= 8; ++k)
                {
                    const double t = k / 8.0, u = 1 - t;
                    poly.push_back ({ u * u * u * p0.x + 3 * u * u * t * c1.x + 3 * u * t * t * c2.x + t * t * t * p3.x,
                                      u * u * u * p0.y + 3 * u * u * t * c1.y + 3 * u * t * t * c2.y + t * t * t * p3.y });
                }
                i += 3;
            }
            else
                poly.push_back (sp.points[i++]);
        }
        polys.push_back (std::move (poly));
    }
    return polys;
}

constexpr int kW = 8, kH = 12;
using Raster = std::array<std::array<bool, kW>, kH>;

Raster rasterize (const std::vector<Subpath>& outline)
{
    const auto polys = flatten (outline);
    Box b;
    for (const auto& poly : polys)
        for (const auto& p : poly)
            b.add (p);
    Raster r {};
    if (b.w() <= 0 || b.h() <= 0)
        return r;
    for (int row = 0; row < kH; ++row)
        for (int col = 0; col < kW; ++col)
        {
            int hits = 0;
            for (int sy = 0; sy < 3; ++sy)
                for (int sx = 0; sx < 3; ++sx)
                {
                    const double px = b.x0 + (col + (sx + 0.5) / 3) * b.w() / kW;
                    const double py = b.y0 + (row + (sy + 0.5) / 3) * b.h() / kH;
                    bool inside = false;
                    for (const auto& poly : polys)
                        for (std::size_t i = 0, n = poly.size(); i < n; ++i)
                        {
                            const auto& a = poly[i];
                            const auto& c = poly[(i + 1) % n];
                            if ((a.y > py) != (c.y > py) && px < a.x + (py - a.y) * (c.x - a.x) / (c.y - a.y))
                                inside = ! inside;
                        }
                    hits += inside;
                }
            r[static_cast<std::size_t> (row)][static_cast<std::size_t> (col)] = hits >= 5;
        }
    return r;
}

/** Reference digits of the tab font, rasterised from one export; '4' drawn by hand (none in the sample). */
const std::vector<std::pair<char, Raster>>& templates()
{
    static const auto table = [] {
        const std::vector<std::pair<char, std::array<const char*, kH>>> src {
            { '0', { "..####..", ".######.", ".##..##.", "###..###", "###...##", "##....##", "##....##", "###..###", "###..###", ".##..##.", ".######.", "..####.." } },
            { '1', { ".....###", "....####", "..######", "########", "##...###", ".....###", ".....###", ".....###", ".....###", ".....###", ".....###", ".....###" } },
            { '2', { "..####..", ".######.", "###..###", ".#....##", ".....###", ".....##.", "....###.", "...###..", "..###...", ".###....", "########", "########" } },
            { '3', { "..####..", ".######.", "###..##.", ".....##.", "....###.", "...###..", ".....##.", "......##", "......##", "###..###", ".######.", "..####.." } },
            { '4', { "....###.", "...####.", "...####.", "..##.##.", ".##..##.", ".##..##.", "##...##.", "########", "########", ".....##.", ".....##.", ".....##." } },
            { '5', { ".######.", ".######.", ".##.....", ".##.....", ".######.", "#######.", ".....###", "......##", "......##", "###..###", ".######.", "..####.." } },
            { '6', { "..####..", ".######.", ".##..###", "###.....", "##.###..", "#######.", "###..###", "###...##", "###...##", ".##..###", ".######.", "..####.." } },
            { '7', { "########", "########", ".....##.", "....###.", "....##..", "...##...", "...##...", "..###...", "..##....", "..##....", "..##....", "..##...." } },
            { '8', { "..####..", ".######.", "###..###", "###..###", ".##..##.", "..####..", ".##..##.", "##....##", "##....##", "###..###", ".######.", "..####.." } },
            { '9', { "..####..", ".######.", "###..##.", "##...###", "##...###", "###..###", ".#######", "..###.##", ".....###", "###..##.", ".######.", "..####.." } } };
        std::vector<std::pair<char, Raster>> out;
        for (const auto& [c, rows] : src)
        {
            Raster r {};
            for (int y = 0; y < kH; ++y)
                for (int x = 0; x < kW; ++x)
                    r[static_cast<std::size_t> (y)][static_cast<std::size_t> (x)] = rows[static_cast<std::size_t> (y)][x] == '#';
            out.emplace_back (c, r);
        }
        return out;
    }();
    return table;
}

std::vector<Word> words (const pdf::Page& page)
{
    auto runs = page.texts;
    std::sort (runs.begin(), runs.end(), [] (const auto& a, const auto& b) {
        return std::abs (a.y - b.y) > 0.5 ? a.y < b.y : a.x < b.x;
    });
    std::vector<Word> out;
    for (const auto& r : runs)
    {
        const double advance = r.size * 0.62 * static_cast<double> (std::max<std::size_t> (1, r.text.size()));
        if (! out.empty() && std::abs (out.back().y - r.y) <= 0.5 && r.x - out.back().x1 < r.size * 0.9)
        {
            out.back().text += r.text;
            out.back().x1 = std::max (out.back().x1, r.x + advance);
        }
        else
            out.push_back ({ r.text, r.x, r.x + advance, r.y, r.size });
    }
    for (auto& w : out)
    {
        while (! w.text.empty() && w.text.back() == ' ')
            w.text.pop_back();
        while (! w.text.empty() && w.text.front() == ' ')
            w.text.erase (0, 1);
    }
    std::erase_if (out, [] (const Word& w) { return w.text.empty(); });
    return out;
}

bool isNumber (const std::string& s)
{
    return ! s.empty() && std::all_of (s.begin(), s.end(), [] (char c) { return c >= '0' && c <= '9'; });
}

// ---------------------------------------------------------------------------
// Page primitives

struct Prims
{
    std::vector<HLine> h;
    std::vector<VLine> v;
    std::vector<Box> rects;         // filled, straight, wider than tall: beams, dashes
    std::vector<Glyph> glyphs;      // filled with curves, holes merged in
    std::vector<Word> words;
};

Prims collect (const pdf::Page& page)
{
    Prims p;
    std::vector<Glyph> parts;
    for (const auto& s : page.shapes)
        for (const auto& sp : s.subpaths)
        {
            const auto b = boxOf (sp);
            const bool curved = std::find (sp.control.begin(), sp.control.end(), true) != sp.control.end();
            if (s.paint == pdf::Paint::Stroke)
            {
                for (std::size_t i = 0; i + 1 < sp.points.size(); ++i)
                {
                    const auto a = sp.points[i], c = sp.points[i + 1];
                    if (std::abs (a.y - c.y) < 0.05 && std::abs (a.x - c.x) > 1)
                        p.h.push_back ({ a.y, std::min (a.x, c.x), std::max (a.x, c.x) });
                    else if (std::abs (a.x - c.x) < 0.05 && std::abs (a.y - c.y) > 1)
                        p.v.push_back ({ a.x, std::min (a.y, c.y), std::max (a.y, c.y) });
                }
                continue;
            }
            if (curved)
                parts.push_back ({ b, { sp }, true });
            else if (b.w() < 0.4 && b.h() > 1)
                p.v.push_back ({ b.cx(), b.y0, b.y1 });
            else if (b.w() > 1 && b.h() < 3 && b.w() > b.h())
                p.rects.push_back (b);
            else
                parts.push_back ({ b, { sp }, false });
        }
    // Holes and dots of one glyph lie inside its outer outline.
    std::sort (parts.begin(), parts.end(), [] (const Glyph& a, const Glyph& b) { return a.box.w() * a.box.h() > b.box.w() * b.box.h(); });
    for (auto& g : parts)
    {
        auto it = std::find_if (p.glyphs.begin(), p.glyphs.end(), [&] (const Glyph& o) { return o.box.contains (g.box, 0.1); });
        if (it != p.glyphs.end())
        {
            it->outline.push_back (g.outline[0]);
            it->curved = it->curved || g.curved;
        }
        else
            p.glyphs.push_back (g);
    }
    p.words = words (page);
    return p;
}

// ---------------------------------------------------------------------------
// Staves

struct Staff
{
    int page = 0;
    std::vector<double> lines;      // top (highest string) to bottom
    double x0 = 0, x1 = 0;
    double gap() const { return lines.size() > 1 ? (lines.back() - lines.front()) / static_cast<double> (lines.size() - 1) : 8; }
    double top() const { return lines.front(); }
    double bottom() const { return lines.back(); }
};

std::vector<Staff> findStaves (const Prims& p, int page)
{
    // Horizontal lines grouped by y, with their covered length.
    std::map<long, std::pair<double, std::pair<double, double>>> rows;
    for (const auto& l : p.h)
    {
        auto& r = rows[std::lround (l.y * 10)];
        r.first += l.x1 - l.x0;
        if (r.second.first == 0 && r.second.second == 0)
            r.second = { l.x0, l.x1 };
        r.second.first = std::min (r.second.first, l.x0);
        r.second.second = std::max (r.second.second, l.x1);
    }
    std::vector<std::pair<double, std::pair<double, double>>> long_;
    for (const auto& [y, r] : rows)
        if (r.first > 100)
            long_.push_back ({ y / 10.0, r.second });
    std::vector<Staff> out;
    for (std::size_t i = 0; i < long_.size();)
    {
        std::size_t j = i + 1;
        double gap = j < long_.size() ? long_[j].first - long_[i].first : 0;
        while (j < long_.size() && gap > 3 && gap < 20 && std::abs ((long_[j].first - long_[j - 1].first) - gap) < 0.3)
            ++j;
        const auto n = j - i;
        if (n >= 4 && n <= 8)
        {
            Staff s;
            s.page = page;
            s.x0 = long_[i].second.first;
            s.x1 = long_[i].second.second;
            for (auto k = i; k < j; ++k)
            {
                s.lines.push_back (long_[k].first);
                s.x0 = std::min (s.x0, long_[k].second.first);
                s.x1 = std::max (s.x1, long_[k].second.second);
            }
            out.push_back (s);
            i = j;
        }
        else
            ++i;
    }
    return out;
}

// ---------------------------------------------------------------------------
// Durations

Tick baseDuration (int beams) { return beams <= 0 ? kQuarter : kQuarter >> std::min (beams, 5); }

/** n:m tuplet with m the largest power of two below n (3:2, 5:4, 6:4, 7:4). */
Tick tupletScaled (Tick t, int n)
{
    int m = 1;
    while (m * 2 < n)
        m *= 2;
    return t * m / n;
}

std::optional<TimeSig> sigFor (Tick length)
{
    if (length <= 0)
        return std::nullopt;
    for (const int den : { 4, 8, 16, 32 })
    {
        const Tick unit = kWhole / den;
        if (length % unit == 0 && length / unit >= 1 && length / unit <= 32)
        {
            TimeSig s { static_cast<int> (length / unit), den };
            if (isValidTimeSig (s))
                return s;
        }
    }
    return std::nullopt;
}

// ---------------------------------------------------------------------------
// Tuning

int pitchClass (const std::string& name)
{
    if (name.empty())
        return -1;
    static const std::map<char, int> base { { 'C', 0 }, { 'D', 2 }, { 'E', 4 }, { 'F', 5 }, { 'G', 7 }, { 'A', 9 }, { 'B', 11 } };
    const auto it = base.find (static_cast<char> (std::toupper (static_cast<unsigned char> (name[0]))));
    if (it == base.end())
        return -1;
    int pc = it->second;
    for (std::size_t i = 1; i < name.size(); ++i)
        pc += name[i] == '#' ? 1 : name[i] == 'b' ? -1 : 0;
    return (pc + 12) % 12;
}

/** Open strings low to high from note names; the lowest string is placed between A0 and G#2, each next string above. */
std::optional<Instrument> tuningFrom (const std::vector<std::string>& lowToHigh)
{
    Instrument inst;
    for (std::size_t i = 0; i < lowToHigh.size(); ++i)
    {
        const int pc = pitchClass (lowToHigh[i]);
        if (pc < 0)
            return std::nullopt;
        int midi = 0;
        if (i == 0)
        {
            midi = 24 + pc;                 // C1..B1
            if (midi < 33)
                midi += 12;                 // A1.. upwards; B0 = 23 is reached for 7 and 8 strings below
            if (lowToHigh.size() >= 7 && midi > 35)
                midi -= 12;
        }
        else
        {
            midi = inst.openMidi.back() + 1;
            while ((midi % 12 + 12) % 12 != pc)
                ++midi;
        }
        inst.openMidi.push_back (midi);
    }
    if (lowToHigh.size() < 6 || lowToHigh.size() > 8)
        return std::nullopt;
    return inst;
}

// ---------------------------------------------------------------------------
// Reading one staff

struct BeatNote { int line; int fret; };
struct Beat
{
    double x = 0;
    std::vector<BeatNote> notes;
    bool rest = false;
    Tick restTicks = 0;             // 0 = unknown, the bar decides
    int beams = 0;
    bool stem = false;
    bool shortStem = false;         // half-length stem: half note
    bool tied = false;              // fret in parentheses: continues the note before
    bool dotted = false;
    int tuplet = 0;
    bool palmMute = false;
};

struct StaffBar
{
    double x0, x1;
    std::vector<Beat> beats;
    int printed = 0;
    std::optional<TimeSig> printedSig;
};
}

char classifyDigit (const std::vector<Subpath>& outline)
{
    const auto r = rasterize (outline);
    int best = 1 << 30, second = 1 << 30;
    char bestChar = '?';
    for (const auto& [c, t] : templates())
    {
        int d = 0;
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x)
                d += r[static_cast<std::size_t> (y)][static_cast<std::size_t> (x)] != t[static_cast<std::size_t> (y)][static_cast<std::size_t> (x)];
        if (d < best)
        {
            second = best;
            best = d;
            bestChar = c;
        }
        else if (d < second)
            second = d;
    }
    // At most a fifth of the cells may differ, and the runner-up must be clearly worse.
    return best <= kW * kH / 5 && second - best >= 4 ? bestChar : '?';
}

std::optional<Song> readSongsterr (const pdf::Document& doc, std::vector<Issue>& fatal)
{
    Song song;
    std::vector<std::pair<Staff, std::vector<StaffBar>>> staves;
    std::vector<std::string> stringNames;
    int bpm = 0;

    for (std::size_t pi = 0; pi < doc.pages.size(); ++pi)
    {
        auto prims = collect (doc.pages[pi]);
        if (song.title.empty())
            for (const auto& w : prims.words)
                if (w.size > 11 && w.text.find ("Songsterr") == std::string::npos)
                {
                    song.title = w.text;
                    break;
                }
        for (const auto& staff : findStaves (prims, static_cast<int> (pi)))
        {
            const double gap = staff.gap();
            const double rhythmBottom = staff.bottom() + gap * 4;

            // Bar lines cross the staff from the top to the bottom line.
            std::vector<double> barXs { staff.x0, staff.x1 };
            for (const auto& v : prims.v)
                if (v.x >= staff.x0 - 1 && v.x <= staff.x1 + 1 && v.y0 <= staff.top() + 1 && v.y1 >= staff.bottom() - 1
                    && v.y1 - v.y0 < (staff.bottom() - staff.top()) + gap * 2)
                    barXs.push_back (v.x);
            std::sort (barXs.begin(), barXs.end());
            std::vector<double> bounds;
            for (const double x : barXs)
                if (bounds.empty() || x - bounds.back() > gap * 1.2)
                    bounds.push_back (x);
                else
                    bounds.back() = x;          // double bar lines: keep the right one
            std::vector<StaffBar> bars;
            for (std::size_t i = 0; i + 1 < bounds.size(); ++i)
                bars.push_back ({ bounds[i], bounds[i + 1], {}, 0 });
            if (bars.empty())
                continue;

            auto barAt = [&] (double x) -> StaffBar* {
                for (auto& b : bars)
                    if (x >= b.x0 - 0.5 && x < b.x1 + 0.5)
                        return &b;
                return nullptr;
            };

            // Fret numbers sit centred on a string line; neighbouring digits on one line form one number.
            struct Digit { int line; double x0, x1; char c; };
            std::vector<Digit> digits;
            std::vector<const Glyph*> others;
            for (auto& g : prims.glyphs)
            {
                if (g.box.cx() < staff.x0 || g.box.cx() > staff.x1)
                    continue;
                if (g.box.cy() < staff.top() - gap * 0.6 || g.box.cy() > rhythmBottom)
                    continue;
                int line = -1;
                for (std::size_t k = 0; k < staff.lines.size(); ++k)
                    if (std::abs (g.box.cy() - staff.lines[k]) < gap * 0.35)
                        line = static_cast<int> (k);
                const bool digitSized = g.curved && g.box.h() > gap * 0.6 && g.box.h() < gap * 0.95 && g.box.w() < gap * 0.8;
                if (line >= 0 && digitSized)
                {
                    g.digit = classifyDigit (g.outline);
                    digits.push_back ({ line, g.box.x0, g.box.x1, g.digit });
                }
                else
                    others.push_back (&g);
            }
            std::sort (digits.begin(), digits.end(), [] (const Digit& a, const Digit& b) { return a.line != b.line ? a.line < b.line : a.x0 < b.x0; });
            struct Fret { int line; double x; std::string text; };
            std::vector<Fret> frets;
            for (const auto& d : digits)
            {
                if (! frets.empty() && frets.back().line == d.line && d.x0 - frets.back().x < gap * 0.35 + 0.01
                    && frets.back().text.size() < 2)
                {
                    frets.back().text += d.c;
                    frets.back().x = d.x1;
                    continue;
                }
                frets.push_back ({ d.line, d.x1, std::string (1, d.c) });
            }
            // x of a fret is its centre; recompute from the digits it holds.
            std::vector<std::pair<double, Fret>> placed;
            {
                std::size_t k = 0;
                for (const auto& f : frets)
                {
                    const double x0 = digits[k].x0;
                    k += f.text.size();
                    placed.push_back ({ (x0 + f.x) / 2, f });
                }
            }

            const double tolerance = gap * 0.45;
            for (const auto& [x, f] : placed)
            {
                auto* bar = barAt (x);
                if (bar == nullptr)
                    continue;
                auto it = std::find_if (bar->beats.begin(), bar->beats.end(), [&] (const Beat& b) { return std::abs (b.x - x) < tolerance; });
                if (it == bar->beats.end())
                {
                    bar->beats.push_back ({});
                    it = bar->beats.end() - 1;
                    it->x = x;
                }
                const bool clear = f.text.find ('?') == std::string::npos;
                it->notes.push_back ({ f.line, clear ? std::stoi (f.text) : -1 });
            }

            // Stems below the staff, beams across their lower ends.
            for (auto& bar : bars)
                for (auto& beat : bar.beats)
                {
                    const VLine* stem = nullptr;
                    for (const auto& v : prims.v)
                        if (std::abs (v.x - beat.x) < tolerance && v.y0 > staff.bottom() && v.y0 < staff.bottom() + gap * 2.5
                            && v.y1 <= rhythmBottom)
                            stem = &v;
                    if (stem == nullptr)
                        continue;
                    beat.stem = true;
                    beat.shortStem = stem->y1 - stem->y0 < gap * 1.0;
                    std::set<long> beamYs;
                    for (const auto& r : prims.rects)
                        if (r.y0 >= stem->y0 && r.y0 <= stem->y1 + 0.5 && r.x0 <= stem->x + 0.6 && r.x1 >= stem->x - 0.6
                            && r.w() > gap * 0.5)
                            beamYs.insert (std::lround (r.cy() * 4));
                    beat.beams = static_cast<int> (beamYs.size());
                    for (const auto* g : others)
                        if (g->box.w() < gap * 0.45 && g->box.h() < gap * 0.45 && g->box.x0 > stem->x
                            && g->box.x0 - stem->x < gap * 0.9 && g->box.cy() > stem->y0 + (stem->y1 - stem->y0) * 0.4
                            && g->box.cy() < stem->y1 + gap * 0.6)
                            beat.dotted = true;
                }

            for (auto& bar : bars)
                for (auto& beat : bar.beats)
                    for (const auto* g : others)
                        if (g->box.w() < gap * 0.4 && g->box.h() > gap * 0.9 && g->box.h() < gap * 1.4
                            && std::abs (g->box.cx() - beat.x) < gap * 1.1 && g->box.cy() < staff.bottom() + gap * 0.5)
                            beat.tied = true;

            // Anything else in the rhythm zone that is not near a beat: a rest, or a tuplet number below a group.
            for (const auto* g : others)
            {
                if (g->box.cy() < staff.top() || g->box.w() > gap * 1.5)
                    continue;
                auto* bar = barAt (g->box.cx());
                if (bar == nullptr)
                    continue;
                const bool nearBeat = std::any_of (bar->beats.begin(), bar->beats.end(), [&] (const Beat& b) {
                    return std::abs (b.x - g->box.cx()) < tolerance * 2;
                });
                const bool small = g->box.w() < gap * 0.45 && g->box.h() < gap * 0.45;
                if (g->box.cy() > staff.bottom() + gap * 2.2 && g->box.h() < gap * 1.1)
                {
                    // Below the stems: tuplet numbers.
                    const char c = classifyDigit (g->outline);
                    if (c >= '3' && c <= '9')
                    {
                        std::vector<Beat*> group;
                        for (auto& b : bar->beats)
                            if (std::abs (b.x - g->box.cx()) < gap * 6)
                                group.push_back (&b);
                        for (auto* b : group)
                            b->tuplet = c - '0';
                    }
                    continue;
                }
                if (nearBeat || small)
                    continue;
                Beat rest;
                rest.x = g->box.cx();
                rest.rest = true;
                if (! g->curved && g->box.w() > gap * 0.6 && g->box.h() > gap * 0.3 && g->box.h() < gap * 0.7)
                {
                    // Block rests inside the staff: hanging from a line = whole, sitting on a line = half.
                    for (const double line : staff.lines)
                    {
                        if (std::abs (g->box.y0 - line) < gap * 0.15)
                            rest.restTicks = kWhole;
                        else if (std::abs (g->box.y1 - line) < gap * 0.15)
                            rest.restTicks = kHalf;
                    }
                    const bool dot = std::any_of (others.begin(), others.end(), [&] (const Glyph* o) {
                        return o->box.w() < gap * 0.45 && o->box.h() < gap * 0.45 && o->box.x0 > g->box.x1
                               && o->box.x0 - g->box.x1 < gap * 0.8 && std::abs (o->box.cy() - g->box.cy()) < gap;
                    });
                    if (dot)
                        rest.restTicks = rest.restTicks * 3 / 2;
                }
                bar->beats.push_back (rest);
            }

            // Printed time signatures: two large numbers stacked inside the staff at a bar start.
            for (const auto& top : prims.words)
                if (top.size > gap * 2 && isNumber (top.text))
                    for (const auto& bottom : prims.words)
                        if (&bottom != &top && bottom.size > gap * 2 && isNumber (bottom.text) && std::abs (bottom.x0 - top.x0) < gap * 0.5
                            && bottom.y > top.y + gap && bottom.y < top.y + gap * 4 && top.y > staff.top() && bottom.y < staff.bottom() + gap * 3)
                        {
                            TimeSig sig { std::stoi (top.text), std::stoi (bottom.text) };
                            if (! isValidTimeSig (sig))
                                continue;
                            for (auto& bar : bars)
                                if (top.x0 >= bar.x0 - gap && top.x0 < bar.x0 + gap * 5)
                                    bar.printedSig = sig;
                        }

            // Text: bar numbers above the staff, palm-mute spans, string names, tempo.
            for (const auto& w : prims.words)
            {
                if (w.y > staff.top() - gap * 1.2 && w.y < staff.top() + 0.5 && isNumber (w.text))
                    if (auto* bar = barAt (w.x0 + 1))
                        bar->printed = std::stoi (w.text);
                if (w.y > staff.top() - gap * 3 && w.y < staff.top() && w.text.rfind ("P.", 0) == 0)
                {
                    double end = w.x1;
                    for (bool grew = true; grew;)
                    {
                        grew = false;
                        for (const auto& r : prims.rects)
                            if (std::abs (r.cy() - (w.y - w.size * 0.3)) < w.size * 0.6 && r.x0 > end - 1 && r.x0 - end < gap * 1.5)
                            {
                                end = r.x1;
                                grew = true;
                            }
                    }
                    for (auto& bar : bars)
                        for (auto& beat : bar.beats)
                            if (beat.x >= w.x0 - tolerance && beat.x <= end + tolerance)
                                beat.palmMute = true;
                }
                if (bpm == 0 && w.text.find ('=') != std::string::npos)
                {
                    const auto digitsAt = w.text.find_first_of ("0123456789", w.text.find ('='));
                    if (digitsAt != std::string::npos)
                        bpm = std::atoi (w.text.c_str() + digitsAt);
                }
                if (stringNames.empty() && w.x1 <= staff.x0 + 2 && w.x0 >= staff.x0 - gap * 3)
                {
                    // Collected below, one name per line.
                }
                const auto colon = w.text.rfind (':');
                const bool timed = colon != std::string::npos && colon >= 1 && colon + 3 == w.text.size()
                                   && std::isdigit (static_cast<unsigned char> (w.text[colon - 1]))
                                   && std::isdigit (static_cast<unsigned char> (w.text[colon + 1]));
                if (w.size > 9.5 && timed && w.y < staff.top() - gap * 2 && w.y > staff.top() - gap * 8)
                {
                    // Section name; the import resolves the bar once all bars are known.
                    song.sections.push_back ({ w.text, -static_cast<int> (staves.size()) - 1 });
                }
            }
            if (stringNames.empty())
            {
                std::vector<std::string> names (staff.lines.size());
                int found = 0;
                for (const auto& w : prims.words)
                    if (w.x1 <= staff.x0 + gap && w.x0 >= staff.x0 - gap * 4)
                        for (std::size_t k = 0; k < staff.lines.size(); ++k)
                            if (std::abs (w.y - w.size * 0.35 - staff.lines[k]) < gap * 0.5 && names[k].empty())
                            {
                                names[k] = w.text;
                                ++found;
                            }
                if (found == static_cast<int> (names.size()))
                    stringNames = names;
            }
            for (auto& bar : bars)
                std::sort (bar.beats.begin(), bar.beats.end(), [] (const Beat& a, const Beat& b) { return a.x < b.x; });
            staves.push_back ({ staff, std::move (bars) });
        }
    }

    if (staves.empty())
    {
        fatal.push_back ({ 0, 0, "Keine Tab-Notenzeile gefunden. Ist das ein Songsterr-PDF?" });
        return std::nullopt;
    }

    // Instrument from the string names, else standard tuning for the line count.
    const int strings = static_cast<int> (staves.front().first.lines.size());
    std::vector<std::string> lowToHigh (stringNames.rbegin(), stringNames.rend());
    if (auto inst = tuningFrom (lowToHigh))
        song.riff.instrument = *inst;
    else
    {
        song.riff.instrument = standardTuning (strings);
        song.issues.push_back ({ 0, 0, "Stimmung nicht gelesen; Standardstimmung für " + std::to_string (strings)
                                           + " Saiten angenommen. Bitte in der Kopfzeile prüfen." });
    }
    song.riff.instrument.frets = 24;
    song.riff.bpm = bpm > 0 ? std::clamp (bpm, 30, 400) : 120;
    if (bpm == 0)
        song.issues.push_back ({ 0, 0, "Tempo nicht gefunden; 120 BPM angenommen." });

    // Assemble bars and events.
    Tick at = 0;
    TimeSig previous { 4, 4 };
    int barNo = 0;
    std::vector<int> firstBarOfStaff;
    for (auto& [staff, bars] : staves)
    {
        firstBarOfStaff.push_back (barNo + 1);
        if (static_cast<int> (staff.lines.size()) != strings)
        {
            song.issues.push_back ({ barNo + 1, 0, "Notenzeile mit anderer Saitenzahl übersprungen." });
            continue;
        }
        for (auto& bar : bars)
        {
            ++barNo;
            song.printedNumbers.push_back (bar.printed);
            std::vector<std::pair<const Beat*, Tick>> timed;
            Tick sum = 0;
            int rests = 0;
            for (const auto& b : bar.beats)
            {
                if (b.rest)
                {
                    if (b.restTicks > 0)
                        sum += b.restTicks;
                    else
                        ++rests;
                    timed.push_back ({ &b, b.restTicks });
                    continue;
                }
                Tick d = ! b.stem ? kWhole : b.shortStem && b.beams == 0 ? kHalf : baseDuration (b.beams);
                if (b.dotted)
                    d = d * 3 / 2;
                if (b.tuplet > 0)
                    d = tupletScaled (d, b.tuplet);
                timed.push_back ({ &b, d });
                sum += d;
                for (const auto& n : b.notes)
                    if (n.fret < 0)
                        song.issues.push_back ({ barNo, n.line + 1, "Unklares Zeichen statt Bundzahl." });
            }
            if (bar.printedSig)
                previous = *bar.printedSig;
            const Tick expected = previous.barTicks();
            Tick length = sum;
            if (rests > 0)
            {
                // Rests take what the bar leaves; several rests share it equally where that comes out even.
                const Tick left = expected - sum;
                if (left > 0 && left % rests == 0)
                {
                    for (auto& [b, d] : timed)
                        if (b->rest && b->restTicks == 0)
                            d = left / rests;
                    length = expected;
                }
                else
                {
                    song.issues.push_back ({ barNo, 0, "Pause gefunden, aber ihre Länge passt nicht in den Takt; bitte prüfen." });
                    for (auto& [b, d] : timed)
                        if (b->rest && b->restTicks == 0)
                            d = kQuarter;
                    length = sum + kQuarter * rests;
                }
            }
            if (length == 0)
                length = expected;          // whole-bar rest
            auto sig = sigFor (length);
            if (! sig)
            {
                song.issues.push_back ({ barNo, 0, "Taktlänge nicht lesbar; als " + std::to_string (previous.num) + "/"
                                                       + std::to_string (previous.den) + " übernommen." });
                sig = previous;
                length = previous.barTicks();
            }
            else if (sig->barTicks() != previous.barTicks())
            {
                // The printed meter wins; the reading is flagged.
                song.issues.push_back ({ barNo, 0, "Gelesene Notenwerte ergeben " + std::to_string (sig->num) + "/" + std::to_string (sig->den)
                                                       + ", gedruckt ist " + std::to_string (previous.num) + "/" + std::to_string (previous.den)
                                                       + ". Fehlt eine Pause, eine Triole oder ein Punkt?" });
                sig = previous;
                length = previous.barTicks();
            }
            else
                sig = previous;
            song.riff.bars.push_back ({ *sig, at });
            Tick t = at;
            for (const auto& [b, d] : timed)
            {
                if (b->tied && ! b->rest && ! song.riff.events.empty()
                    && song.riff.events.back().onset + song.riff.events.back().duration == t)
                {
                    song.riff.events.back().duration += d;      // continues the note before, also over the bar line
                    t += d;
                    continue;
                }
                if (! b->rest && ! b->notes.empty() && t + d <= at + length && d > 0)
                {
                    Event e;
                    e.onset = t;
                    e.duration = d;
                    if (b->palmMute)
                        e.artic |= PalmMute;
                    for (const auto& n : b->notes)
                    {
                        if (n.fret < 0)
                            continue;
                        const int s = strings - 1 - n.line;
                        Note note;
                        note.string = s;
                        note.fret = n.fret;
                        note.midi = song.riff.instrument.openMidi[static_cast<std::size_t> (s)] + n.fret;
                        e.notes.push_back (note);
                    }
                    std::sort (e.notes.begin(), e.notes.end(), [] (const Note& a, const Note& c) { return a.string < c.string; });
                    if (! e.notes.empty())
                        song.riff.events.push_back (std::move (e));
                }
                t += d;
            }
            at += length;
            previous = *sig;
        }
    }

    // Section names point at the first bar of the staff they stand above.
    for (auto& s : song.sections)
        if (s.firstBar < 0)
        {
            const auto idx = static_cast<std::size_t> (-s.firstBar - 1);
            s.firstBar = idx < firstBarOfStaff.size() ? firstBarOfStaff[idx] : 1;
        }

    // Printed bar numbers must count up by one; a jump means a bar was missed or split.
    for (std::size_t i = 1; i < song.printedNumbers.size(); ++i)
    {
        const int a = song.printedNumbers[i - 1], b = song.printedNumbers[i];
        if (a > 0 && b > 0 && b != a + 1)
            song.issues.push_back ({ static_cast<int> (i) + 1, 0, "Gedruckte Taktnummer springt von " + std::to_string (a) + " auf "
                                                                     + std::to_string (b) + "." });
    }
    for (const auto& m : checkInvariants (song.riff))
        song.issues.push_back ({ 0, 0, "Interne Prüfung: " + m });
    return song;
}
}
