#include "export/ProjectFiles.h"
#include "state/TabImport.h"
#include "support/UiTestUtils.h"
#include "ui/MainComponent.h"

#include "riffcore/RiffText.h"

#include <chrono>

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

/** Synthetic riff text: the riff the rig generated, bars repeated n times. */
std::string riffText (const Rig& r, int copies = 1)
{
    const auto text = riff::printRiffText (r.session.result().riff, false);
    if (copies == 1)
        return text;
    const auto firstBar = text.find ('|');
    const auto head = text.substr (0, text.rfind ('\n', firstBar) + 1);
    const auto body = text.substr (head.size());
    std::string out = head;
    for (int i = 0; i < copies; ++i)
        out += body;
    return out;
}

struct ImportRig : Rig
{
    explicit ImportRig (const char* folder) : dir (freshFolder (folder))
    {
        auto owned = std::make_unique<FakeDialogs>();
        dialogs = owned.get();
        main = std::make_unique<MainComponent> (session, engine, settings, std::move (owned));
        main->setSize (1280, 800);
    }
    juce::File dir;
    AppSettings settings;
    FakeDialogs* dialogs = nullptr;
    std::unique_ptr<MainComponent> main;
};
}

TEST_CASE ("an imported rifftext becomes the riff of the session", "[app][import]")
{
    Rig r;
    const auto generated = r.session.result().riff;
    const auto imported = importTabRiffText (riffText (r), "Mein Song");
    REQUIRE (imported.song);
    REQUIRE (imported.error.empty());

    REQUIRE_FALSE (r.session.importedRiff());
    REQUIRE (r.session.importSong (*imported.song));
    REQUIRE (r.session.importedRiff());
    REQUIRE (r.session.legacyRiff());               // no recipe behind it: nothing can be edited or regenerated bar by bar
    REQUIRE (r.session.importTitle() == "Mein Song");
    REQUIRE (r.session.importIssues().empty());
    REQUIRE (riff::sameMusic (r.session.result().riff, imported.song->riff));
    REQUIRE (r.session.dirty());
    REQUIRE (r.session.notice().find ("Mein Song") != std::string::npos);
    REQUIRE (r.session.playbackPerformance() != nullptr);

    // Nothing that works on a recipe may change it.
    r.session.setLocks (true, false);
    REQUIRE_FALSE (r.session.rhythmLocked());
    REQUIRE_FALSE (r.session.setParam ("global.bpm", 100));
    r.session.applyVariation ({ riff::OpId::RhDisplace, 0 }, 0);
    r.session.regenerateBar (0);
    REQUIRE (riff::sameMusic (r.session.result().riff, imported.song->riff));

    r.session.undo();
    REQUIRE_FALSE (r.session.importedRiff());
    REQUIRE (riff::sameMusic (r.session.result().riff, generated));
    r.session.redo();
    REQUIRE (r.session.importedRiff());

    r.session.regenerate();
    REQUIRE_FALSE (r.session.importedRiff());
    REQUIRE_FALSE (r.session.legacyRiff());
    REQUIRE (r.session.importTitle().empty());
}

TEST_CASE ("the issues of an import stay readable", "[app][import]")
{
    Rig r;
    auto song = *importTabRiffText (riffText (r), "Test").song;
    song.issues = { { 3, 2, "Zahl unleserlich" }, { 0, 0, "Tempo geraten" }, { 5, 0, "Takt ohne Nummer" } };
    REQUIRE (r.session.importSong (song));
    REQUIRE (r.session.importIssues().size() == 3);
    REQUIRE (issueText (r.session.importIssues()[0]) == "Takt 3, Saite 2: Zahl unleserlich");
    REQUIRE (issueText (r.session.importIssues()[1]) == "Tempo geraten");
    REQUIRE (issueText (r.session.importIssues()[2]) == "Takt 5: Takt ohne Nummer");
    REQUIRE (r.session.notice().find ("3 Stellen") != std::string::npos);
}

TEST_CASE ("a song without bars or without a preset is refused", "[app][import]")
{
    Rig r;
    riff::import::Song empty;
    REQUIRE_FALSE (r.session.importSong (empty));
    REQUIRE_FALSE (r.session.importedRiff());
    Session bare ([] { return std::uint64_t { 1 }; });
    REQUIRE_FALSE (bare.importSong (*importTabRiffText (riffText (r), "x").song));
}

