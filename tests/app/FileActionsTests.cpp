#include "export/ProjectFiles.h"
#include "support/UiTestUtils.h"
#include "ui/MainComponent.h"

#include <juce_audio_basics/juce_audio_basics.h>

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

struct FileRig : Rig
{
    explicit FileRig (const char* folder) : dir (freshFolder (folder))
    {
        auto owned = std::make_unique<FakeDialogs>();
        dialogs = owned.get();
        main = std::make_unique<MainComponent> (session, engine, settings, std::move (owned));
        main->setSize (1280, 800);
    }
    void ctrl (char c, bool shift = false)
    {
        REQUIRE (main->keyPressed (juce::KeyPress (c, juce::ModifierKeys::ctrlModifier | (shift ? juce::ModifierKeys::shiftModifier : 0), 0)));
    }
    juce::File dir;
    AppSettings settings;
    FakeDialogs* dialogs = nullptr;
    std::unique_ptr<MainComponent> main;
};
}

TEST_CASE ("project survives saving and opening", "[app][files]")
{
    const auto file = freshFolder ("roundtrip").getChildFile ("a.riffforge");
    Rig r;
    r.session.setParam ("global.bpm", 200);
    r.session.edit ({ riff::EditKind::ToggleAccent, 0, 0 });
    REQUIRE (r.session.dirty());
    juce::String error;
    REQUIRE (saveProjectTo (r.session, file, error));
    REQUIRE (error.isEmpty());
    REQUIRE_FALSE (r.session.dirty());
    const auto riff = r.session.result().riff;
    const auto recipe = r.session.recipe();

    REQUIRE (r.session.selectPreset ("slam"));
    REQUIRE (openProjectFrom (r.session, file, error));
    REQUIRE (riff::sameMusic (riff, r.session.result().riff));
    REQUIRE (recipe == r.session.recipe());
    REQUIRE (r.session.preset()->id == "thrash");
    REQUIRE_FALSE (r.session.dirty());
    REQUIRE_FALSE (r.session.legacyRiff());
}

TEST_CASE ("damaged project files change nothing", "[app][files]")
{
    const auto dir = freshFolder ("damaged");
    Rig r;
    const auto before = r.session.recipe();
    const auto refuse = [&] (const char* name, const juce::String& content)
    {
        INFO (name);
        const auto f = dir.getChildFile (name);
        REQUIRE (f.replaceWithText (content));
        juce::String error;
        REQUIRE_FALSE (openProjectFrom (r.session, f, error));
        REQUIRE (error.isNotEmpty());
        REQUIRE (r.session.recipe() == before);
    };
    refuse ("text.riffforge", "Das ist kein Projekt.");
    refuse ("empty.riffforge", "");
    refuse ("array.riffforge", "[1, 2, 3]");
    refuse ("object.riffforge", "{\"presetId\": 5}");
    refuse ("deep.riffforge", juce::String::repeatedString ("[", 100000));
    juce::String error;
    REQUIRE_FALSE (openProjectFrom (r.session, dir.getChildFile ("missing.riffforge"), error));
    REQUIRE (error.isNotEmpty());
    REQUIRE_FALSE (openProjectFrom (r.session, dir, error));
}

TEST_CASE ("each export writes a readable file", "[app][files]")
{
    const auto dir = freshFolder ("export");
    Rig r;
    juce::String error;

    const auto midi = dir.getChildFile ("a.mid");
    REQUIRE (exportTo (r.session, ExportKind::Midi, midi, error));
    juce::FileInputStream in (midi);
    juce::MidiFile parsed;
    REQUIRE (parsed.readFrom (in));
    REQUIRE (parsed.getNumTracks() == 3);

    const auto xml = dir.getChildFile ("a.musicxml");
    REQUIRE (exportTo (r.session, ExportKind::MusicXml, xml, error));
    const auto doc = juce::parseXML (xml);
    REQUIRE (doc != nullptr);
    REQUIRE (doc->hasTagName ("score-partwise"));

    const auto text = dir.getChildFile ("a.txt");
    REQUIRE (exportTo (r.session, ExportKind::AsciiTab, text, error));
    REQUIRE (text.loadFileAsString().contains ("|"));
    REQUIRE (text.loadFileAsString().contains ("thrash-1-1"));

    for (const auto kind : { ExportKind::Midi, ExportKind::MusicXml, ExportKind::AsciiTab })
    {
        error.clear();
        REQUIRE_FALSE (exportTo (r.session, kind, dir.getChildFile ("gone").getChildFile ("a.x"), error));
        REQUIRE (error.isNotEmpty());
        REQUIRE_FALSE (dir.getChildFile ("gone").exists());
    }
    REQUIRE (exportName (r.session) == "thrash-1-1");
}

TEST_CASE ("export without a riff is refused", "[app][files]")
{
    Rig r (true, nullptr);
    juce::String error;
    REQUIRE_FALSE (exportTo (r.session, ExportKind::Midi, freshFolder ("norif").getChildFile ("a.mid"), error));
    REQUIRE (error.isNotEmpty());
}

