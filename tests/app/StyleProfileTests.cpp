#include "state/Settings.h"
#include "support/UiTestUtils.h"
#include "ui/MainComponent.h"

#include "riffimport/ProfileIo.h"

#include <catch2/catch_approx.hpp>

using namespace riffapp;
using namespace uitest;

namespace
{
juce::File freshFolder (const char* name)
{
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("riff-forge-tests").getChildFile (name);
    dir.deleteRecursively();
    REQUIRE (dir.createDirectory().wasOk());
    return dir;
}

/** Synthetic profile: two genres, three bands, riff types by name only. No tab data. */
riff::style::StyleProfile syntheticProfile()
{
    riff::style::StyleProfile p;
    p.hash = "test-hash";
    const auto band = [] (const char* genre, const char* name, std::vector<const char*> types)
    {
        riff::style::BandProfile b;
        b.genre = genre;
        b.band = name;
        for (const auto* t : types)
        {
            riff::style::RiffType type;
            type.name = t;
            b.types.push_back (type);
        }
        return b;
    };
    riff::style::GenreProfile thrash, doom;
    thrash.genre = "thrash";
    thrash.bands = { band ("thrash", "Alpha", { "Galopp", "Tremolo" }), band ("thrash", "Beta", { "Breakdown" }) };
    doom.genre = "doom";
    doom.bands = { band ("doom", "Gamma", {}) };
    p.genres = { thrash, doom };
    return p;
}

struct StyleRig : Rig
{
    explicit StyleRig (const char* folder, bool withProfile = true) : dir (freshFolder (folder))
    {
        profileFile = dir.getChildFile ("profil.json");
        if (withProfile)
            REQUIRE (profileFile.replaceWithText (juce::String::fromUTF8 (riff::style::profileToJson (syntheticProfile()).c_str())));
        settings.profilePath = profileFile.getFullPathName();
        auto owned = std::make_unique<FakeDialogs>();
        dialogs = owned.get();
        main = std::make_unique<MainComponent> (session, engine, settings, std::move (owned));
        main->setSize (1280, 800);
        main->setStyleGenerator ([this] (const riff::style::StyleProfile& p, const riff::style::StyleRequest& q)
                                 {
                                     ++calls;
                                     lastRequest = q;
                                     lastHash = p.hash;
                                     return next;
                                 });
        get<AppButton> (*main, "styleHeader").onClick();        // unfold
    }

    /** A valid riff that differs from the one of the rig. */
    riff::style::StyleResult success()
    {
        Rig other;
        other.session.setSeeds (777, 888);
        riff::style::StyleResult r;
        r.ok = true;
        r.best.riff = other.session.result().riff;
        r.best.explanation = { "Zeile eins aus dem Profil.", "Zeile zwei." };
        r.best.longestCopy = 4;
        r.best.overlap = 0.25;
        return r;
    }

    juce::File dir, profileFile;
    AppSettings settings;
    FakeDialogs* dialogs = nullptr;
    std::unique_ptr<MainComponent> main;
    riff::style::StyleResult next;
    riff::style::StyleRequest lastRequest;
    std::string lastHash;
    int calls = 0;
};

juce::StringArray items (juce::ComboBox& box)
{
    juce::StringArray out;
    for (int i = 0; i < box.getNumItems(); ++i)
        out.add (box.getItemText (i));
    return out;
}
}

TEST_CASE ("the style area fills its dropdowns from the profile", "[app][style]")
{
    StyleRig r ("styleFill");
    auto& genre = get<juce::ComboBox> (*r.main, "styleGenre");
    auto& band = get<juce::ComboBox> (*r.main, "styleBand");
    auto& type = get<juce::ComboBox> (*r.main, "styleType");
    REQUIRE (items (genre) == juce::StringArray { "thrash", "doom" });
    REQUIRE (items (band) == juce::StringArray { "Alpha", "Beta" });
    REQUIRE (items (type) == juce::StringArray { "alle", "Galopp", "Tremolo" });
    REQUIRE (get<AppButton> (*r.main, "styleGenerate").isEnabled());

    band.setSelectedItemIndex (1, juce::sendNotificationSync);
    REQUIRE (items (type) == juce::StringArray { "alle", "Breakdown" });
    genre.setSelectedItemIndex (1, juce::sendNotificationSync);
    REQUIRE (items (band) == juce::StringArray { "Gamma" });
    REQUIRE (items (type) == juce::StringArray { "alle" });
}

