#include "export/ProjectFiles.h"

#include "export/MidiFileWriter.h"
#include "state/TabImport.h"

#include "riffcore/AsciiTab.h"
#include "riffcore/MusicXml.h"

namespace riffapp
{
namespace
{
constexpr juce::int64 kMaxTabBytes = 64 * 1024 * 1024;      // PDFs of long songs with many fonts are some MB
constexpr juce::int64 kMaxProjectBytes = 16 * 1024 * 1024;      // PRAXIS: real projects stay far below 1 MB

juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.data(), (int) s.size()); }

/** Writes next to the target first, so a failure never destroys an existing file. */
bool writeBytes (const juce::File& target, const void* data, size_t size, juce::String& error)
{
    if (! target.getParentDirectory().isDirectory())
    {
        error = utf8 ("Den Ordner gibt es nicht: ") + target.getParentDirectory().getFullPathName();
        return false;
    }
    if (target.isDirectory() || ! target.replaceWithData (data, size))
    {
        error = utf8 ("Die Datei ließ sich nicht schreiben: ") + target.getFullPathName()
                + utf8 ("\nVielleicht ist sie schreibgeschützt oder in einem anderen Programm geöffnet.");
        return false;
    }
    return true;
}
}

juce::String exportName (const Session& s)
{
    if (s.importedRiff())
    {
        const auto name = juce::File::createLegalFileName (utf8 (s.importTitle()).trim());
        return name.isEmpty() ? juce::String ("tab") : name;
    }
    const auto* p = s.preset();
    const auto& seeds = s.request().seeds;
    return juce::File::createLegalFileName ((p != nullptr ? utf8 (p->id) : juce::String ("riff")) + "-" + juce::String (seeds.rhythm) + "-"
                                            + juce::String (seeds.pitch));
}

juce::String exportExtension (ExportKind kind)
{
    return kind == ExportKind::Midi ? ".mid" : kind == ExportKind::MusicXml ? ".musicxml" : ".txt";
}

juce::String asciiTabText (const Session& s)
{
    riff::AsciiOptions o;
    o.title = exportName (s).toStdString();
    return s.hasRiff() ? utf8 (riff::toAsciiTab (s.result().riff, o)) : juce::String();
}

bool saveProjectTo (Session& session, const juce::File& file, juce::String& error)
{
    if (! session.hasRiff())
    {
        error = utf8 ("Es gibt noch kein Riff zum Speichern.");
        return false;
    }
    const auto text = riff::toJson (session.toProject()).dump (2, ' ', false, riff::Json::error_handler_t::replace);
    if (! writeBytes (file, text.data(), text.size(), error))
        return false;
    session.markSaved();
    return true;
}

bool openProjectFrom (Session& session, const juce::File& file, juce::String& error)
{
    if (! file.existsAsFile())
    {
        error = utf8 ("Die Datei gibt es nicht: ") + file.getFullPathName();
        return false;
    }
    juce::MemoryBlock data;
    if (file.getSize() > kMaxProjectBytes || ! file.loadFileAsData (data))
    {
        error = utf8 ("Die Datei ist zu groß oder nicht lesbar: ") + file.getFileName();
        return false;
    }
    const auto* text = static_cast<const char*> (data.getData());
    const auto json = riff::Json::parse (text, text + data.getSize(), nullptr, false);
    riff::ProjectFile project;
    std::vector<riff::JsonError> errors;
    if (json.is_discarded() || ! json.is_object() || ! riff::fromJson (json, project, errors))
    {
        error = utf8 ("„") + file.getFileName() + utf8 ("“ ist keine gültige Riff-Forge-Datei oder beschädigt.");
        if (! errors.empty())
            error << utf8 ("\nErste fehlerhafte Stelle: ") << utf8 (errors.front().path) << " (" << utf8 (errors.front().message) << ")";
        return false;
    }
    if (const auto reasons = session.loadProject (project); ! reasons.empty())
    {
        error = utf8 (reasons.front());
        return false;
    }
    return true;
}

bool importTabFrom (Session& session, const juce::File& file, juce::String& error)
{
    if (! file.existsAsFile())
    {
        error = utf8 ("Die Datei gibt es nicht: ") + file.getFullPathName();
        return false;
    }
    juce::MemoryBlock data;
    if (file.getSize() > kMaxTabBytes || ! file.loadFileAsData (data))
    {
        error = utf8 ("Die Datei ist zu groß oder nicht lesbar: ") + file.getFileName();
        return false;
    }
    const std::string bytes (static_cast<const char*> (data.getData()), data.getSize());
    const auto title = file.getFileNameWithoutExtension().toStdString();
    const bool text = file.hasFileExtension (kRiffTextExtension);
    auto result = text ? importTabRiffText (bytes, title) : importTabPdf (bytes);
    if (! result.song)
    {
        error = utf8 ("„") + file.getFileName() + utf8 ("“ ließ sich nicht importieren.\n") + utf8 (result.error);
        return false;
    }
    if (result.song->title.empty())
        result.song->title = title;
    if (! session.importSong (std::move (*result.song)))
    {
        error = utf8 ("Das Riff aus „") + file.getFileName() + utf8 ("“ ließ sich nicht übernehmen.");
        return false;
    }
    return true;
}

bool exportTo (const Session& session, ExportKind kind, const juce::File& file, juce::String& error)
{
    if (! session.hasRiff())
    {
        error = utf8 ("Es gibt noch kein Riff zum Exportieren.");
        return false;
    }
    if (kind == ExportKind::Midi)
    {
        juce::MemoryOutputStream out;
        if (! buildMidiFile (session.exportPerformance()).writeTo (out))
        {
            error = utf8 ("Die MIDI-Daten ließen sich nicht erzeugen.");
            return false;
        }
        return writeBytes (file, out.getData(), out.getDataSize(), error);
    }
    std::string text;
    if (kind == ExportKind::MusicXml)
    {
        riff::MusicXmlOptions o;
        o.title = exportName (session).toStdString();
        o.repeats = session.importedRiff() ? 1 : session.request().params.global.repeats;
        text = riff::toMusicXml (session.result().riff, o);
    }
    else
        text = asciiTabText (session).toStdString();
    return writeBytes (file, text.data(), text.size(), error);
}
}