TEST_CASE ("save asks for a place once and then reuses it", "[app][files]")
{
    FileRig r ("save");
    r.dialogs->file = r.dir.getChildFile ("mein.riff");             // the extension is added, the dot stays
    r.ctrl ('g');
    r.ctrl ('s');
    REQUIRE (r.dir.getChildFile ("mein.riff.riffforge").existsAsFile());
    REQUIRE (r.dialogs->suggestion.getFileName().endsWith (".riffforge"));
    REQUIRE_FALSE (r.session.dirty());
    REQUIRE (juce::File (r.settings.lastFolder) == r.dir);
    r.dialogs->file = r.dir.getChildFile ("other.riffforge");
    r.ctrl ('g');
    r.ctrl ('s');
    REQUIRE_FALSE (r.dir.getChildFile ("other.riffforge").exists());
    REQUIRE_FALSE (r.session.dirty());
    r.ctrl ('s', true);
    REQUIRE (r.dir.getChildFile ("other.riffforge").existsAsFile());
}

TEST_CASE ("an existing file is never replaced unasked", "[app][files]")
{
    FileRig r ("overwrite");
    const auto existing = r.dir.getChildFile ("a.riffforge");
    REQUIRE (existing.replaceWithText ("alt"));
    r.dialogs->file = r.dir.getChildFile ("a");                     // the save dialog did not see a.riffforge
    r.dialogs->answer = false;
    r.ctrl ('s');
    REQUIRE (r.dialogs->questions.size() == 1);
    REQUIRE (existing.loadFileAsString() == "alt");
    r.dialogs->answer = true;
    r.ctrl ('s');
    REQUIRE (existing.loadFileAsString() != "alt");
}

TEST_CASE ("a preset change does not lead to the old file", "[app][files]")
{
    FileRig r ("presetchange");
    const auto first = r.dir.getChildFile ("a.riffforge");
    r.dialogs->file = first;
    r.ctrl ('s');
    const auto content = first.loadFileAsString();
    auto& box = get<juce::ComboBox> (*r.main, "preset");
    box.setSelectedItemIndex (box.getSelectedItemIndex() == 0 ? 1 : 0, juce::sendNotificationSync);
    REQUIRE (r.session.preset()->id != "thrash");
    r.dialogs->file = r.dir.getChildFile ("b.riffforge");
    r.ctrl ('s');
    REQUIRE (first.loadFileAsString() == content);
    REQUIRE (r.dir.getChildFile ("b.riffforge").existsAsFile());
}

TEST_CASE ("unsaved changes are asked for before they get lost", "[app][files]")
{
    FileRig r ("unsaved");
    int quits = 0;
    const auto quit = [&] { ++quits; };
    r.main->requestQuit (quit);
    REQUIRE (quits == 1);                                           // nothing changed, no question
    REQUIRE (r.dialogs->unsavedAsked == 0);

    r.ctrl ('g');
    const auto riff = r.session.result().riff;
    r.dialogs->unsaved = Dialogs::Unsaved::Cancel;
    r.main->requestQuit (quit);
    auto& box = get<juce::ComboBox> (*r.main, "preset");
    const int shown = box.getSelectedItemIndex();
    box.setSelectedItemIndex (shown == 0 ? 1 : 0, juce::sendNotificationSync);
    r.ctrl ('o');
    REQUIRE (quits == 1);
    REQUIRE (r.dialogs->unsavedAsked == 3);
    REQUIRE (box.getSelectedItemIndex() == shown);
    REQUIRE (riff::sameMusic (riff, r.session.result().riff));

    r.dialogs->unsaved = Dialogs::Unsaved::Save;
    r.main->requestQuit (quit);                                     // the file dialog is cancelled
    REQUIRE (quits == 1);
    r.dialogs->file = r.dir.getChildFile ("a.riffforge");
    r.main->requestQuit (quit);
    REQUIRE (quits == 2);
    REQUIRE (r.dialogs->file.existsAsFile());

    r.ctrl ('g');
    r.dialogs->unsaved = Dialogs::Unsaved::Discard;
    r.main->requestQuit (quit);
    REQUIRE (quits == 3);
}

TEST_CASE ("opening reports errors in a dialog", "[app][files]")
{
    FileRig r ("open");
    r.dialogs->file = r.dir.getChildFile ("bad.riffforge");
    REQUIRE (r.dialogs->file.replaceWithText ("nix"));
    r.ctrl ('o');
    REQUIRE (r.dialogs->errors.size() == 1);
    REQUIRE (r.session.hasRiff());

    juce::String error;
    r.dialogs->file = r.dir.getChildFile ("good.riffforge");
    REQUIRE (saveProjectTo (r.session, r.dialogs->file, error));
    r.ctrl ('o');
    REQUIRE (r.dialogs->errors.size() == 1);
    REQUIRE (r.main->hintText().contains ("good"));
}

TEST_CASE ("export menu writes next to the last folder", "[app][files]")
{
    FileRig r ("exportmenu");
    r.settings.lastFolder = r.dir.getFullPathName();
    r.dialogs->file = r.dir.getChildFile ("x.mid");
    r.main->exportAs (ExportKind::Midi);
    REQUIRE (r.dialogs->suggestion == r.dir.getChildFile ("thrash-1-1.mid"));
    REQUIRE (r.dialogs->file.existsAsFile());
    REQUIRE (r.main->hintText().contains ("x.mid"));
}

TEST_CASE ("dragging creates the MIDI file", "[app][files]")
{
    Rig r;
    MidiDragButton drag (r.session);
    juce::File dragged;
    drag.startDrag = [&] (const juce::File& f) { dragged = f; };
    drag.beginDrag();
    REQUIRE (dragged.existsAsFile());
    REQUIRE (dragged.getFileName() == "thrash-1-1.mid");
    REQUIRE (dragged.getSize() > 0);
    dragged.deleteFile();
}