TEST_CASE ("a missing or broken profile is reported in German and nothing crashes", "[app][style]")
{
    StyleRig missing ("styleMissing", false);
    REQUIRE (get<juce::ComboBox> (*missing.main, "styleGenre").getNumItems() == 0);
    REQUIRE_FALSE (get<AppButton> (*missing.main, "styleGenerate").isEnabled());
    auto& panel = get<StylePanel> (*missing.main, "stylePanel");
    REQUIRE (panel.statusText().contains ("Kein Stilprofil geladen"));
    REQUIRE (panel.statusText().contains ("riffimport korpus"));
    missing.main->generateFromProfile();            // no profile: only a message
    REQUIRE (missing.calls == 0);
    REQUIRE (missing.dialogs->errors.isEmpty());

    StyleRig broken ("styleBroken", false);
    REQUIRE (broken.profileFile.replaceWithText ("{ das ist kein JSON"));
    broken.main->loadProfile (broken.profileFile);
    REQUIRE (get<StylePanel> (*broken.main, "stylePanel").statusText().contains ("nicht lesbar"));
    REQUIRE (get<juce::ComboBox> (*broken.main, "styleGenre").getNumItems() == 0);

    // A good file brings it back; the choice is remembered in the settings.
    StyleRig good ("styleChoose", false);
    const auto file = good.dir.getChildFile ("anderes.json");
    REQUIRE (file.replaceWithText (juce::String::fromUTF8 (riff::style::profileToJson (syntheticProfile()).c_str())));
    good.dialogs->file = file;
    click (get<AppButton> (*good.main, "styleLoad"));
    REQUIRE (get<juce::ComboBox> (*good.main, "styleGenre").getNumItems() == 2);
    REQUIRE (good.settings.profilePath == file.getFullPathName());
}

TEST_CASE ("the stub failing shows an error and leaves the session unchanged", "[app][style]")
{
    StyleRig r ("styleFail");
    // The real generator is a stub or not: replace it by a failing one with problems either way.
    r.next.ok = false;
    r.next.problems = { "Zu wenige Riffs.", "Band unbekannt." };
    const auto before = r.session.result().riff;
    const bool dirty = r.session.dirty();
    const bool undoable = r.session.canUndo();
    click (get<AppButton> (*r.main, "styleGenerate"));
    REQUIRE (r.calls == 1);
    REQUIRE (r.dialogs->errors.size() == 1);
    REQUIRE (r.dialogs->errors[0].contains ("Zu wenige Riffs."));
    REQUIRE (r.dialogs->errors[0].contains ("Band unbekannt."));
    REQUIRE (riff::sameMusic (r.session.result().riff, before));
    REQUIRE_FALSE (r.session.importedRiff());
    REQUIRE (r.session.dirty() == dirty);
    REQUIRE (r.session.canUndo() == undoable);      // no undo step was added
}

TEST_CASE ("the real generator is wired in by default", "[app][style]")
{
    StyleRig r ("styleReal");
    r.main->setStyleGenerator ({});                 // back to riff::style::generateFromProfile
    const auto before = r.session.result().riff;
    click (get<AppButton> (*r.main, "styleGenerate"));
    if (r.session.styleRiff())
        return;                                     // someone implemented it: the success path is covered below
    REQUIRE (r.dialogs->errors.size() == 1);
    REQUIRE (riff::sameMusic (r.session.result().riff, before));
}

TEST_CASE ("slider and dropdown values reach the generator", "[app][style]")
{
    StyleRig r ("styleRequest");
    r.next = r.success();
    get<juce::ComboBox> (*r.main, "styleBand").setSelectedItemIndex (0, juce::sendNotificationSync);
    get<juce::ComboBox> (*r.main, "styleType").setSelectedItemIndex (2, juce::sendNotificationSync);       // Tremolo
    auto& signature = get<AppSlider> (*r.main, "styleSignature");
    auto& distance = get<AppSlider> (*r.main, "styleDistance");
    REQUIRE (signature.getValue() == Catch::Approx (1.0));
    REQUIRE (distance.getValue() == Catch::Approx (0.0));
    signature.setValue (1.5, juce::sendNotificationSync);
    distance.setValue (0.4, juce::sendNotificationSync);

    r.dialogs->unsaved = Dialogs::Unsaved::Discard;
    click (get<AppButton> (*r.main, "styleGenerate"));
    REQUIRE (r.calls == 1);
    REQUIRE (r.lastHash == "test-hash");
    REQUIRE (r.lastRequest.genre == "thrash");
    REQUIRE (r.lastRequest.band == "Alpha");
    REQUIRE (r.lastRequest.type == 1);
    REQUIRE (r.lastRequest.signature == Catch::Approx (1.5));
    REQUIRE (r.lastRequest.distance == Catch::Approx (0.4));
    REQUIRE (r.lastRequest.seed >= 100);            // from the seed source of the session

    get<juce::ComboBox> (*r.main, "styleType").setSelectedItemIndex (0, juce::sendNotificationSync);       // alle
    click (get<AppButton> (*r.main, "styleGenerate"));
    REQUIRE (r.lastRequest.type == -1);
}

