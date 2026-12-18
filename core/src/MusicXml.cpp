#include "riffcore/MusicXml.h"

#include <algorithm>
#include <map>
#include <set>
#include <sstream>

#include "riffcore/Spelling.h"

namespace riff
{
namespace
{
std::string escape (const std::string& s)
{
    std::string o;
    for (const char c : s)
        switch (c)
        {
            case '&': o += "&amp;"; break;
            case '<': o += "&lt;"; break;
            case '>': o += "&gt;"; break;
            case '"': o += "&quot;"; break;
            case '\'': o += "&apos;"; break;
            default: o += c;
        }
    return o;
}

struct Pitch { char step; int alter; int octave; };

Pitch pitchOf (int midi)
{
    static const char steps[] = { 'C', 'C', 'D', 'D', 'E', 'F', 'F', 'G', 'G', 'A', 'A', 'B' };
    static const int alters[] = { 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0 };
    const int pc = ((midi % 12) + 12) % 12;
    return { steps[pc], alters[pc], midi / 12 - 1 };
}

void writePitch (std::ostream& o, int midi, const std::string& tag, const std::string& stepTag,
                 const std::string& alterTag, const std::string& octTag, const std::string& ind,
                 const std::string& attr = "")
{
    const auto p = pitchOf (midi);
    o << ind << "<" << tag << attr << ">\n" << ind << "  <" << stepTag << ">" << p.step << "</" << stepTag << ">\n";
    if (p.alter != 0)
        o << ind << "  <" << alterTag << ">" << p.alter << "</" << alterTag << ">\n";
    o << ind << "  <" << octTag << ">" << p.octave << "</" << octTag << ">\n" << ind << "</" << tag << ">\n";
}

struct GlyphKey
{
    std::size_t bar, glyph;
    bool operator< (const GlyphKey& o) const { return bar != o.bar ? bar < o.bar : glyph < o.glyph; }
};
}

std::string toMusicXml (const Riff& riff, const MusicXmlOptions& options)
{
    const auto notated = spell (riff);
    const int strings = riff.instrument.strings();

    // Glyph positions of each event, to pair hammer-ons, pull-offs and slides with the previous event.
    std::map<int, GlyphKey> firstOf, lastOf;
    for (std::size_t b = 0; b < notated.size(); ++b)
        for (std::size_t g = 0; g < notated[b].glyphs.size(); ++g)
        {
            const int e = notated[b].glyphs[g].eventIndex;
            if (e < 0)
                continue;
            if (firstOf.count (e) == 0)
                firstOf[e] = { b, g };
            lastOf[e] = { b, g };
        }
    std::map<GlyphKey, std::vector<std::string>> startsOn, stopsOn;
    for (std::size_t i = 1; i < riff.events.size(); ++i)
    {
        if (firstOf.count (static_cast<int> (i)) == 0 || lastOf.count (static_cast<int> (i) - 1) == 0)
            continue;
        const auto a = riff.events[i].artic;
        const struct { std::uint16_t flag; const char* tag; } kinds[] = { { HammerOn, "hammer-on" }, { PullOff, "pull-off" },
                                                                          { SlideIn, "slide" } };
        for (const auto& k : kinds)
            if ((a & k.flag) != 0)
            {
                const std::string text = std::string (k.tag) == "slide" ? "" : (std::string (k.tag) == "hammer-on" ? "H" : "P");
                const auto elem = [&] (const char* type)
                {
                    return "<" + std::string (k.tag) + " type=\"" + type + "\" number=\"1\"" + (text.empty() ? "/>" : ">" + text + "</" + k.tag + ">");
                };
                startsOn[lastOf[static_cast<int> (i) - 1]].push_back (elem ("start"));
                stopsOn[firstOf[static_cast<int> (i)]].push_back (elem ("stop"));
            }
    }

    std::ostringstream o;
    o << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
         "<score-partwise version=\"4.0\">\n"
         "  <work>\n    <work-title>" << escape (options.title) << "</work-title>\n  </work>\n"
         "  <part-list>\n    <score-part id=\"P1\">\n      <part-name>Guitar</part-name>\n    </score-part>\n  </part-list>\n"
         "  <part id=\"P1\">\n";

    TimeSig lastSig { 0, 0 };
    bool inTriplet = false;
    Tick tupletSum = 0, tupletTarget = 0;

    for (std::size_t b = 0; b < notated.size(); ++b)
    {
        const auto& bar = notated[b];
        o << "    <measure number=\"" << b + 1 << "\">\n";
        if (options.repeats > 1 && b == 0)
            o << "      <barline location=\"left\">\n        <bar-style>heavy-light</bar-style>\n"
                 "        <repeat direction=\"forward\"/>\n      </barline>\n";
        const bool first = b == 0;
        const bool sigChange = ! (bar.sig == lastSig);
        if (first || sigChange)
        {
            o << "      <attributes>\n";
            if (first)
                o << "        <divisions>" << kPpq << "</divisions>\n        <key>\n          <fifths>0</fifths>\n        </key>\n";
            o << "        <time>\n          <beats>" << bar.sig.num << "</beats>\n          <beat-type>" << bar.sig.den
              << "</beat-type>\n        </time>\n";
            if (first)
            {
                o << "        <clef>\n          <sign>TAB</sign>\n          <line>5</line>\n        </clef>\n"
                     "        <staff-details>\n          <staff-lines>" << strings << "</staff-lines>\n";
                for (int s = 0; s < strings; ++s)
                    writePitch (o, riff.instrument.openMidi[static_cast<std::size_t> (s)], "staff-tuning",
                                "tuning-step", "tuning-alter", "tuning-octave", "          ",
                                " line=\"" + std::to_string (s + 1) + "\"");
                o << "        </staff-details>\n";
            }
            o << "      </attributes>\n";
            lastSig = bar.sig;
        }
        if (first)
            o << "      <direction placement=\"above\">\n        <direction-type>\n          <metronome>\n"
                 "            <beat-unit>quarter</beat-unit>\n            <per-minute>" << riff.bpm
              << "</per-minute>\n          </metronome>\n        </direction-type>\n        <sound tempo=\"" << riff.bpm << "\"/>\n      </direction>\n";

        for (std::size_t g = 0; g < bar.glyphs.size(); ++g)
        {
            const auto& gl = bar.glyphs[g];
            const GlyphKey key { b, g };
            const bool isRest = gl.eventIndex < 0;
            const Event* ev = isRest ? nullptr : &riff.events[static_cast<std::size_t> (gl.eventIndex)];
            const bool firstGlyphOfEvent = ! isRest && ! gl.tieFromPrev;

            // Tuplet brackets, closed before a glyph that does not belong to the group.
            const bool tripletGlyph = gl.triplet;
            std::string tuplet;
            if (tripletGlyph)
            {
                if (! inTriplet)
                {
                    inTriplet = true;
                    tupletSum = 0;
                    tupletTarget = gl.duration * 3;
                    tuplet = "<tuplet type=\"start\" bracket=\"yes\"/>";
                }
                tupletSum += gl.duration;
                const bool lastInBar = g + 1 == bar.glyphs.size() || ! bar.glyphs[g + 1].triplet;
                if (tupletSum >= tupletTarget || lastInBar)
                {
                    tuplet += "<tuplet type=\"stop\"/>";
                    inTriplet = false;
                }
            }

            // P.M. mark before the first note of a muted run.
            if (firstGlyphOfEvent && (ev->artic & PalmMute) != 0)
            {
                const auto idx = static_cast<std::size_t> (gl.eventIndex);
                if (idx == 0 || (riff.events[idx - 1].artic & PalmMute) == 0)
                    o << "      <direction placement=\"below\">\n        <direction-type>\n          <words>P.M.</words>\n"
                         "        </direction-type>\n      </direction>\n";
            }

            std::vector<Note> notes;
            bool emptyEvent = false;
            if (! isRest)
            {
                notes = ev->notes;
                if (notes.empty())
                {
                    Note n;
                    n.string = 0;
                    n.fret = 0;
                    n.midi = riff.instrument.openMidi[0];
                    notes.push_back (n);
                    emptyEvent = true;
                }
            }
            const std::size_t count = isRest ? 1 : notes.size();
            for (std::size_t n = 0; n < count; ++n)
            {
                o << "      <note>\n";
                if (n > 0)
                    o << "        <chord/>\n";
                if (isRest)
                    o << "        <rest/>\n";
                else
                    writePitch (o, notes[n].midi, "pitch", "step", "alter", "octave", "        ");
                o << "        <duration>" << gl.duration << "</duration>\n";
                if (gl.tieFromPrev)
                    o << "        <tie type=\"stop\"/>\n";
                if (gl.tieToNext)
                    o << "        <tie type=\"start\"/>\n";
                o << "        <voice>1</voice>\n        <type>" << typeName (gl.type) << "</type>\n";
                for (int d = 0; d < gl.dots; ++d)
                    o << "        <dot/>\n";
                if (gl.triplet)
                    o << "        <time-modification>\n          <actual-notes>3</actual-notes>\n"
                         "          <normal-notes>2</normal-notes>\n        </time-modification>\n";
                if (! isRest && ((ev->artic & Dead) != 0 || emptyEvent))
                    o << "        <notehead>x</notehead>\n";

                if (! isRest)
                {
                    const bool head = n == 0;
                    std::ostringstream nt;
                    if (gl.tieFromPrev)
                        nt << "          <tied type=\"stop\"/>\n";
                    if (gl.tieToNext)
                        nt << "          <tied type=\"start\"/>\n";
                    if (head && ! tuplet.empty())
                    {
                        if (tuplet.find ("start") != std::string::npos)
                            nt << "          <tuplet type=\"start\" bracket=\"yes\"/>\n";
                        if (tuplet.find ("stop") != std::string::npos)
                            nt << "          <tuplet type=\"stop\"/>\n";
                    }
                    if (head)
                    {
                        if (const auto f = stopsOn.find (key); f != stopsOn.end())
                            for (const auto& s : f->second)
                                if (s.rfind ("<slide", 0) == 0) nt << "          " << s << "\n";
                        if (const auto f = startsOn.find (key); f != startsOn.end())
                            for (const auto& s : f->second)
                                if (s.rfind ("<slide", 0) == 0) nt << "          " << s << "\n";
                    }
                    nt << "          <technical>\n";
                    nt << "            <string>" << strings - notes[n].string << "</string>\n"
                       << "            <fret>" << notes[n].fret << "</fret>\n";
                    if (head)
                    {
                        if (const auto f = stopsOn.find (key); f != stopsOn.end())
                            for (const auto& s : f->second)
                                if (s.rfind ("<slide", 0) != 0) nt << "            " << s << "\n";
                        if (const auto f = startsOn.find (key); f != startsOn.end())
                            for (const auto& s : f->second)
                                if (s.rfind ("<slide", 0) != 0) nt << "            " << s << "\n";
                        if (firstGlyphOfEvent)
                        {
                            if ((ev->artic & Tap) != 0) nt << "            <tap/>\n";
                            if ((ev->artic & Bend) != 0)
                                nt << "            <bend>\n              <bend-alter>1</bend-alter>\n            </bend>\n";
                            if ((ev->artic & Pinch) != 0) nt << "            <harmonic>\n              <artificial/>\n            </harmonic>\n";
                            else if ((ev->artic & Harmonic) != 0) nt << "            <harmonic>\n              <natural/>\n            </harmonic>\n";
                        }
                    }
                    nt << "          </technical>\n";
                    if (head && firstGlyphOfEvent && (ev->artic & (Accent | Staccato)) != 0)
                    {
                        nt << "          <articulations>\n";
                        if ((ev->artic & Accent) != 0) nt << "            <accent/>\n";
                        if ((ev->artic & Staccato) != 0) nt << "            <staccato/>\n";
                        nt << "          </articulations>\n";
                    }
                    o << "        <notations>\n" << nt.str() << "        </notations>\n";
                    if (firstGlyphOfEvent && ((ev->artic & PalmMute) != 0 || emptyEvent))
                        o << "        <play>\n          <mute>palm</mute>\n        </play>\n";
                }
                else if (! tuplet.empty())
                {
                    o << "        <notations>\n";
                    if (tuplet.find ("start") != std::string::npos) o << "          <tuplet type=\"start\" bracket=\"yes\"/>\n";
                    if (tuplet.find ("stop") != std::string::npos) o << "          <tuplet type=\"stop\"/>\n";
                    o << "        </notations>\n";
                }
                o << "      </note>\n";
            }
        }
        if (options.repeats > 1 && b + 1 == notated.size())
            o << "      <barline location=\"right\">\n        <bar-style>light-heavy</bar-style>\n"
                 "        <repeat direction=\"backward\" times=\"" << options.repeats << "\"/>\n      </barline>\n";
        o << "    </measure>\n";
    }
    o << "  </part>\n</score-partwise>\n";
    return o.str();
}
}
