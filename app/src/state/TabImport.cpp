#include "state/TabImport.h"

#include "riffcore/RiffText.h"

#include <algorithm>

namespace riffapp
{
namespace
{
constexpr std::size_t kMaxListedErrors = 8;

TabImport failure (std::string error)
{
    TabImport r;
    r.error = std::move (error);
    return r;
}
}

TabImport importTabPdf (const std::string& bytes)
{
    std::string reason;
    const auto doc = riff::pdf::read (bytes, reason);
    if (! doc)
        return failure ("Das ist kein lesbares PDF" + (reason.empty() ? std::string() : " (" + reason + ")") + ".");
    std::vector<riff::import::Issue> fatal;
    auto song = riff::import::readSongsterr (*doc, fatal);
    if (! song)
    {
        std::string text;
        for (const auto& f : fatal)
            text += (text.empty() ? "" : "\n") + f.message;
        return failure (text.empty() ? "In dem PDF wurde keine Tabulatur gefunden." : text);
    }
    if (song->riff.bars.empty())
        return failure ("In dem PDF wurde keine Tabulatur gefunden.");
    TabImport r;
    r.song = std::move (*song);
    return r;
}

TabImport importTabRiffText (std::string_view text, const std::string& title)
{
    std::vector<riff::RiffTextError> errors;
    auto riff = riff::parseRiffText (text, errors);
    if (! riff)
    {
        std::string out = "Der Text ist kein gültiges RiffText:";
        for (std::size_t i = 0; i < std::min (errors.size(), kMaxListedErrors); ++i)
            out += "\n" + (errors[i].line > 0 ? "Zeile " + std::to_string (errors[i].line) + ": " : std::string()) + errors[i].message;
        if (errors.size() > kMaxListedErrors)
            out += "\nund " + std::to_string (errors.size() - kMaxListedErrors) + " weitere Fehler";
        return failure (out);
    }
    if (riff->bars.empty())
        return failure ("Der Text enthält keinen Takt.");
    TabImport r;
    r.song.emplace();
    r.song->title = title;
    r.song->riff = std::move (*riff);
    return r;
}

std::string issueText (const riff::import::Issue& i)
{
    std::string out;
    if (i.bar > 0)
        out = "Takt " + std::to_string (i.bar);
    if (i.string > 0)
        out += (out.empty() ? "" : ", ") + std::string ("Saite ") + std::to_string (i.string);
    return out.empty() ? i.message : out + ": " + i.message;
}
}