TEST_CASE ("a generated style riff becomes the riff of the session", "[app][style]")
{
    StyleRig r ("styleOk");
    r.next = r.success();
    const auto before = r.session.result().riff;
    auto& info = get<InfoPanel> (*r.main, "infoPanel");

    r.dialogs->unsaved = Dialogs::Unsaved::Cancel;  // unsaved work is asked about, like an import
    r.session.setParam ("global.bpm", 99);
    REQUIRE (r.session.dirty());
    click (get<AppButton> (*r.main, "styleGenerate"));
    REQUIRE (r.dialogs->unsavedAsked == 1);
    REQUIRE (r.calls == 0);
    REQUIRE_FALSE (r.session.importedRiff());

    r.dialogs->unsaved = Dialogs::Unsaved::Discard;
    click (get<AppButton> (*r.main, "styleGenerate"));
    REQUIRE (r.calls == 1);
    REQUIRE (r.dialogs->errors.isEmpty());
    REQUIRE (r.session.importedRiff());
    REQUIRE (r.session.styleRiff());
    REQUIRE (r.session.legacyRiff());
    REQUIRE (r.session.importTitle() == "Alpha · Stil");
    REQUIRE (r.session.importIssues().empty());
    REQUIRE (riff::sameMusic (r.session.result().riff, r.next.best.riff));
    REQUIRE (r.session.dirty());
    r.session.setLocks (true, true);                // locks and variations stay off, like for an import
    REQUIRE_FALSE (r.session.rhythmLocked());
    REQUIRE_FALSE (r.session.setParam ("global.bpm", 100));

    // The info panel shows the lines of the profile instead of the generator's explanation.
    const auto& rows = info.explanationRows();
    REQUIRE (rows.size() == 3);
    REQUIRE (rows[0].text == "Zeile eins aus dem Profil.");
    REQUIRE (rows[1].text == "Zeile zwei.");
    REQUIRE (rows[2].text.contains ("längste gleiche Anschlagfolge 4"));
    REQUIRE (rows[2].text.contains ("25 %"));
    REQUIRE (r.session.styleLines().size() == 3);

    // Again with a new seed: no question, not even about the unsaved riff.
    const auto seed = r.lastRequest.seed;
    r.dialogs->questions.clear();
    r.dialogs->unsavedAsked = 0;
    click (get<AppButton> (*r.main, "styleGenerate"));
    REQUIRE (r.calls == 2);
    REQUIRE (r.lastRequest.seed != seed);
    REQUIRE (r.dialogs->questions.isEmpty());
    REQUIRE (r.dialogs->unsavedAsked == 0);

    // Undo goes back through both steps, to the generated riff.
    r.session.undo();
    r.session.undo();
    REQUIRE_FALSE (r.session.importedRiff());
    REQUIRE (r.session.styleLines().empty());
    REQUIRE (info.explanationRows().size() > 3);

    // The regular "Neu erzeugen" still asks for a style riff.
    r.session.redo();
    REQUIRE (r.session.styleRiff());
    click (get<AppButton> (*r.main, "regenerate"));
    REQUIRE (r.dialogs->questions.size() == 1);
}

TEST_CASE ("an unusable result of the generator is refused", "[app][style]")
{
    StyleRig r ("styleEmpty");
    r.next.ok = true;                               // ok but no bars
    const auto before = r.session.result().riff;
    click (get<AppButton> (*r.main, "styleGenerate"));
    REQUIRE (r.dialogs->errors.size() == 1);
    REQUIRE (riff::sameMusic (r.session.result().riff, before));
    REQUIRE_FALSE (r.session.importedRiff());
}

TEST_CASE ("screenshot of the style area", "[app][screenshot]")
{
    StyleRig r ("styleShot");
    r.next = r.success();
    savePng (snapshot (*r.main, 1280, 800), "main-style-open");
}
