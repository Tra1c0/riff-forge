#include "riffcore/Preset.h"

#include <algorithm>
#include <set>

#include "riffcore/Legacy.h"

namespace riff
{
namespace
{
using Errors = std::vector<LoadError>;

void err (Errors& e, const std::string& path, const std::string& msg) { e.push_back ({ path, msg }); }

std::string sub (const std::string& base, const std::string& key) { return base.empty() ? key : base + "." + key; }

bool isIdent (const std::string& s)
{
    return ! s.empty() && std::all_of (s.begin(), s.end(), [] (char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'; });
}

/** { "value": ..., "source": ..., ["basis"], ["note"] }. Checks source and basis; returns the value or nullptr. */
struct ValueObj { const Json* value = nullptr; std::string source, basis, note; };

bool readValueObj (const Json& j, const std::string& path, const SourceRegistry& reg, Errors& errors, ValueObj& out)
{
    if (! j.is_object())
    {
        err (errors, path, "expected object with value and source");
        return false;
    }
    bool ok = true;
    for (auto it = j.begin(); it != j.end(); ++it)
        if (it.key() != "value" && it.key() != "source" && it.key() != "basis" && it.key() != "note")
        {
            err (errors, sub (path, it.key()), "unknown key");
            ok = false;
        }
    if (! j.contains ("value"))
    {
        err (errors, path, "missing value");
        ok = false;
    }
    else
        out.value = &j.at ("value");

    if (! j.contains ("source") || ! j.at ("source").is_string() || ! reg.known (j.at ("source").get<std::string>()))
    {
        err (errors, path, "missing or unknown source");
        ok = false;
    }
    else
        out.source = j.at ("source").get<std::string>();

    if (j.contains ("basis"))
    {
        if (! j.at ("basis").is_string() || ! reg.known (j.at ("basis").get<std::string>()))
        {
            err (errors, path, "unknown basis");
            ok = false;
        }
        else
            out.basis = j.at ("basis").get<std::string>();
    }
    if (j.contains ("note"))
    {
        if (! j.at ("note").is_string())
        {
            err (errors, path, "note must be text");
            ok = false;
        }
        else
            out.note = j.at ("note").get<std::string>();
    }
    return ok;
}

bool readNumber (const Json& v, double& out)
{
    if (! v.is_number())
        return false;
    out = v.get<double>();
    return true;
}

bool readRange (const Json& v, const std::string& path, Errors& errors, double& lo, double& hi)
{
    if (! v.is_array() || v.size() != 2 || ! readNumber (v[0], lo) || ! readNumber (v[1], hi))
    {
        err (errors, path, "expected [lo, hi] of numbers");
        return false;
    }
    if (lo > hi)
    {
        err (errors, path, "lo must be <= hi");
        return false;
    }
    return true;
}

void setPath (Json& root, const std::string& path, const Json& value)
{
    Json* cur = &root;
    size_t pos = 0;
    for (;;)
    {
        const auto dot = path.find ('.', pos);
        if (dot == std::string::npos)
        {
            (*cur)[path.substr (pos)] = value;
            return;
        }
        cur = &(*cur)[path.substr (pos, dot - pos)];
        pos = dot + 1;
    }
}

void loadParams (const Json& j, const SourceRegistry& reg, Preset& p, Errors& errors)
{
    const std::string base = "params";
    if (! j.is_object())
    {
        err (errors, base, "expected object");
        return;
    }
    const auto known = flatten (toJson (Params {}));
    Json merged = toJson (Params {});
    bool ok = true;
    for (auto it = j.begin(); it != j.end(); ++it)
    {
        const auto path = sub (base, it.key());
        ValueObj vo;
        if (! known.count (it.key()))
        {
            err (errors, path, "unknown parameter path");
            ok = false;
            continue;
        }
        if (! readValueObj (it.value(), path, reg, errors, vo))
        {
            ok = false;
            continue;
        }
        setPath (merged, it.key(), *vo.value);
        p.provenance[it.key()] = vo.source;
        if (! vo.basis.empty()) p.basis[it.key()] = vo.basis;
        if (! vo.note.empty()) p.notes[it.key()] = vo.note;
    }
    if (! ok)
        return;

    Params params;
    std::vector<JsonError> jerrs;
    if (! fromJson (merged, params, jerrs))
    {
        for (const auto& e : jerrs)
            err (errors, sub (base, e.path), e.message);
        return;
    }
    for (const auto& issue : validate (params))
        err (errors, sub (base, issue.path), issue.message);
    p.defaults = params;
}

void loadWeights (const Json& j, const SourceRegistry& reg, Preset& p, Errors& errors)
{
    const std::string base = "riffTypeWeights";
    if (! j.is_object())
    {
        err (errors, base, "expected object");
        return;
    }
    bool anyPositive = false;
    for (auto fi = j.begin(); fi != j.end(); ++fi)
    {
        const auto fpath = sub (base, fi.key());
        const auto feel = enumFromName<Feel> (fi.key());
        if (! feel)
        {
            err (errors, fpath, "unknown feel");
            continue;
        }
        if (! fi.value().is_object())
        {
            err (errors, fpath, "expected object");
            continue;
        }
        for (auto ti = fi.value().begin(); ti != fi.value().end(); ++ti)
        {
            const auto tpath = sub (fpath, ti.key());
            const auto type = enumFromName<RiffType> (ti.key());
            ValueObj vo;
            if (! type) { err (errors, tpath, "unknown riff type"); continue; }
            if (! readValueObj (ti.value(), tpath, reg, errors, vo)) continue;
            if (! vo.value->is_number_integer() || vo.value->get<int>() < 0)
            {
                err (errors, tpath, "weight must be an integer >= 0");
                continue;
            }
            const int w = vo.value->get<int>();
            p.riffTypeWeights[*feel][*type] = w;
            p.provenance[tpath] = vo.source;
            anyPositive = anyPositive || w > 0;
        }
    }
    if (! anyPositive)
        err (errors, base, "at least one riff type weight must be > 0");
}

void loadSchemaWeights (const Json& j, const SourceRegistry& reg, Preset& p, Errors& errors)
{
    const std::string base = "schemaWeights";
    if (! j.is_object())
    {
        err (errors, base, "expected object");
        return;
    }
    for (auto it = j.begin(); it != j.end(); ++it)
    {
        const auto path = sub (base, it.key());
        const auto schema = enumFromName<Schema> (it.key());
        ValueObj vo;
        if (! schema) { err (errors, path, "unknown schema"); continue; }
        if (! readValueObj (it.value(), path, reg, errors, vo)) continue;
        if (! vo.value->is_number_integer() || vo.value->get<int>() < 0)
        {
            err (errors, path, "weight must be an integer >= 0");
            continue;
        }
        p.schemaWeights[*schema] = vo.value->get<int>();
        p.provenance[path] = vo.source;
    }
}

void loadCells (const Json& j, const SourceRegistry& reg, Preset& p, Errors& errors)
{
    const std::string base = "cells";
    if (! j.is_array() || j.empty())
    {
        err (errors, base, "at least one cell required");
        return;
    }
    static const std::set<std::string> classes { "", "straight", "gallop", "tremolo", "break", "long", "sync" };
    for (size_t i = 0; i < j.size(); ++i)
    {
        const auto path = base + "[" + std::to_string (i) + "]";
        const auto& c = j[i];
        if (! c.is_object()) { err (errors, path, "expected object"); continue; }
        for (auto it = c.begin(); it != c.end(); ++it)
            if (const auto& k = it.key(); k != "id" && k != "tokens" && k != "types" && k != "class"
                                          && k != "weight" && k != "source")
                err (errors, sub (path, k), "unknown key");

        CellDef cell;
        bool ok = true;
        if (! c.contains ("id") || ! c.at ("id").is_string() || ! isIdent (c.at ("id").get<std::string>()))
        {
            err (errors, sub (path, "id"), "id must match [a-z0-9-]+");
            ok = false;
        }
        else
            cell.id = c.at ("id").get<std::string>();

        if (! c.contains ("source") || ! c.at ("source").is_string() || ! reg.known (c.at ("source").get<std::string>()))
        {
            err (errors, path, "missing or unknown source");
            ok = false;
        }
        else
            cell.source = c.at ("source").get<std::string>();

        if (! c.contains ("tokens") || ! c.at ("tokens").is_array())
        {
            err (errors, sub (path, "tokens"), "expected array of tokens");
            ok = false;
        }
        else
        {
            const auto& toks = c.at ("tokens");
            for (size_t t = 0; t < toks.size(); ++t)
            {
                const auto tpath = sub (path, "tokens") + "[" + std::to_string (t) + "]";
                std::optional<CellElem> e;
                if (toks[t].is_string())
                    e = parseCellToken (toks[t].get<std::string>());
                if (! e) { err (errors, tpath, "invalid cell token"); ok = false; continue; }
                cell.elems.push_back (*e);
            }
            if (ok && cell.shortestNote() == 0)
            {
                err (errors, sub (path, "tokens"), "cell needs at least one sounding element");
                ok = false;
            }
        }

        if (c.contains ("types"))
        {
            if (! c.at ("types").is_array()) { err (errors, sub (path, "types"), "expected array"); ok = false; }
            else
                for (size_t t = 0; t < c.at ("types").size(); ++t)
                {
                    const auto& tj = c.at ("types")[t];
                    const auto type = tj.is_string() ? enumFromName<RiffType> (tj.get<std::string>()) : std::nullopt;
                    if (! type)
                    {
                        err (errors, sub (path, "types") + "[" + std::to_string (t) + "]", "unknown riff type");
                        ok = false;
                    }
                    else
                        cell.types.push_back (*type);
                }
        }
        if (c.contains ("class"))
        {
            if (! c.at ("class").is_string() || ! classes.count (c.at ("class").get<std::string>()))
            {
                err (errors, sub (path, "class"), "unknown cell class");
                ok = false;
            }
            else
                cell.cls = c.at ("class").get<std::string>();
        }
        if (c.contains ("weight"))
        {
            if (! c.at ("weight").is_number_integer() || c.at ("weight").get<int>() < 0)
            {
                err (errors, sub (path, "weight"), "weight must be an integer >= 0");
                ok = false;
            }
            else
                cell.weight = c.at ("weight").get<int>();
        }
        if (ok)
            p.cells.push_back (std::move (cell));
    }
}

void loadTargets (const Json& j, const SourceRegistry& reg, Preset& p, Errors& errors)
{
    const std::string base = "targets";
    if (! j.is_object()) { err (errors, base, "expected object"); return; }
    for (auto it = j.begin(); it != j.end(); ++it)
    {
        const auto path = sub (base, it.key());
        Range* r = nullptr;
        if (it.key() == "lhlPerBar") r = &p.targets.lhlPerBar;
        else if (it.key() == "wnbd") r = &p.targets.wnbd;
        else if (it.key() == "ioiEntropy") r = &p.targets.ioiEntropy;
        else if (it.key() == "pitchClassEntropy") r = &p.targets.pitchClassEntropy;
        else if (it.key() == "grooveConsistency") r = &p.targets.grooveConsistency;
        else if (it.key() == "playabilityCostPerNote") r = &p.targets.playabilityCostPerNote;
        if (! r) { err (errors, path, "unknown target"); continue; }
        ValueObj vo;
        double lo = 0, hi = 0;
        if (! readValueObj (it.value(), path, reg, errors, vo)) continue;
        if (! readRange (*vo.value, path, errors, lo, hi)) continue;
        *r = { lo, hi, vo.source, true };
    }
}

void loadTempo (const Json& j, const SourceRegistry& reg, Preset& p, Errors& errors)
{
    const std::string path = "tempoRange";
    ValueObj vo;
    double lo = 0, hi = 0;
    if (! readValueObj (j, path, reg, errors, vo) || ! readRange (*vo.value, path, errors, lo, hi))
        return;
    if (lo < 1 || hi > 1000 || lo != static_cast<int> (lo) || hi != static_cast<int> (hi))
    {
        err (errors, path, "tempo must be whole BPM in 1..1000");
        return;
    }
    p.tempoLo = static_cast<int> (lo);
    p.tempoHi = static_cast<int> (hi);
    p.tempoSource = vo.source;
}
}

bool SourceRegistry::known (std::string_view key) const
{
    if (key == "PRAXIS" || key == "PRAXIS-REF" || key == "DEF")
        return true;
    return entries.find (std::string (key)) != entries.end();
}

std::optional<SourceRegistry> loadSources (const Json& j, Errors& errors)
{
    const auto before = errors.size();
    if (! j.is_object()) { err (errors, "", "not a JSON object"); return std::nullopt; }
    if (! j.contains ("format") || j.at ("format") != "riff-forge-sources")
        err (errors, "format", "expected \"riff-forge-sources\"");
    if (! j.contains ("version") || j.at ("version") != 1)
        err (errors, "version", "unsupported version");
    SourceRegistry reg;
    if (! j.contains ("sources") || ! j.at ("sources").is_array())
        err (errors, "sources", "expected array");
    else
        for (size_t i = 0; i < j.at ("sources").size(); ++i)
        {
            const auto path = "sources[" + std::to_string (i) + "]";
            const auto& s = j.at ("sources")[i];
            SourceInfo info;
            bool ok = s.is_object();
            for (const char* k : { "key", "citation", "url", "carries" })
                if (! ok || ! s.contains (k) || ! s.at (k).is_string())
                {
                    err (errors, sub (path, k), "expected text");
                    ok = false;
                }
            if (! ok) continue;
            info = { s.at ("key"), s.at ("citation"), s.at ("url"), s.at ("carries") };
            if (info.key.empty() || info.key == "PRAXIS" || info.key == "PRAXIS-REF" || info.key == "DEF"
                || reg.entries.count (info.key))
            {
                err (errors, sub (path, "key"), "empty, reserved or duplicate key");
                continue;
            }
            reg.entries[info.key] = info;
        }
    if (errors.size() != before)
        return std::nullopt;
    return reg;
}

std::string Preset::sourceOf (std::string_view paramPath) const
{
    const auto it = provenance.find (std::string (paramPath));
    return it == provenance.end() ? "PRAXIS" : it->second;
}

std::optional<Preset> loadPreset (const Json& original, const SourceRegistry& reg, Errors& errors)
{
    // Version 1 counted 960 ticks per quarter note; its tick values are scaled to kPpq first.
    Json upgraded;
    const bool legacy = original.is_object() && original.contains ("version") && original.at ("version") == 1;
    if (legacy)
    {
        upgraded = original;
        scaleLegacyPresetJson (upgraded);
    }
    const Json& j = legacy ? upgraded : original;
    const auto before = errors.size();
    if (! j.is_object()) { err (errors, "", "not a JSON object"); return std::nullopt; }

    static const std::set<std::string> top { "format", "version", "id", "name", "params", "tempoRange",
                                             "riffTypeWeights", "schemaWeights", "cells", "targets" };
    for (auto it = j.begin(); it != j.end(); ++it)
        if (! top.count (it.key()))
            err (errors, it.key(), "unknown key");

    Preset p;
    if (! j.contains ("format") || j.at ("format") != "riff-forge-preset")
        err (errors, "format", "expected \"riff-forge-preset\"");
    if (! j.contains ("version") || (j.at ("version") != 1 && j.at ("version") != 2))
        err (errors, "version", "unsupported version");
    if (! j.contains ("id") || ! j.at ("id").is_string() || ! isIdent (j.at ("id").get<std::string>()))
        err (errors, "id", "id must match [a-z0-9-]+");
    else
        p.id = j.at ("id").get<std::string>();
    if (! j.contains ("name") || ! j.at ("name").is_string())
        err (errors, "name", "expected text");
    else
        p.name = j.at ("name").get<std::string>();

    if (j.contains ("params")) loadParams (j.at ("params"), reg, p, errors);
    else err (errors, "params", "missing");
    if (j.contains ("tempoRange")) loadTempo (j.at ("tempoRange"), reg, p, errors);
    if (j.contains ("riffTypeWeights")) loadWeights (j.at ("riffTypeWeights"), reg, p, errors);
    else err (errors, "riffTypeWeights", "missing");
    if (j.contains ("schemaWeights")) loadSchemaWeights (j.at ("schemaWeights"), reg, p, errors);
    if (j.contains ("cells")) loadCells (j.at ("cells"), reg, p, errors);
    else err (errors, "cells", "missing");
    if (j.contains ("targets")) loadTargets (j.at ("targets"), reg, p, errors);

    if (errors.size() != before)
        return std::nullopt;
    if (p.defaults.global.presetId.empty())
        p.defaults.global.presetId = p.id;
    return p;
}
}
