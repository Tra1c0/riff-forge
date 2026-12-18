#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "riffcore/Generate.h"
#include "riffcore/Json.h"
#include "riffcore/Ops.h"
#include "riffcore/Performance.h"
#include "riffcore/Preset.h"
#include "riffcore/Recipe.h"
#include "riffimport/Songsterr.h"
#include "riffimport/StyleGenerate.h"

namespace riffapp
{
/** German text for a notice id of the core ("regen.noPitch", ...); unknown ids come back unchanged. */
std::string noticeText (std::string_view id);

/** State of the app without any window: recipe, preset, locks, undo. */
class Session
{
public:
    enum Change : unsigned { RiffChanged = 1, ParamsChanged = 2, PresetsChanged = 4, NoticeChanged = 8, DirtyChanged = 16 };
    struct Listener
    {
        virtual ~Listener() = default;
        virtual void sessionChanged (unsigned changes) = 0;
    };

    explicit Session (std::function<std::uint64_t()> seedSource);

    /** Reads sources.json and genres/*.json. Broken files are skipped and reported; with no valid file the old list stays. */
    std::vector<riff::LoadError> loadPresets (const std::filesystem::path& presetsDir);
    std::vector<std::string> presetIds() const;
    /** Display name; the id itself if unknown. */
    std::string presetName (std::string_view id) const;
    const riff::Preset* preset() const;
    const riff::SourceRegistry& sources() const;
    bool selectPreset (std::string_view id);

    const riff::Recipe& recipe() const;
    const riff::Request& request() const;      // request after all steps
    const riff::Result& result() const;
    bool hasRiff() const;
    /** True for a riff of another program version and for an imported tab: shown, played and exported, not generated. */
    bool legacyRiff() const;
    /** True if the shown riff comes from an imported tab (implies legacyRiff). */
    bool importedRiff() const;
    /** Title and check list of the imported tab; empty without one. */
    const std::string& importTitle() const;
    const std::vector<riff::import::Issue>& importIssues() const;

    /** True if the shown riff came from a style profile (implies importedRiff). */
    bool styleRiff() const;
    /** German lines for the info panel of a style riff: the explanation, then one line for copy and overlap. */
    const std::vector<std::string>& styleLines() const;
    /** Next seed of the session's seed source, for requests that are made outside the recipe. */
    std::uint64_t nextSeed();
    /** Makes the style riff the shown riff, like an imported tab. One undo step; false for a riff without bars
        or without a preset. */
    bool importStyleRiff (const riff::style::StyleRiff&, const std::string& title);

    /** Makes the song the shown riff. One undo step; needs a loaded preset and a riff with bars. False otherwise. */
    bool importSong (riff::import::Song);

    void setMode (riff::Mode);
    /** path in JSON dot notation ("global.bpm"); false and no change for unknown path or wrong type. */
    bool setParam (std::string_view path, const riff::Json& value);
    /** All or nothing, one undo step. */
    bool setParams (const std::vector<std::pair<std::string, riff::Json>>& values);
    void setSeeds (std::uint64_t rhythm, std::uint64_t pitch);
    void setLocks (bool rhythm, bool pitch);
    bool rhythmLocked() const;
    bool pitchLocked() const;

    bool canRegenerate() const;
    void regenerate();
    bool canRegenerateBar() const;
    void regenerateBar (int bar);
    void applyVariation (riff::Op, int slot);
    void edit (riff::EditStep);
    /** Number of hand edits that the next regeneration or variation would drop. */
    int editsAtRisk() const;

    bool canUndo() const;
    bool canRedo() const;
    void undo();
    void redo();

    riff::ProjectFile toProject() const;
    /** Empty = loaded. Otherwise the reasons; the session stays unchanged. */
    std::vector<std::string> loadProject (const riff::ProjectFile&);
    bool dirty() const;
    void markSaved();
    std::string notice() const;

    std::shared_ptr<const riff::Performance> playbackPerformance() const;   // one pass, for looping
    riff::Performance exportPerformance() const;                            // global.repeats passes

    void addListener (Listener*);
    void removeListener (Listener*);

private:
    struct Snapshot
    {
        riff::Recipe recipe;
        std::string presetId;
        bool legacy = false;
        std::optional<riff::Riff> legacyRiff;
        int legacyEngine = riff::kEngineVersion;
        int importId = 0;
        std::string importTitle;
        std::vector<riff::import::Issue> importIssues;
        std::vector<std::string> styleLines;
    };
    struct SavedMark
    {
        riff::Recipe recipe;
        std::string presetId;
        bool legacy = false;
        int importId = 0;
        bool operator== (const SavedMark&) const = default;
    };

    Snapshot snapshot() const;
    void restore (const Snapshot&);
    void forgetImport();
    void pushUndo();
    /** Replays the recipe and refreshes request, result and notices. */
    void recompute();
    void commit (unsigned changes, const std::string& action = {});
    bool tryStep (const riff::Step&, const std::string& okNotice);
    const riff::Preset* findPreset (std::string_view id) const;
    bool isDirty() const;
    void notify (unsigned changes);

    std::function<std::uint64_t()> seedSource_;
    std::vector<riff::Preset> presets_;
    riff::SourceRegistry sources_;
    std::string presetId_;
    riff::Recipe recipe_;
    riff::Request request_;
    riff::Result result_;
    bool hasRiff_ = false;
    bool legacy_ = false;
    std::optional<riff::Riff> legacyRiff_;
    int legacyEngine_ = riff::kEngineVersion;
    int importId_ = 0;                          // 0 = the riff is not imported; counts imports so that a new one is a change
    int importCounter_ = 0;
    std::string importTitle_;
    std::vector<riff::import::Issue> importIssues_;
    std::vector<std::string> styleLines_;       // non-empty = the imported riff is a style riff
    bool rhythmLock_ = false, pitchLock_ = false;
    std::vector<Snapshot> undo_, redo_;
    std::optional<SavedMark> saved_;
    std::string notice_;
    std::vector<std::string> replayNotices_;
    bool wasDirty_ = false;
    mutable std::shared_ptr<const riff::Performance> playCache_;
    std::vector<Listener*> listeners_;
};
}
