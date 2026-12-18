#include "state/Session.h"

#include <algorithm>
#include <fstream>
#include <set>
#include <sstream>

namespace riffapp
{
namespace
{
constexpr std::size_t kMaxUndo = 100;

std::optional<std::string> readText (const std::filesystem::path& file)
{
    std::ifstream in (file, std::ios::binary);
    if (! in)
        return std::nullopt;
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

bool isRejection (const std::string& id)
{
    return id == "variation.notApplicable" || id.starts_with ("regen.");
}

std::string joinNotices (const std::string& first, const std::vector<std::string>& ids)
{
    std::string out = first;
    std::set<std::string> seen;
    for (const auto& id : ids)
    {
        if (! seen.insert (id).second)
            continue;
        if (! out.empty())
            out += ' ';
        out += noticeText (id);
    }
    return out;
}

std::string pointerOf (std::string_view path)
{
    std::string p;
    for (const char ch : path)
        p += ch == '.' ? '/' : ch;
    return "/" + p;
}

bool sameKind (const riff::Json& a, const riff::Json& b)
{
    if (a.is_number_integer() || a.is_number_unsigned())
        return b.is_number_integer() || b.is_number_unsigned();
    return a.type() == b.type();
}
}

std::string noticeText (std::string_view id)
{
    static const std::pair<std::string_view, const char*> table[] = {
        { "regen.noPitch", "Dieser Takt hat noch keine Töne. Zum Neuerzeugen den Rhythmus freigeben." },
        { "regen.barOutOfRange", "Diesen Takt gibt es nicht." },
        { "regen.barUnavailablePolymeter", "Bei Polymeter nicht verfügbar, weil der Zyklus über Taktgrenzen läuft." },
        { "regen.p2r.noFit", "Für die gesperrten Töne fand sich kein passender Rhythmus. Bitte erneut versuchen." },
        { "variation.notApplicable", "Dieser Operator passt hier nicht und wurde nicht angewendet." },
        { "edit.skipped", "Eine Handänderung ließ sich nicht anwenden und wurde übersprungen." },
        { "recipe.editsDropped", "Handänderungen vor einem späteren Schritt wurden verworfen." },
    };
    for (const auto& [key, text] : table)
        if (key == id)
            return text;
    return std::string (id);
}

Session::Session (std::function<std::uint64_t()> seedSource) : seedSource_ (std::move (seedSource)) {}

// --- presets -----------------------------------------------------------------

std::vector<riff::LoadError> Session::loadPresets (const std::filesystem::path& dir)
{
    namespace fs = std::filesystem;
    std::vector<riff::LoadError> errors;
    const auto sourcesText = readText (dir / "sources.json");
    if (! sourcesText)
    {
        errors.push_back ({ "sources.json", "Datei fehlt oder ist nicht lesbar" });
        return errors;
    }
    std::vector<riff::LoadError> e;
    const auto reg = riff::loadSources (riff::Json::parse (*sourcesText, nullptr, false), e);
    for (auto& x : e)
        errors.push_back ({ "sources.json: " + x.path, x.message });
    if (! reg)
        return errors;

    std::vector<fs::path> files;
    std::error_code ec;
    for (fs::directory_iterator it (dir / "genres", ec), end; ! ec && it != end; it.increment (ec))
        if (it->path().extension() == ".json")
            files.push_back (it->path());
    std::sort (files.begin(), files.end());

    std::vector<riff::Preset> loaded;
    for (const auto& f : files)
    {
        const auto name = f.filename().string();
        const auto text = readText (f);
        if (! text)
        {
            errors.push_back ({ name, "Datei nicht lesbar" });
            continue;
        }
        const auto j = riff::Json::parse (*text, nullptr, false);
        if (j.is_discarded())
        {
            errors.push_back ({ name, "Kein gültiges JSON" });
            continue;
        }
        std::vector<riff::LoadError> pe;
        auto p = riff::loadPreset (j, *reg, pe);
        for (auto& x : pe)
            errors.push_back ({ name + ": " + x.path, x.message });
        if (p)
            loaded.push_back (std::move (*p));
    }
    if (loaded.empty())
    {
        if (errors.empty())
            errors.push_back ({ "genres", "Keine Preset-Dateien gefunden" });
        return errors;
    }
    std::sort (loaded.begin(), loaded.end(), [] (const riff::Preset& a, const riff::Preset& b) { return a.id < b.id; });
    presets_ = std::move (loaded);
    sources_ = *reg;
    unsigned changes = PresetsChanged;
    if (hasRiff_ && findPreset (presetId_) != nullptr)
    {
        recompute();
        changes |= RiffChanged;
    }
    commit (changes, "");
    return errors;
}

std::vector<std::string> Session::presetIds() const
{
    std::vector<std::string> ids;
    for (const auto& p : presets_)
        ids.push_back (p.id);
    return ids;
}

std::string Session::presetName (std::string_view id) const
{
    const auto* p = findPreset (id);
    return p != nullptr ? p->name : std::string (id);
}

const riff::Preset* Session::findPreset (std::string_view id) const
{
    for (const auto& p : presets_)
        if (p.id == id)
            return &p;
    return nullptr;
}

const riff::Preset* Session::preset() const { return findPreset (presetId_); }
const riff::SourceRegistry& Session::sources() const { return sources_; }

bool Session::selectPreset (std::string_view id)
{
    const auto* p = findPreset (id);
    if (p == nullptr)
        return false;
    if (hasRiff_)
        pushUndo();
    recipe_.base.params = p->defaults;
    recipe_.base.seeds.rhythm = seedSource_();
    recipe_.base.seeds.pitch = seedSource_();
    recipe_.steps.clear();
    presetId_ = p->id;
    legacy_ = false;
    legacyRiff_.reset();
    forgetImport();
    recompute();
    commit (RiffChanged | PresetsChanged, "");
    return true;
}

// --- state -------------------------------------------------------------------

const riff::Recipe& Session::recipe() const { return recipe_; }
const riff::Request& Session::request() const { return request_; }
const riff::Result& Session::result() const { return result_; }
bool Session::hasRiff() const { return hasRiff_; }
bool Session::legacyRiff() const { return legacy_; }
bool Session::importedRiff() const { return importId_ != 0; }
const std::string& Session::importTitle() const { return importTitle_; }
const std::vector<riff::import::Issue>& Session::importIssues() const { return importIssues_; }
bool Session::styleRiff() const { return importId_ != 0 && ! styleLines_.empty(); }
const std::vector<std::string>& Session::styleLines() const { return styleLines_; }
std::uint64_t Session::nextSeed() { return seedSource_(); }
bool Session::rhythmLocked() const { return rhythmLock_; }
bool Session::pitchLocked() const { return pitchLock_; }
std::string Session::notice() const { return notice_; }

Session::Snapshot Session::snapshot() const
{
    return { recipe_, presetId_, legacy_, legacyRiff_, legacyEngine_, importId_, importTitle_, importIssues_, styleLines_ };
}

void Session::forgetImport()
{
    importId_ = 0;
    importTitle_.clear();
    importIssues_.clear();
    styleLines_.clear();
}

void Session::restore (const Snapshot& s)
{
    recipe_ = s.recipe;
    presetId_ = s.presetId;
    legacy_ = s.legacy;
    legacyRiff_ = s.legacyRiff;
    legacyEngine_ = s.legacyEngine;
    importId_ = s.importId;
    importTitle_ = s.importTitle;
    importIssues_ = s.importIssues;
    styleLines_ = s.styleLines;
    recompute();
}

void Session::pushUndo()
{
    undo_.push_back (snapshot());
    if (undo_.size() > kMaxUndo)
        undo_.erase (undo_.begin());
    redo_.clear();
}

void Session::recompute()
{
    const auto* p = preset();
    if (p == nullptr)
        return;
    auto o = riff::replay (recipe_, *p);
    request_ = std::move (o.request);
    result_ = std::move (o.result);
    replayNotices_ = std::move (o.notices);
    if (legacy_ && legacyRiff_)
    {
        result_.riff = *legacyRiff_;
        const auto m = riff::measureRiff (result_.riff, request_.params);
        result_.metrics = m.metrics;
        result_.playability = m.playability;
        replayNotices_.clear();
    }
    hasRiff_ = true;
    playCache_.reset();
}

bool Session::isDirty() const
{
    if (! hasRiff_)
        return false;
    return ! saved_ || ! (*saved_ == SavedMark { recipe_, presetId_, legacy_, importId_ });
}

bool Session::dirty() const { return isDirty(); }

void Session::markSaved()
{
    saved_ = SavedMark { recipe_, presetId_, legacy_, importId_ };
    notify (0);
}

void Session::notify (unsigned changes)
{
    const bool d = isDirty();
    if (d != wasDirty_)
    {
        wasDirty_ = d;
        changes |= DirtyChanged;
    }
    if (changes == 0)
        return;
    for (auto* l : std::vector<Listener*> (listeners_))
        l->sessionChanged (changes);
}

void Session::commit (unsigned changes, const std::string& action)
{
    std::string text = legacy_ ? action : joinNotices (action, replayNotices_);
    if (text != notice_)
    {
        notice_ = std::move (text);
        changes |= NoticeChanged;
    }
    if ((changes & RiffChanged) != 0)
        changes |= ParamsChanged;
    notify (changes);
}

// --- changes -----------------------------------------------------------------

bool Session::setParam (std::string_view path, const riff::Json& value)
{
    return setParams ({ { std::string (path), value } });
}

bool Session::setParams (const std::vector<std::pair<std::string, riff::Json>>& values)
{
    if (! hasRiff_ || legacy_)
        return false;
    auto j = riff::toJson (recipe_.base.params);
    const auto flat = riff::flatten (j);
    for (const auto& [path, value] : values)
    {
        const auto it = flat.find (path);
        if (path == "global.presetId" || it == flat.end() || ! sameKind (it->second, value))
            return false;
        j[riff::Json::json_pointer (pointerOf (path))] = value;
    }
    auto p = recipe_.base.params;
    std::vector<riff::JsonError> errors;
    if (! riff::fromJson (j, p, errors))
        return false;
    p = riff::sanitize (p);
    if (p == recipe_.base.params)
        return true;
    pushUndo();
    recipe_.base.params = std::move (p);
    recompute();
    commit (RiffChanged, "");
    return true;
}

void Session::setMode (riff::Mode mode)
{
    if (! hasRiff_ || legacy_ || mode == recipe_.base.mode)
        return;
    pushUndo();
    recipe_.base.mode = mode;
    recipe_.steps.clear();
    recompute();
    commit (RiffChanged, "");
}

void Session::setSeeds (std::uint64_t rhythm, std::uint64_t pitch)
{
    if (! hasRiff_ || legacy_)
        return;
    pushUndo();
    recipe_.base.seeds = { rhythm, pitch };
    recipe_.steps.clear();
    recompute();
    commit (RiffChanged, "");
}

void Session::setLocks (bool rhythm, bool pitch)
{
    if (legacy_ || (rhythm == rhythmLock_ && pitch == pitchLock_))
        return;
    rhythmLock_ = rhythm;
    pitchLock_ = pitch;
    notify (ParamsChanged);
}

bool Session::tryStep (const riff::Step& step, const std::string& okNotice)
{
    const auto* p = preset();
    if (p == nullptr)
        return false;
    auto candidate = recipe_;
    riff::appendStep (candidate, step);
    const auto o = riff::replay (candidate, *p);
    const auto count = [] (const std::vector<std::string>& v)
    { return std::count_if (v.begin(), v.end(), isRejection); };
    if (count (o.notices) > count (replayNotices_))
    {
        std::string id;
        for (const auto& n : o.notices)
            if (isRejection (n))
                id = n;
        const auto text = noticeText (id);
        if (text != notice_)
        {
            notice_ = text;
            notify (NoticeChanged);
        }
        return false;
    }
    pushUndo();
    recipe_ = std::move (candidate);
    recompute();
    commit (RiffChanged, okNotice);
    return true;
}

bool Session::canRegenerate() const
{
    if (! hasRiff_)
        return ! presets_.empty();
    if (legacy_)
        return true;
    const auto mode = recipe_.base.mode;
    const bool rl = rhythmLock_ && mode != riff::Mode::PitchOnly;
    const bool pl = pitchLock_ && mode != riff::Mode::RhythmOnly;
    return ! (rl && pl);
}

void Session::regenerate()
{
    if (! canRegenerate())
        return;
    if (! hasRiff_)
    {
        selectPreset (presets_.front().id);
        return;
    }
    if (legacy_)
    {
        pushUndo();
        const auto s = seedSource_();
        recipe_.base.seeds = { s, s };
        recipe_.steps.clear();
        const bool imported = importedRiff();
        legacy_ = false;
        legacyRiff_.reset();
        forgetImport();
        recompute();
        commit (RiffChanged, imported ? "Neu erzeugt. Das importierte Riff wurde ersetzt." : "Neu erzeugt. Das gespeicherte Riff wurde ersetzt.");
        return;
    }
    const auto mode = recipe_.base.mode;
    const bool rl = rhythmLock_ && mode != riff::Mode::PitchOnly;
    const bool pl = pitchLock_ && mode != riff::Mode::RhythmOnly;
    const riff::RegenStep step { { ! rl, ! pl, -1 }, seedSource_() };
    if (! tryStep (step, {}))
        return;
    // The message names the seeds actually used, taken from the request after the step.
    const auto& s = request_.seeds;
    std::string text;
    if (rl)
        text = "Töne neu erzeugt mit Seed Töne " + std::to_string (s.pitch) + ". Der Rhythmus blieb gesperrt.";
    else if (pl)
        text = "Rhythmus neu erzeugt mit Seed Rhythmus " + std::to_string (s.rhythm) + ". Die Töne blieben gesperrt.";
    else
        text = "Neu erzeugt mit Seed Rhythmus " + std::to_string (s.rhythm) + " und Seed Töne " + std::to_string (s.pitch) + ".";
    notice_.clear();
    commit (0, text);
}

bool Session::canRegenerateBar() const
{
    if (! hasRiff_ || legacy_ || ! result_.layers.rhythm.cycleStarts.empty())
        return false;
    const auto mode = recipe_.base.mode;
    const bool rl = rhythmLock_ && mode != riff::Mode::PitchOnly;
    const bool pl = pitchLock_ && mode != riff::Mode::RhythmOnly;
    return ! (rl && pl);
}

void Session::regenerateBar (int bar)
{
    if (! canRegenerateBar())
        return;
    const auto mode = recipe_.base.mode;
    const bool rl = rhythmLock_ && mode != riff::Mode::PitchOnly;
    const bool pl = pitchLock_ && mode != riff::Mode::RhythmOnly;
    tryStep (riff::RegenStep { { ! rl, ! pl, bar }, seedSource_() }, "Takt " + std::to_string (bar + 1) + " neu erzeugt.");
}

void Session::applyVariation (riff::Op op, int slot)
{
    if (! hasRiff_ || legacy_)
        return;
    tryStep (riff::VariationStep { op, slot }, {});
}

void Session::edit (riff::EditStep e)
{
    if (! hasRiff_ || legacy_)
        return;
    tryStep (e, {});
}

int Session::editsAtRisk() const
{
    return static_cast<int> (std::count_if (recipe_.steps.begin(), recipe_.steps.end(),
                                            [] (const riff::Step& s) { return std::holds_alternative<riff::EditStep> (s); }));
}

// --- undo --------------------------------------------------------------------

bool Session::canUndo() const { return ! undo_.empty(); }
bool Session::canRedo() const { return ! redo_.empty(); }

void Session::undo()
{
    if (undo_.empty())
        return;
    redo_.push_back (snapshot());
    const auto s = std::move (undo_.back());
    undo_.pop_back();
    restore (s);
    commit (RiffChanged, "Rückgängig gemacht.");
}

void Session::redo()
{
    if (redo_.empty())
        return;
    undo_.push_back (snapshot());
    const auto s = std::move (redo_.back());
    redo_.pop_back();
    restore (s);
    commit (RiffChanged, "Wiederhergestellt.");
}

// --- import ------------------------------------------------------------------

bool Session::importSong (riff::import::Song song)
{
    if (preset() == nullptr || song.riff.bars.empty() || ! riff::checkInvariants (song.riff).empty())
        return false;
    if (hasRiff_)
        pushUndo();
    legacy_ = true;                             // shown like a stored riff: no recipe behind it
    legacyRiff_ = std::move (song.riff);
    legacyEngine_ = riff::kEngineVersion;
    importId_ = ++importCounter_;
    importTitle_ = song.title;
    importIssues_ = std::move (song.issues);
    styleLines_.clear();
    recompute();
    const auto bars = std::to_string (result_.riff.bars.size());
    std::string text = "Importiert: " + (importTitle_.empty() ? std::string ("Tab") : importTitle_) + ", " + bars
                       + (result_.riff.bars.size() == 1 ? " Takt. " : " Takte. ");
    text += importIssues_.empty() ? std::string ("Nichts zu prüfen.")
                                  : std::to_string (importIssues_.size()) + (importIssues_.size() == 1 ? " Stelle" : " Stellen")
                                        + " zu prüfen, siehe Prüfliste.";
    commit (RiffChanged, text);
    return true;
}

bool Session::importStyleRiff (const riff::style::StyleRiff& styled, const std::string& title)
{
    if (preset() == nullptr || styled.riff.bars.empty() || ! riff::checkInvariants (styled.riff).empty())
        return false;
    if (hasRiff_)
        pushUndo();
    legacy_ = true;                             // shown like an imported tab: no recipe behind it
    legacyRiff_ = styled.riff;
    legacyEngine_ = riff::kEngineVersion;
    importId_ = ++importCounter_;
    importTitle_ = title;
    importIssues_.clear();
    styleLines_ = styled.explanation;
    const auto percent = [] (double v) { return std::to_string (static_cast<int> (v * 100.0 + 0.5)); };
    styleLines_.push_back ("Nähe zum Korpus: längste gleiche Anschlagfolge " + std::to_string (styled.longestCopy)
                           + " Anschläge, Überlappung 4er-Figuren " + percent (styled.overlap) + " %.");
    recompute();
    commit (RiffChanged, "Aus dem Stilprofil erzeugt: " + title + ".");
    return true;
}

// --- project -----------------------------------------------------------------

riff::ProjectFile Session::toProject() const
{
    riff::ProjectFile f;
    f.presetId = presetId_;
    f.engineVersion = legacy_ ? legacyEngine_ : riff::kEngineVersion;
    f.recipe = recipe_;
    if (hasRiff_)
        f.cachedRiff = result_.riff;
    return f;
}

std::vector<std::string> Session::loadProject (const riff::ProjectFile& f)
{
    const auto* p = findPreset (f.presetId);
    if (p == nullptr)
    {
        const auto text = "Unbekanntes Preset „" + f.presetId + "“. Die Datei wurde nicht geladen.";
        notice_ = text;
        notify (NoticeChanged);
        return { text };
    }
    // The file is not trusted: parameters are repaired before anything runs on them.
    auto recipe = f.recipe;
    const auto repaired = riff::sanitize (recipe.base.params);
    const bool paramsFixed = ! (repaired == recipe.base.params);
    recipe.base.params = repaired;
    const auto o = riff::replay (recipe, *p);
    const bool differs = f.engineVersion != riff::kEngineVersion
                         || (f.cachedRiff && ! riff::sameMusic (o.result.riff, *f.cachedRiff));
    recipe_ = std::move (recipe);
    presetId_ = f.presetId;
    legacy_ = differs;
    legacyEngine_ = f.engineVersion;
    legacyRiff_.reset();
    forgetImport();
    if (differs)
        legacyRiff_ = f.cachedRiff ? *f.cachedRiff : o.result.riff;
    undo_.clear();
    redo_.clear();
    recompute();
    saved_ = SavedMark { recipe_, presetId_, legacy_, 0 };
    std::string text;
    if (legacy_)
        text = "Diese Datei stammt von einem anderen Programmstand. Angezeigt wird das gespeicherte Riff. Neu erzeugen ersetzt es.";
    else
    {
        if (f.cachedRiffDropped)
            text = "Das in der Datei gespeicherte Riff war ungültig und wurde ignoriert. Angezeigt wird das aus dem Rezept neu berechnete Riff.";
        if (paramsFixed)
            text += std::string (text.empty() ? "" : " ") + "Ungültige Parameterwerte in der Datei wurden korrigiert.";
    }
    commit (RiffChanged | PresetsChanged, text);
    return {};
}

// --- performance -------------------------------------------------------------

std::shared_ptr<const riff::Performance> Session::playbackPerformance() const
{
    if (! hasRiff_)
        return nullptr;
    if (! playCache_)
        playCache_ = std::make_shared<const riff::Performance> (
            riff::buildPerformance (result_.riff, request_.params, 1, request_.seeds.rhythm));
    return playCache_;
}

riff::Performance Session::exportPerformance() const
{
    // An imported song is already the whole piece; the repeats belong to generated riffs.
    const int passes = importedRiff() ? 1 : request_.params.global.repeats;
    return riff::buildPerformance (result_.riff, request_.params, passes, request_.seeds.rhythm);
}

void Session::addListener (Listener* l) { listeners_.push_back (l); }

void Session::removeListener (Listener* l)
{
    listeners_.erase (std::remove (listeners_.begin(), listeners_.end(), l), listeners_.end());
}
}
