#pragma once

// Argument parsing for "riffimport erzeugen". Header-only so tests can reach it without the executable.

#include <charconv>
#include <cmath>
#include <cstdint>
#include <string>
#include <system_error>
#include <vector>

namespace riff::cli
{
struct GenerateArgs
{
    std::string genre;
    std::string band;
    std::string profile = "privat/profile/profil.json";
    std::string target = "privat/erzeugt";
    int count = 1;
    std::uint64_t seed = 1;
    double signature = 1.0;
    double distance = 0.0;
    int type = -1;
    std::vector<std::string> unlock;
    int maxCopy = 5;
};

struct EvaluateArgs
{
    std::string corpus = "privat/korpus";
    std::string target = "privat/bewertung";
    int count = 20;
    int holdOutEvery = 4;
    double signature = 1.0;
    double distance = 0.0;
    std::uint64_t seed = 1;
};

namespace detail
{
inline bool parseInt (const std::string& s, long long& out)
{
    if (s.empty())
        return false;
    const auto r = std::from_chars (s.data(), s.data() + s.size(), out);
    return r.ec == std::errc() && r.ptr == s.data() + s.size();
}

inline bool parseDouble (const std::string& s, double& out)
{
    if (s.empty())
        return false;
    const auto r = std::from_chars (s.data(), s.data() + s.size(), out);
    return r.ec == std::errc() && r.ptr == s.data() + s.size() && std::isfinite (out);
}
}

/** args = everything after "erzeugen". On failure returns false and a German message naming the option. */
inline bool parseGenerateArgs (const std::vector<std::string>& args, GenerateArgs& out, std::string& error)
{
    out = GenerateArgs();
    std::vector<std::string> positional;
    for (std::size_t i = 0; i < args.size(); ++i)
    {
        const std::string& a = args[i];
        if (a.rfind ("--", 0) != 0)
        {
            positional.push_back (a);
            continue;
        }
        if (a != "--profil" && a != "--ziel" && a != "--anzahl" && a != "--seed" && a != "--staerke" && a != "--abstand"
            && a != "--art" && a != "--frei" && a != "--kopie")
        {
            error = "Unbekannte Option: " + a;
            return false;
        }
        if (i + 1 >= args.size())
        {
            error = "Option " + a + " braucht einen Wert";
            return false;
        }
        const std::string& v = args[++i];
        long long n = 0;
        double d = 0;
        if (a == "--profil")
            out.profile = v;
        else if (a == "--ziel")
            out.target = v;
        else if (a == "--anzahl")
        {
            if (! detail::parseInt (v, n) || n < 1 || n > 100)
            {
                error = "--anzahl: ganze Zahl von 1 bis 100 erwartet, bekommen: " + v;
                return false;
            }
            out.count = (int) n;
        }
        else if (a == "--seed")
        {
            if (! detail::parseInt (v, n) || n < 0)
            {
                error = "--seed: ganze Zahl ab 0 erwartet, bekommen: " + v;
                return false;
            }
            out.seed = (std::uint64_t) n;
        }
        else if (a == "--staerke")
        {
            if (! detail::parseDouble (v, d) || d < 0.0 || d > 2.0)
            {
                error = "--staerke: Zahl von 0 bis 2 erwartet, bekommen: " + v;
                return false;
            }
            out.signature = d;
        }
        else if (a == "--abstand")
        {
            if (! detail::parseDouble (v, d) || d < 0.0 || d > 1.0)
            {
                error = "--abstand: Zahl von 0 bis 1 erwartet, bekommen: " + v;
                return false;
            }
            out.distance = d;
        }
        else if (a == "--art")
        {
            if (! detail::parseInt (v, n) || n < 0 || n > 100000)
            {
                error = "--art: ganze Zahl ab 0 erwartet, bekommen: " + v;
                return false;
            }
            out.type = (int) n;
        }
        else if (a == "--kopie")
        {
            if (! detail::parseInt (v, n) || n < 1 || n > 1000)
            {
                error = "--kopie: ganze Zahl von 1 bis 1000 erwartet, bekommen: " + v;
                return false;
            }
            out.maxCopy = (int) n;
        }
        else // --frei
        {
            std::size_t start = 0;
            while (start <= v.size())
            {
                auto comma = v.find (',', start);
                if (comma == std::string::npos)
                    comma = v.size();
                const auto item = v.substr (start, comma - start);
                if (! item.empty())
                    out.unlock.push_back (item);
                start = comma + 1;
            }
            if (out.unlock.empty())
            {
                error = "--frei: mindestens ein Eintrag wie technik:t erwartet";
                return false;
            }
        }
    }
    if (positional.size() < 2)
    {
        error = positional.empty() ? "Genre und Band fehlen" : "Band fehlt";
        return false;
    }
    if (positional.size() > 2)
    {
        error = "Zu viele Angaben: " + positional[2];
        return false;
    }
    out.genre = positional[0];
    out.band = positional[1];
    return true;
}

/** args = everything after "bewerten": [korpus] [ziel] and options. On failure returns false and a German message naming the option. */
inline bool parseEvaluateArgs (const std::vector<std::string>& args, EvaluateArgs& out, std::string& error)
{
    out = EvaluateArgs();
    std::vector<std::string> positional;
    for (std::size_t i = 0; i < args.size(); ++i)
    {
        const std::string& a = args[i];
        if (a.rfind ("--", 0) != 0)
        {
            positional.push_back (a);
            continue;
        }
        if (a != "--anzahl" && a != "--zurueck" && a != "--staerke" && a != "--abstand" && a != "--seed")
        {
            error = "Unbekannte Option: " + a;
            return false;
        }
        if (i + 1 >= args.size())
        {
            error = "Option " + a + " braucht einen Wert";
            return false;
        }
        const std::string& v = args[++i];
        long long n = 0;
        double d = 0;
        if (a == "--anzahl")
        {
            if (! detail::parseInt (v, n) || n < 1 || n > 500)
            {
                error = "--anzahl: ganze Zahl von 1 bis 500 erwartet, bekommen: " + v;
                return false;
            }
            out.count = (int) n;
        }
        else if (a == "--zurueck")
        {
            if (! detail::parseInt (v, n) || n < 2 || n > 20)
            {
                error = "--zurueck: ganze Zahl von 2 bis 20 erwartet, bekommen: " + v;
                return false;
            }
            out.holdOutEvery = (int) n;
        }
        else if (a == "--staerke")
        {
            if (! detail::parseDouble (v, d) || d < 0.0 || d > 2.0)
            {
                error = "--staerke: Zahl von 0 bis 2 erwartet, bekommen: " + v;
                return false;
            }
            out.signature = d;
        }
        else if (a == "--abstand")
        {
            if (! detail::parseDouble (v, d) || d < 0.0 || d > 1.0)
            {
                error = "--abstand: Zahl von 0 bis 1 erwartet, bekommen: " + v;
                return false;
            }
            out.distance = d;
        }
        else // --seed
        {
            if (! detail::parseInt (v, n) || n < 0)
            {
                error = "--seed: ganze Zahl ab 0 erwartet, bekommen: " + v;
                return false;
            }
            out.seed = (std::uint64_t) n;
        }
    }
    if (positional.size() > 2)
    {
        error = "Zu viele Angaben: " + positional[2];
        return false;
    }
    if (! positional.empty())
        out.corpus = positional[0];
    if (positional.size() > 1)
        out.target = positional[1];
    return true;
}
}
