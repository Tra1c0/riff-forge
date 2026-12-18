#include "riffimport/Pdf.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <utility>

#include "miniz.h"

namespace riff::pdf
{
namespace
{
// ---------------------------------------------------------------------------
// Objects

struct Obj;
using Arr = std::vector<Obj>;
using Dict = std::vector<std::pair<std::string, Obj>>;

struct Obj
{
    enum class Kind { Null, Bool, Num, Str, Name, Array, Dictionary, Ref, Stream, Keyword };
    Kind kind = Kind::Null;
    bool b = false;
    double num = 0;
    std::string s;              // Str, Name, Keyword; raw (undecoded) data for Stream
    Arr arr;
    Dict dict;
    int refNum = 0;

    bool is (Kind k) const { return kind == k; }
    const Obj* get (std::string_view key) const
    {
        for (const auto& [k, v] : dict)
            if (k == key)
                return &v;
        return nullptr;
    }
};

const Obj kNull {};

// ---------------------------------------------------------------------------
// Lexer and parser

bool isWhite (unsigned char c) { return c == 0 || c == 9 || c == 10 || c == 12 || c == 13 || c == 32; }
bool isDelim (unsigned char c) { return std::strchr ("()<>[]{}/%", c) != nullptr && c != 0; }
bool isRegular (unsigned char c) { return ! isWhite (c) && ! isDelim (c); }

int hexValue (char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

class Parser
{
public:
    Parser (std::string_view data, std::size_t pos = 0) : d_ (data), p_ (pos) {}

    std::size_t pos() const { return p_; }
    void seek (std::size_t p) { p_ = std::min (p, d_.size()); }
    bool atEnd() { skipWhite(); return p_ >= d_.size(); }

    void skipWhite()
    {
        while (p_ < d_.size())
        {
            const auto c = static_cast<unsigned char> (d_[p_]);
            if (isWhite (c))
                ++p_;
            else if (c == '%')
                while (p_ < d_.size() && d_[p_] != '\n' && d_[p_] != '\r')
                    ++p_;
            else
                break;
        }
    }

    /** One object; integers followed by "gen R" become references when allowRefs. Keywords come back as Keyword. */
    Obj parse (bool allowRefs, int depth = 0)
    {
        Obj o;
        skipWhite();
        if (p_ >= d_.size() || depth > 64)
            return o;
        const char c = d_[p_];
        if (c == '/')
        {
            ++p_;
            o.kind = Obj::Kind::Name;
            while (p_ < d_.size() && isRegular (static_cast<unsigned char> (d_[p_])))
            {
                if (d_[p_] == '#' && p_ + 2 < d_.size() && hexValue (d_[p_ + 1]) >= 0 && hexValue (d_[p_ + 2]) >= 0)
                {
                    o.s += static_cast<char> (hexValue (d_[p_ + 1]) * 16 + hexValue (d_[p_ + 2]));
                    p_ += 3;
                }
                else
                    o.s += d_[p_++];
            }
            return o;
        }
        if (c == '(')
            return literalString();
        if (c == '<' && p_ + 1 < d_.size() && d_[p_ + 1] == '<')
        {
            p_ += 2;
            o.kind = Obj::Kind::Dictionary;
            for (;;)
            {
                skipWhite();
                if (p_ >= d_.size())
                    return o;
                if (d_.compare (p_, 2, ">>") == 0)
                {
                    p_ += 2;
                    break;
                }
                auto key = parse (false, depth + 1);
                if (! key.is (Obj::Kind::Name))
                {
                    if (key.is (Obj::Kind::Null) && p_ < d_.size() && ! isRegular (static_cast<unsigned char> (d_[p_])))
                        ++p_;           // stray delimiter: skip it rather than loop
                    continue;
                }
                o.dict.emplace_back (key.s, parse (allowRefs, depth + 1));
            }
            return o;
        }
        if (c == '<')
            return hexString();
        if (c == '[')
        {
            ++p_;
            o.kind = Obj::Kind::Array;
            for (;;)
            {
                skipWhite();
                if (p_ >= d_.size())
                    return o;
                if (d_[p_] == ']')
                {
                    ++p_;
                    break;
                }
                const auto before = p_;
                o.arr.push_back (parse (allowRefs, depth + 1));
                if (p_ == before)
                    ++p_;
            }
            return o;
        }
        if (c == ']' || c == '>' || c == ')' || c == '{' || c == '}')
        {
            ++p_;
            return o;
        }
        // Number or keyword.
        const auto start = p_;
        while (p_ < d_.size() && isRegular (static_cast<unsigned char> (d_[p_])))
            ++p_;
        const auto word = d_.substr (start, p_ - start);
        if (word.empty())
            return o;
        if (isNumber (word))
        {
            o.kind = Obj::Kind::Num;
            o.num = std::strtod (std::string (word).c_str(), nullptr);
            if (allowRefs && word.find ('.') == std::string_view::npos)
            {
                const auto save = p_;
                skipWhite();
                const auto genStart = p_;
                while (p_ < d_.size() && std::isdigit (static_cast<unsigned char> (d_[p_])))
                    ++p_;
                if (p_ > genStart)
                {
                    skipWhite();
                    if (p_ < d_.size() && d_[p_] == 'R' && (p_ + 1 >= d_.size() || ! isRegular (static_cast<unsigned char> (d_[p_ + 1]))))
                    {
                        ++p_;
                        o.kind = Obj::Kind::Ref;
                        o.refNum = static_cast<int> (o.num);
                        return o;
                    }
                }
                p_ = save;
            }
            return o;
        }
        if (word == "true" || word == "false")
        {
            o.kind = Obj::Kind::Bool;
            o.b = word == "true";
            return o;
        }
        if (word == "null")
            return o;
        o.kind = Obj::Kind::Keyword;
        o.s = std::string (word);
        return o;
    }

    /** Reads a keyword at the position, or returns empty. */
    std::string_view keyword()
    {
        skipWhite();
        const auto start = p_;
        while (p_ < d_.size() && isRegular (static_cast<unsigned char> (d_[p_])))
            ++p_;
        return d_.substr (start, p_ - start);
    }

private:
    static bool isNumber (std::string_view w)
    {
        bool digit = false;
        for (std::size_t i = 0; i < w.size(); ++i)
        {
            const char c = w[i];
            if (std::isdigit (static_cast<unsigned char> (c)))
                digit = true;
            else if (! ((c == '-' || c == '+') && i == 0) && c != '.')
                return false;
        }
        return digit;
    }

    Obj literalString()
    {
        Obj o;
        o.kind = Obj::Kind::Str;
        ++p_;
        int depth = 1;
        while (p_ < d_.size())
        {
            const char c = d_[p_++];
            if (c == '\\' && p_ < d_.size())
            {
                const char e = d_[p_++];
                switch (e)
                {
                    case 'n': o.s += '\n'; break;
                    case 'r': o.s += '\r'; break;
                    case 't': o.s += '\t'; break;
                    case 'b': o.s += '\b'; break;
                    case 'f': o.s += '\f'; break;
                    case '\r': if (p_ < d_.size() && d_[p_] == '\n') ++p_; break;
                    case '\n': break;
                    default:
                        if (e >= '0' && e <= '7')
                        {
                            int v = e - '0';
                            for (int k = 0; k < 2 && p_ < d_.size() && d_[p_] >= '0' && d_[p_] <= '7'; ++k)
                                v = v * 8 + (d_[p_++] - '0');
                            o.s += static_cast<char> (v & 0xff);
                        }
                        else
                            o.s += e;
                }
                continue;
            }
            if (c == '(')
                ++depth;
            else if (c == ')' && --depth == 0)
                break;
            o.s += c;
        }
        return o;
    }

    Obj hexString()
    {
        Obj o;
        o.kind = Obj::Kind::Str;
        ++p_;
        int high = -1;
        while (p_ < d_.size() && d_[p_] != '>')
        {
            const int v = hexValue (d_[p_++]);
            if (v < 0)
                continue;
            if (high < 0)
                high = v;
            else
            {
                o.s += static_cast<char> (high * 16 + v);
                high = -1;
            }
        }
        if (high >= 0)
            o.s += static_cast<char> (high * 16);
        ++p_;
        return o;
    }

    std::string_view d_;
    std::size_t p_ = 0;
};

// ---------------------------------------------------------------------------
// Matrix

struct Matrix
{
    double a = 1, b = 0, c = 0, d = 1, e = 0, f = 0;

    /** this applied first, then n. */
    Matrix then (const Matrix& n) const
    {
        return { a * n.a + b * n.c, a * n.b + b * n.d, c * n.a + d * n.c, c * n.b + d * n.d,
                 e * n.a + f * n.c + n.e, e * n.b + f * n.d + n.f };
    }
    Point apply (double x, double y) const { return { a * x + c * y + e, b * x + d * y + f }; }
    double scale() const { return std::sqrt (std::abs (a * d - b * c)); }
};

Matrix matrixFrom (const Obj& o)
{
    if (! o.is (Obj::Kind::Array) || o.arr.size() != 6)
        return {};
    std::array<double, 6> v {};
    for (std::size_t i = 0; i < 6; ++i)
        v[i] = o.arr[i].is (Obj::Kind::Num) ? o.arr[i].num : 0;
    return { v[0], v[1], v[2], v[3], v[4], v[5] };
}

// ---------------------------------------------------------------------------
// Text helpers

void appendUtf8 (std::string& out, std::uint32_t cp)
{
    if (cp < 0x80)
        out += static_cast<char> (cp);
    else if (cp < 0x800)
    {
        out += static_cast<char> (0xc0 | (cp >> 6));
        out += static_cast<char> (0x80 | (cp & 0x3f));
    }
    else if (cp < 0x10000)
    {
        out += static_cast<char> (0xe0 | (cp >> 12));
        out += static_cast<char> (0x80 | ((cp >> 6) & 0x3f));
        out += static_cast<char> (0x80 | (cp & 0x3f));
    }
    else
    {
        out += static_cast<char> (0xf0 | (cp >> 18));
        out += static_cast<char> (0x80 | ((cp >> 12) & 0x3f));
        out += static_cast<char> (0x80 | ((cp >> 6) & 0x3f));
        out += static_cast<char> (0x80 | (cp & 0x3f));
    }
}

/** UTF-16BE bytes to UTF-8. */
std::string utf16ToUtf8 (const std::string& bytes)
{
    std::string out;
    for (std::size_t i = 0; i + 1 < bytes.size(); i += 2)
    {
        std::uint32_t u = (static_cast<unsigned char> (bytes[i]) << 8) | static_cast<unsigned char> (bytes[i + 1]);
        if (u >= 0xd800 && u < 0xdc00 && i + 3 < bytes.size())
        {
            const std::uint32_t lo = (static_cast<unsigned char> (bytes[i + 2]) << 8) | static_cast<unsigned char> (bytes[i + 3]);
            u = 0x10000 + ((u - 0xd800) << 10) + (lo - 0xdc00);
            i += 2;
        }
        appendUtf8 (out, u);
    }
    return out;
}

std::uint32_t codeOf (const std::string& bytes)
{
    std::uint32_t v = 0;
    for (const char c : bytes)
        v = (v << 8) | static_cast<unsigned char> (c);
    return v;
}

struct Font
{
    std::string name;
    int codeBytes = 1;
    std::map<std::uint32_t, std::string> toUnicode;     // code -> UTF-8
    std::map<std::uint32_t, double> widths;             // code -> width in text space units (already / 1000 or FontMatrix)
    double defaultWidth = 0;

    std::string decode (const std::string& bytes, std::vector<std::uint32_t>& codes) const
    {
        std::string out;
        for (std::size_t i = 0; i + codeBytes <= bytes.size(); i += static_cast<std::size_t> (codeBytes))
        {
            const auto code = codeOf (bytes.substr (i, static_cast<std::size_t> (codeBytes)));
            codes.push_back (code);
            if (const auto it = toUnicode.find (code); it != toUnicode.end())
                out += it->second;
            else if (codeBytes == 1)
                appendUtf8 (out, code);
        }
        return out;
    }
    double width (std::uint32_t code) const
    {
        const auto it = widths.find (code);
        return it == widths.end() ? defaultWidth : it->second;
    }
};

/** Parses bfchar and bfrange sections of a ToUnicode CMap. */
void parseCMap (const std::string& text, Font& font)
{
    Parser p (text);
    std::vector<Obj> operands;
    while (! p.atEnd())
    {
        const auto before = p.pos();
        auto o = p.parse (false);
        if (p.pos() == before)
            p.seek (before + 1);
        if (! o.is (Obj::Kind::Keyword))
        {
            operands.push_back (std::move (o));
            continue;
        }
        if (o.s == "endbfchar")
        {
            for (std::size_t i = 0; i + 1 < operands.size(); i += 2)
                if (operands[i].is (Obj::Kind::Str) && operands[i + 1].is (Obj::Kind::Str))
                    font.toUnicode[codeOf (operands[i].s)] = utf16ToUtf8 (operands[i + 1].s);
        }
        else if (o.s == "endbfrange")
        {
            for (std::size_t i = 0; i + 2 < operands.size(); i += 3)
            {
                const auto& lo = operands[i];
                const auto& hi = operands[i + 1];
                const auto& dst = operands[i + 2];
                if (! lo.is (Obj::Kind::Str) || ! hi.is (Obj::Kind::Str))
                    continue;
                const auto from = codeOf (lo.s), to = codeOf (hi.s);
                if (to < from || to - from > 0xffff)
                    continue;
                for (std::uint32_t c = from; c <= to; ++c)
                {
                    if (dst.is (Obj::Kind::Array))
                    {
                        if (c - from < dst.arr.size() && dst.arr[c - from].is (Obj::Kind::Str))
                            font.toUnicode[c] = utf16ToUtf8 (dst.arr[c - from].s);
                    }
                    else if (dst.is (Obj::Kind::Str) && ! dst.s.empty())
                    {
                        auto bytes = dst.s;
                        auto last = static_cast<unsigned char> (bytes.back()) + (c - from);
                        bytes.back() = static_cast<char> (last & 0xff);
                        font.toUnicode[c] = utf16ToUtf8 (bytes);
                    }
                }
            }
        }
        if (o.s.starts_with ("end") || o.s.starts_with ("begin"))
            operands.clear();
    }
}

// ---------------------------------------------------------------------------
// File

class File
{
public:
    explicit File (const std::string& bytes) : data_ (bytes) {}

    bool open (std::string& error)
    {
        if (data_.compare (0, 5, "%PDF-") != 0 && data_.find ("%PDF-") > 1024)
        {
            error = "not a PDF file";
            return false;
        }
        if (! readXref())
            scanObjects();
        if (offsets_.empty())
        {
            error = "no objects found";
            return false;
        }
        if (! trailer_.is (Obj::Kind::Dictionary) || trailer_.get ("Root") == nullptr)
            findTrailer();
        const auto& root = resolve (trailer_.get ("Root") ? *trailer_.get ("Root") : kNull);
        if (! root.is (Obj::Kind::Dictionary))
        {
            error = "no document catalog";
            return false;
        }
        if (root.get ("Pages") == nullptr)
        {
            error = "no page tree";
            return false;
        }
        return true;
    }

    const Obj& root() { return resolve (trailer_.get ("Root") ? *trailer_.get ("Root") : kNull); }

    const Obj& resolve (const Obj& o, int depth = 0)
    {
        if (! o.is (Obj::Kind::Ref) || depth > 16)
            return o;
        return resolve (object (o.refNum), depth + 1);
    }

    const Obj& object (int num)
    {
        if (const auto it = cache_.find (num); it != cache_.end())
            return *it->second;
        auto slot = std::make_unique<Obj>();
        cache_[num] = nullptr;          // guards against cycles through /Length
        if (const auto it = offsets_.find (num); it != offsets_.end())
            *slot = load (it->second);
        auto* raw = slot.get();
        cache_[num] = std::move (slot);
        return *raw;
    }

    /** Decoded stream data; empty for unknown filters. */
    std::string decoded (const Obj& stream)
    {
        if (! stream.is (Obj::Kind::Stream))
            return {};
        std::vector<std::string> filters;
        if (const auto* f = stream.get ("Filter"))
        {
            const auto& r = resolve (*f);
            if (r.is (Obj::Kind::Name))
                filters.push_back (r.s);
            else if (r.is (Obj::Kind::Array))
                for (const auto& x : r.arr)
                    if (x.is (Obj::Kind::Name))
                        filters.push_back (x.s);
        }
        std::string data = stream.s;
        for (const auto& f : filters)
        {
            if (f != "FlateDecode" && f != "Fl")
                return {};
            std::size_t outLen = 0;
            void* out = tinfl_decompress_mem_to_heap (data.data(), data.size(), &outLen, TINFL_FLAG_PARSE_ZLIB_HEADER);
            if (out == nullptr)
                return {};
            data.assign (static_cast<const char*> (out), outLen);
            mz_free (out);
        }
        return data;
    }

private:
    bool readXref()
    {
        const auto sx = data_.rfind ("startxref");
        if (sx == std::string::npos)
            return false;
        Parser p (data_, sx + 9);
        auto off = p.parse (false);
        if (! off.is (Obj::Kind::Num))
            return false;
        std::set<std::size_t> seen;
        auto at = static_cast<std::size_t> (off.num);
        bool any = false;
        while (at < data_.size() && seen.insert (at).second)
        {
            Parser x (data_, at);
            if (x.keyword() != "xref")
                return any;         // cross-reference streams: the caller falls back to scanning
            for (;;)
            {
                const auto save = x.pos();
                auto first = x.parse (false);
                if (! first.is (Obj::Kind::Num))
                {
                    x.seek (save);
                    break;
                }
                auto count = x.parse (false);
                if (! count.is (Obj::Kind::Num))
                    return any;
                for (int i = 0; i < static_cast<int> (count.num); ++i)
                {
                    auto o = x.parse (false);
                    auto g = x.parse (false);
                    const auto type = x.keyword();
                    if (! o.is (Obj::Kind::Num) || ! g.is (Obj::Kind::Num))
                        return any;
                    const int num = static_cast<int> (first.num) + i;
                    if (type == "n" && ! offsets_.count (num))     // newer sections come first
                        offsets_[num] = static_cast<std::size_t> (o.num);
                }
                any = true;
            }
            if (x.keyword() != "trailer")
                return any;
            auto t = x.parse (true);
            if (! trailer_.is (Obj::Kind::Dictionary))
                trailer_ = t;
            const auto* prev = t.get ("Prev");
            if (prev == nullptr || ! prev->is (Obj::Kind::Num))
                break;
            at = static_cast<std::size_t> (prev->num);
        }
        // An xref table that points nowhere is worse than none.
        for (const auto& [num, offset] : offsets_)
            if (! startsObject (offset, num))
            {
                offsets_.clear();
                trailer_ = {};
                return false;
            }
        return any;
    }

    bool startsObject (std::size_t offset, int num)
    {
        Parser p (data_, offset);
        auto n = p.parse (false);
        auto g = p.parse (false);
        return n.is (Obj::Kind::Num) && static_cast<int> (n.num) == num && g.is (Obj::Kind::Num) && p.keyword() == "obj";
    }

    void scanObjects()
    {
        offsets_.clear();
        for (std::size_t at = data_.find (" obj"); at != std::string::npos; at = data_.find (" obj", at + 4))
        {
            // Walk back over "num gen".
            std::size_t i = at;
            auto backDigits = [&] {
                const auto end = i;
                while (i > 0 && std::isdigit (static_cast<unsigned char> (data_[i - 1])))
                    --i;
                return i < end;
            };
            if (! backDigits() || i == 0 || data_[i - 1] != ' ')
                continue;
            --i;
            if (! backDigits())
                continue;
            if (i > 0 && ! isWhite (static_cast<unsigned char> (data_[i - 1])))
                continue;
            const int num = std::atoi (data_.c_str() + i);
            offsets_[num] = i;          // later definitions win, as in incremental updates
        }
    }

    void findTrailer()
    {
        const auto t = data_.rfind ("trailer");
        if (t != std::string::npos)
        {
            Parser p (data_, t + 7);
            trailer_ = p.parse (true);
            if (trailer_.get ("Root") != nullptr)
                return;
        }
        for (const auto& [num, offset] : offsets_)
        {
            const auto& o = object (num);
            if (const auto* type = o.get ("Type"); type != nullptr && type->is (Obj::Kind::Name) && type->s == "Catalog")
            {
                trailer_ = {};
                trailer_.kind = Obj::Kind::Dictionary;
                Obj ref;
                ref.kind = Obj::Kind::Ref;
                ref.refNum = num;
                trailer_.dict.emplace_back ("Root", ref);
                return;
            }
        }
    }

    Obj load (std::size_t offset)
    {
        Parser p (data_, offset);
        p.parse (false);
        p.parse (false);
        if (p.keyword() != "obj")
            return {};
        auto o = p.parse (true);
        if (! o.is (Obj::Kind::Dictionary))
            return o;
        const auto save = p.pos();
        if (p.keyword() != "stream")
        {
            p.seek (save);
            return o;
        }
        auto start = p.pos();
        if (start < data_.size() && data_[start] == '\r')
            ++start;
        if (start < data_.size() && data_[start] == '\n')
            ++start;
        std::size_t length = std::string::npos;
        if (const auto* l = o.get ("Length"))
        {
            const auto& r = resolve (*l);
            if (r.is (Obj::Kind::Num) && r.num >= 0)
                length = static_cast<std::size_t> (r.num);
        }
        if (length == std::string::npos || start + length > data_.size()
            || data_.compare (start + length, std::min<std::size_t> (12, data_.size() - start - length), "")
                   && data_.find ("endstream", start + length) > start + length + 4)
        {
            const auto end = data_.find ("endstream", start);
            length = end == std::string::npos ? data_.size() - start : end - start;
            while (length > 0 && (data_[start + length - 1] == '\n' || data_[start + length - 1] == '\r'))
                --length;
        }
        o.kind = Obj::Kind::Stream;
        o.s = data_.substr (start, length);
        return o;
    }

    const std::string& data_;
    std::map<int, std::size_t> offsets_;
    std::map<int, std::unique_ptr<Obj>> cache_;
    Obj trailer_;
};

// ---------------------------------------------------------------------------
// Content interpreter

struct GState
{
    Matrix ctm;
    double lineWidth = 1;
    const Font* font = nullptr;
    double fontSize = 0;
    double charSpacing = 0, wordSpacing = 0, hScale = 1, leading = 0, rise = 0;
};

class Interpreter
{
public:
    Interpreter (File& file, Page& page, double pageTop) : file_ (file), page_ (page), top_ (pageTop) {}

    void run (const std::string& content, const Obj& resources, const Matrix& base, int depth)
    {
        if (depth > 24)
            return;
        GState gs;
        gs.ctm = base;
        std::vector<GState> stack;
        Matrix tm, tlm;
        std::vector<Subpath> path;
        Point current;
        std::vector<Obj> ops;

        Parser p (content);
        while (! p.atEnd())
        {
            const auto before = p.pos();
            auto o = p.parse (false);
            if (p.pos() == before)
            {
                p.seek (before + 1);
                continue;
            }
            if (! o.is (Obj::Kind::Keyword))
            {
                ops.push_back (std::move (o));
                if (ops.size() > 4096)
                    ops.clear();
                continue;
            }
            const auto& op = o.s;
            auto num = [&] (std::size_t i) {
                return i < ops.size() && ops[i].is (Obj::Kind::Num) ? ops[i].num : 0.0;
            };
            auto addPoint = [&] (double x, double y, bool control) {
                if (path.empty())
                    path.emplace_back();
                const auto pt = gs.ctm.apply (x, y);
                path.back().points.push_back ({ pt.x, top_ - pt.y });
                path.back().control.push_back (control);
            };
            auto paint = [&] (Paint how, bool close) {
                if (close && ! path.empty())
                    path.back().closed = true;
                Shape s;
                for (auto& sp : path)
                    if (! sp.points.empty())
                        s.subpaths.push_back (std::move (sp));
                s.paint = how;
                s.lineWidth = gs.lineWidth * gs.ctm.scale();
                s.curves = curves_;
                if (! s.subpaths.empty())
                    page_.shapes.push_back (std::move (s));
                path.clear();
                curves_ = 0;
            };

            if (op == "q")
                stack.push_back (gs);
            else if (op == "Q")
            {
                if (! stack.empty())
                {
                    gs = stack.back();
                    stack.pop_back();
                }
            }
            else if (op == "cm" && ops.size() >= 6)
                gs.ctm = Matrix { num (0), num (1), num (2), num (3), num (4), num (5) }.then (gs.ctm);
            else if (op == "w")
                gs.lineWidth = num (0);
            else if (op == "m")
            {
                path.emplace_back();
                current = { num (0), num (1) };
                addPoint (current.x, current.y, false);
            }
            else if (op == "l")
            {
                current = { num (0), num (1) };
                addPoint (current.x, current.y, false);
            }
            else if (op == "c" || op == "v" || op == "y")
            {
                if (op == "c")
                {
                    addPoint (num (0), num (1), true);
                    addPoint (num (2), num (3), true);
                    current = { num (4), num (5) };
                }
                else if (op == "v")
                {
                    addPoint (current.x, current.y, true);
                    addPoint (num (0), num (1), true);
                    current = { num (2), num (3) };
                }
                else
                {
                    addPoint (num (0), num (1), true);
                    addPoint (num (2), num (3), true);
                    current = { num (2), num (3) };
                }
                addPoint (current.x, current.y, false);
                ++curves_;
            }
            else if (op == "h")
            {
                if (! path.empty())
                    path.back().closed = true;
            }
            else if (op == "re")
            {
                const double x = num (0), y = num (1), w = num (2), h = num (3);
                path.emplace_back();
                addPoint (x, y, false);
                addPoint (x + w, y, false);
                addPoint (x + w, y + h, false);
                addPoint (x, y + h, false);
                path.back().closed = true;
                current = { x, y };
            }
            else if (op == "S")
                paint (Paint::Stroke, false);
            else if (op == "s")
                paint (Paint::Stroke, true);
            else if (op == "f" || op == "F" || op == "f*")
                paint (Paint::Fill, true);
            else if (op == "B" || op == "B*")
                paint (Paint::FillStroke, false);
            else if (op == "b" || op == "b*")
                paint (Paint::FillStroke, true);
            else if (op == "n")
            {
                path.clear();
                curves_ = 0;
            }
            else if (op == "BT")
                tm = tlm = {};
            else if (op == "Tf" && ops.size() >= 2)
            {
                gs.font = font (resources, ops[0].is (Obj::Kind::Name) ? ops[0].s : std::string {});
                gs.fontSize = num (1);
            }
            else if (op == "Tc")
                gs.charSpacing = num (0);
            else if (op == "Tw")
                gs.wordSpacing = num (0);
            else if (op == "Tz")
                gs.hScale = num (0) / 100.0;
            else if (op == "TL")
                gs.leading = num (0);
            else if (op == "Ts")
                gs.rise = num (0);
            else if (op == "Td" || op == "TD")
            {
                if (op == "TD")
                    gs.leading = -num (1);
                tlm = Matrix { 1, 0, 0, 1, num (0), num (1) }.then (tlm);
                tm = tlm;
            }
            else if (op == "Tm" && ops.size() >= 6)
                tm = tlm = Matrix { num (0), num (1), num (2), num (3), num (4), num (5) };
            else if (op == "T*")
            {
                tlm = Matrix { 1, 0, 0, 1, 0, -gs.leading }.then (tlm);
                tm = tlm;
            }
            else if (op == "Tj" || op == "'" || op == "\"")
            {
                if (op != "Tj")
                {
                    if (op == "\"")
                    {
                        gs.wordSpacing = num (0);
                        gs.charSpacing = num (1);
                    }
                    tlm = Matrix { 1, 0, 0, 1, 0, -gs.leading }.then (tlm);
                    tm = tlm;
                }
                if (! ops.empty() && ops.back().is (Obj::Kind::Str))
                    show ({ ops.back() }, gs, tm);
            }
            else if (op == "TJ")
            {
                if (! ops.empty() && ops.back().is (Obj::Kind::Array))
                    show (ops.back().arr, gs, tm);
            }
            else if (op == "Do" && ! ops.empty() && ops[0].is (Obj::Kind::Name))
                doXObject (resources, ops[0].s, gs, depth);
            else if (op == "BI")
                skipInlineImage (p);
            ops.clear();
        }
    }

private:
    void show (const Arr& items, const GState& gs, Matrix& tm)
    {
        if (gs.font == nullptr)
            return;
        TextRun run;
        const auto trm = Matrix { gs.fontSize * gs.hScale, 0, 0, gs.fontSize, 0, gs.rise }.then (tm).then (gs.ctm);
        const auto origin = trm.apply (0, 0);
        run.x = origin.x;
        run.y = top_ - origin.y;
        run.size = gs.fontSize * std::hypot (tm.then (gs.ctm).c, tm.then (gs.ctm).d);
        run.font = gs.font->name;
        for (const auto& item : items)
        {
            if (item.is (Obj::Kind::Num))
            {
                const double tx = -item.num / 1000.0 * gs.fontSize * gs.hScale;
                tm = Matrix { 1, 0, 0, 1, tx, 0 }.then (tm);
                continue;
            }
            if (! item.is (Obj::Kind::Str))
                continue;
            std::vector<std::uint32_t> codes;
            run.text += gs.font->decode (item.s, codes);
            for (const auto code : codes)
            {
                double tx = gs.font->width (code) * gs.fontSize + gs.charSpacing;
                if (gs.font->codeBytes == 1 && code == 32)
                    tx += gs.wordSpacing;
                tm = Matrix { 1, 0, 0, 1, tx * gs.hScale, 0 }.then (tm);
            }
        }
        if (! run.text.empty())
            page_.texts.push_back (std::move (run));
    }

    void doXObject (const Obj& resources, const std::string& name, const GState& gs, int depth)
    {
        const auto* xobjects = resources.get ("XObject");
        if (xobjects == nullptr)
            return;
        const auto* ref = file_.resolve (*xobjects).get (name);
        if (ref == nullptr)
            return;
        const auto& x = file_.resolve (*ref);
        const auto* subtype = x.get ("Subtype");
        if (! x.is (Obj::Kind::Stream) || subtype == nullptr || subtype->s != "Form")
            return;
        const int id = ref->is (Obj::Kind::Ref) ? ref->refNum : -1;
        if (id >= 0 && ! active_.insert (id).second)
            return;         // a form that draws itself
        Matrix m;
        if (const auto* mo = x.get ("Matrix"))
            m = matrixFrom (file_.resolve (*mo));
        const auto* res = x.get ("Resources");
        run (file_.decoded (x), res ? file_.resolve (*res) : resources, m.then (gs.ctm), depth + 1);
        if (id >= 0)
            active_.erase (id);
    }

    const Font* font (const Obj& resources, const std::string& name)
    {
        const auto* fonts = resources.get ("Font");
        if (fonts == nullptr)
            return nullptr;
        const auto* ref = file_.resolve (*fonts).get (name);
        if (ref == nullptr)
            return nullptr;
        const int key = ref->is (Obj::Kind::Ref) ? ref->refNum : -1 - static_cast<int> (fontsByName_.size());
        if (key >= 0)
            if (const auto it = fonts_.find (key); it != fonts_.end())
                return it->second.get();
        auto f = std::make_unique<Font>();
        const auto& fd = file_.resolve (*ref);
        f->name = name;
        if (const auto* base = fd.get ("BaseFont"); base != nullptr && base->is (Obj::Kind::Name))
            f->name = base->s;
        const auto* subtype = fd.get ("Subtype");
        const std::string kind = subtype != nullptr ? subtype->s : std::string {};
        if (kind == "Type0")
        {
            f->codeBytes = 2;
            f->defaultWidth = 1.0;
            if (const auto* desc = fd.get ("DescendantFonts"))
            {
                const auto& arr = file_.resolve (*desc);
                if (arr.is (Obj::Kind::Array) && ! arr.arr.empty())
                {
                    const auto& cid = file_.resolve (arr.arr[0]);
                    if (const auto* dw = cid.get ("DW"))
                        f->defaultWidth = file_.resolve (*dw).num / 1000.0;
                    if (const auto* w = cid.get ("W"))
                        cidWidths (file_.resolve (*w), *f);
                }
            }
        }
        else
        {
            double scale = 0.001;
            if (kind == "Type3")
                if (const auto* fm = fd.get ("FontMatrix"))
                    scale = std::abs (matrixFrom (file_.resolve (*fm)).a);
            int first = 0;
            if (const auto* fc = fd.get ("FirstChar"))
                first = static_cast<int> (file_.resolve (*fc).num);
            if (const auto* w = fd.get ("Widths"))
            {
                const auto& arr = file_.resolve (*w);
                for (std::size_t i = 0; i < arr.arr.size(); ++i)
                    f->widths[static_cast<std::uint32_t> (first + static_cast<int> (i))] = file_.resolve (arr.arr[i]).num * scale;
            }
        }
        if (const auto* tu = fd.get ("ToUnicode"))
            parseCMap (file_.decoded (file_.resolve (*tu)), *f);
        auto* raw = f.get();
        if (key >= 0)
            fonts_[key] = std::move (f);
        else
            fontsByName_.push_back (std::move (f));
        return raw;
    }

    void cidWidths (const Obj& w, Font& f)
    {
        for (std::size_t i = 0; i + 1 < w.arr.size();)
        {
            const auto first = static_cast<std::uint32_t> (file_.resolve (w.arr[i]).num);
            const auto& next = file_.resolve (w.arr[i + 1]);
            if (next.is (Obj::Kind::Array))
            {
                for (std::size_t k = 0; k < next.arr.size(); ++k)
                    f.widths[first + static_cast<std::uint32_t> (k)] = file_.resolve (next.arr[k]).num / 1000.0;
                i += 2;
            }
            else if (i + 2 < w.arr.size())
            {
                const auto last = static_cast<std::uint32_t> (next.num);
                const double width = file_.resolve (w.arr[i + 2]).num / 1000.0;
                for (auto c = first; c <= last && c - first < 0x10000; ++c)
                    f.widths[c] = width;
                i += 3;
            }
            else
                break;
        }
    }

    static void skipInlineImage (Parser& p)
    {
        // Skips the image dictionary and data up to a whitespace-delimited "EI".
        while (! p.atEnd())
        {
            const auto before = p.pos();
            auto o = p.parse (false);
            if (p.pos() == before)
                p.seek (before + 1);
            if (o.is (Obj::Kind::Keyword) && o.s == "ID")
                break;
        }
        (void) p;
    }

    File& file_;
    Page& page_;
    double top_ = 0;
    int curves_ = 0;
    std::map<int, std::unique_ptr<Font>> fonts_;
    std::vector<std::unique_ptr<Font>> fontsByName_;
    std::set<int> active_;
};

void collectPages (File& file, const Obj& node, Obj resources, Obj mediaBox, std::vector<std::pair<Obj, std::pair<Obj, Obj>>>& out,
                   std::set<const Obj*>& seen, int depth)
{
    if (depth > 32 || ! seen.insert (&node).second)
        return;
    if (const auto* r = node.get ("Resources"))
        resources = file.resolve (*r);
    if (const auto* m = node.get ("MediaBox"))
        mediaBox = file.resolve (*m);
    const auto* type = node.get ("Type");
    const auto* kids = node.get ("Kids");
    if (kids != nullptr && (type == nullptr || type->s != "Page"))
    {
        const auto& arr = file.resolve (*kids);
        for (const auto& k : arr.arr)
            collectPages (file, file.resolve (k), resources, mediaBox, out, seen, depth + 1);
        return;
    }
    out.push_back ({ node, { resources, mediaBox } });
}
}

std::optional<Document> read (const std::string& bytes, std::string& error)
{
    try
    {
        File file (bytes);
        if (! file.open (error))
            return std::nullopt;
        const auto& pages = file.resolve (*file.root().get ("Pages"));
        std::vector<std::pair<Obj, std::pair<Obj, Obj>>> list;
        std::set<const Obj*> seen;
        collectPages (file, pages, {}, {}, list, seen, 0);
        Document doc;
        for (const auto& [node, inherited] : list)
        {
            const auto& [resources, mediaBox] = inherited;
            Page page;
            double x0 = 0, y0 = 0, x1 = 612, y1 = 792;
            if (mediaBox.is (Obj::Kind::Array) && mediaBox.arr.size() == 4)
            {
                x0 = file.resolve (mediaBox.arr[0]).num;
                y0 = file.resolve (mediaBox.arr[1]).num;
                x1 = file.resolve (mediaBox.arr[2]).num;
                y1 = file.resolve (mediaBox.arr[3]).num;
            }
            page.width = x1 - x0;
            page.height = y1 - y0;
            std::string content;
            if (const auto* c = node.get ("Contents"))
            {
                const auto& co = file.resolve (*c);
                if (co.is (Obj::Kind::Array))
                    for (const auto& part : co.arr)
                        content += file.decoded (file.resolve (part)) + "\n";
                else
                    content = file.decoded (co);
            }
            Interpreter in (file, page, y1);
            in.run (content, resources, Matrix { 1, 0, 0, 1, -x0, 0 }, 0);
            doc.pages.push_back (std::move (page));
        }
        if (doc.pages.empty())
        {
            error = "no pages";
            return std::nullopt;
        }
        return doc;
    }
    catch (const std::exception& e)
    {
        error = std::string ("unexpected failure: ") + e.what();
    }
    catch (...)
    {
        error = "unexpected failure";
    }
    return std::nullopt;
}
}