TEST_CASE ("broken tab files give an error and change nothing", "[app][import]")
{
    const auto pdf = importTabPdf ("das ist kein PDF");
    REQUIRE_FALSE (pdf.song);
    REQUIRE (pdf.error.find ("PDF") != std::string::npos);
    REQUIRE_FALSE (importTabPdf ("").song);
    REQUIRE_FALSE (importTabPdf ("%PDF-1.4\n1 0 obj\n<< /Type /Catalog >>\nendobj\ntrailer\n<< /Root 1 0 R >>\n%%EOF").song);
    REQUIRE_FALSE (importTabPdf (std::string ("%PDF-1.7\n") + std::string (5000, '\0')).song);

    const auto text = importTabRiffText ("riff v1\nnoch kein Takt\n", "x");
    REQUIRE_FALSE (text.song);
    REQUIRE (text.error.find ("Zeile") != std::string::npos);
    REQUIRE_FALSE (importTabRiffText ("", "x").song);

    const auto dir = freshFolder ("importBroken");
    Rig r;
    const auto before = r.session.result().riff;
    const auto refuse = [&] (const char* name, const juce::String& content)
    {
        INFO (name);
        const auto f = dir.getChildFile (name);
        REQUIRE (f.replaceWithText (content));
        juce::String error;
        REQUIRE_FALSE (importTabFrom (r.session, f, error));
        REQUIRE (error.contains (name));
        REQUIRE_FALSE (r.session.importedRiff());
        REQUIRE (riff::sameMusic (r.session.result().riff, before));
    };
    refuse ("kaputt.pdf", "%PDF-1.4 abgeschnitten");
    refuse ("leer.pdf", "");
    refuse ("kaputt.rifftext", "Das ist kein RiffText.");
    juce::String error;
    REQUIRE_FALSE (importTabFrom (r.session, dir.getChildFile ("fehlt.pdf"), error));
    REQUIRE (error.isNotEmpty());
    REQUIRE_FALSE (importTabFrom (r.session, dir, error));
}

TEST_CASE ("importing a file names the riff after it", "[app][import]")
{
    const auto dir = freshFolder ("importFile");
    Rig r;
    const auto file = dir.getChildFile ("Mein Lied.rifftext");
    REQUIRE (file.replaceWithText (juce::String (riffText (r))));
    juce::String error;
    REQUIRE (importTabFrom (r.session, file, error));
    REQUIRE (error.isEmpty());
    REQUIRE (r.session.importTitle() == "Mein Lied");
    REQUIRE (exportName (r.session) == "Mein Lied");

    // The imported riff exports like a generated one.
    for (const auto kind : { ExportKind::Midi, ExportKind::MusicXml, ExportKind::AsciiTab })
        REQUIRE (exportTo (r.session, kind, dir.getChildFile ("out" + exportExtension (kind)), error));
    REQUIRE (dir.getChildFile ("out.txt").loadFileAsString().contains ("|"));

    // And it survives a project file as a stored riff.
    const auto project = dir.getChildFile ("p.riffforge");
    REQUIRE (saveProjectTo (r.session, project, error));
    const auto riff = r.session.result().riff;
    REQUIRE (r.session.selectPreset ("slam"));
    REQUIRE (openProjectFrom (r.session, project, error));
    REQUIRE (riff::sameMusic (r.session.result().riff, riff));
}

TEST_CASE ("the import action asks for a file and replaces the riff", "[app][import]")
{
    ImportRig r ("importAction");
    const auto file = r.dir.getChildFile ("lied.rifftext");
    REQUIRE (file.replaceWithText (juce::String (riffText (r))));
    r.dialogs->file = file;
    REQUIRE (r.main->keyPressed (juce::KeyPress ('i', juce::ModifierKeys::ctrlModifier, 0)));
    REQUIRE (r.session.importedRiff());
    REQUIRE (r.session.importTitle() == "lied");
    REQUIRE (r.dialogs->errors.isEmpty());
    REQUIRE (r.dialogs->issuesShown == 0);          // nothing to check
    REQUIRE (juce::File (r.settings.lastFolder) == r.dir);

    click (get<juce::Button> (*r.main, "import"));
    REQUIRE (r.session.importedRiff());

    // Cancel in the file dialog changes nothing.
    r.dialogs->file = juce::File();
    const auto riff = r.session.result().riff;
    r.main->importTab();
    REQUIRE (riff::sameMusic (r.session.result().riff, riff));

    // An unreadable file is an error dialog.
    const auto bad = r.dir.getChildFile ("kaputt.pdf");
    REQUIRE (bad.replaceWithText ("nein"));
    r.dialogs->file = bad;
    r.session.markSaved();
    r.main->importTab();
    REQUIRE (r.dialogs->errors.size() == 1);
    REQUIRE (r.dialogs->errors[0].contains ("kaputt.pdf"));
    REQUIRE (riff::sameMusic (r.session.result().riff, riff));
}

TEST_CASE ("unsaved changes are asked about before an import", "[app][import]")
{
    ImportRig r ("importUnsaved");
    const auto file = r.dir.getChildFile ("lied.rifftext");
    REQUIRE (file.replaceWithText (juce::String (riffText (r))));
    r.dialogs->file = file;
    r.session.setParam ("global.bpm", 200);
    REQUIRE (r.session.dirty());
    r.dialogs->unsaved = Dialogs::Unsaved::Cancel;
    r.main->importTab();
    REQUIRE (r.dialogs->unsavedAsked == 1);
    REQUIRE_FALSE (r.session.importedRiff());
    r.dialogs->unsaved = Dialogs::Unsaved::Discard;
    r.main->importTab();
    REQUIRE (r.session.importedRiff());
}

TEST_CASE ("an imported riff is only replaced after a yes", "[app][import]")
{
    ImportRig r ("importRegenerate");
    REQUIRE (r.session.importSong (*importTabRiffText (riffText (r), "Lied").song));
    r.dialogs->answer = false;
    REQUIRE (r.main->keyPressed (juce::KeyPress ('g', juce::ModifierKeys::ctrlModifier, 0)));
    REQUIRE (r.dialogs->questions.size() == 1);
    REQUIRE (r.session.importedRiff());
    click (get<juce::Button> (*r.main, "regenerate"));
    REQUIRE (r.session.importedRiff());
    r.dialogs->answer = true;
    click (get<juce::Button> (*r.main, "regenerate"));
    REQUIRE_FALSE (r.session.importedRiff());
}

TEST_CASE ("the check list can be opened again from the tab view", "[app][import]")
{
    ImportRig r ("importIssues");
    auto song = *importTabRiffText (riffText (r), "Lied").song;
    song.issues = { { 2, 1, "Unsicher" } };
    REQUIRE (r.session.importSong (song));
    auto& button = get<juce::Button> (*r.main, "issues");
    REQUIRE (button.isVisible());
    click (button);
    REQUIRE (r.dialogs->issuesShown == 1);
    REQUIRE (r.dialogs->shownIssues.size() == 1);

    REQUIRE (r.session.importSong (*importTabRiffText (riffText (r), "Zwei").song));
    r.main->showIssues();
    REQUIRE (r.dialogs->shownIssues.empty());       // shown as "nichts zu prüfen"

    r.session.undo();
    r.session.undo();
    REQUIRE_FALSE (button.isVisible());
}

TEST_CASE ("the issue list window draws every row", "[app][import]")
{
    Rig r;
    std::vector<riff::import::Issue> issues { { 3, 2, "Zahl nicht lesbar" }, { 0, 0, "Tempo nicht gefunden" }, { 12, 0, "Taktstrich unsicher, Takt wurde geteilt" } };
    int shown = 0;
    auto list = makeIssueList (issues, [&shown] (int bar) { shown = bar; });
    const auto image = snapshot (*list, 640, 440);
    REQUIRE_FALSE (singleColour (image));
    savePng (image, "issue-list");
    auto& rows = get<juce::ListBox> (*list, "issueRows");
    rows.selectRow (0);
    REQUIRE (shown == 3);
    auto none = makeIssueList ({}, {});
    REQUIRE_FALSE (singleColour (snapshot (*none, 640, 440)));
}

TEST_CASE ("a long song shows and plays", "[app][import]")
{
    ImportRig r ("importLong");
    const auto text = riffText (r, 150);
    const auto begin = std::chrono::steady_clock::now();
    const auto imported = importTabRiffText (text, "Lang");
    REQUIRE (imported.song);
    REQUIRE (imported.song->riff.bars.size() >= 400);
    REQUIRE (r.session.importSong (*imported.song));
    r.main->resized();
    const auto millis = std::chrono::duration_cast<std::chrono::milliseconds> (std::chrono::steady_clock::now() - begin).count();
    WARN ("took " << millis << " ms");
    REQUIRE (millis < 5000);
    savePng (snapshot (*r.main, 1280, 800), "import-long");
    auto& tab = get<juce::Component> (*r.main, "tabView");
    REQUIRE (tab.isVisible());
    REQUIRE_FALSE (singleColour (snapshot (*r.main, 1280, 800)));
    REQUIRE (r.session.playbackPerformance() != nullptr);
}
