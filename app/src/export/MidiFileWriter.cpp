#include "export/MidiFileWriter.h"

namespace riffapp
{
namespace
{
constexpr int kDrumChannel = 10;
constexpr int kDrumNoteTicks = riff::kPpq / 16;
}

juce::MidiFile buildMidiFile (const riff::Performance& perf, const MidiExportOptions& options)
{
    juce::MidiFile file;
    file.setTicksPerQuarterNote (riff::kPpq);

    juce::MidiMessageSequence conductor;
    conductor.addEvent (juce::MidiMessage::textMetaEvent (3, "Tempo"), 0);
    conductor.addEvent (juce::MidiMessage::tempoMetaEvent (60000000 / std::max (1, perf.bpm)), 0);
    riff::TimeSig last { 0, 0 };
    for (const auto& b : perf.bars)
        if (! (b.sig == last))
        {
            conductor.addEvent (juce::MidiMessage::timeSignatureMetaEvent (b.sig.num, b.sig.den), b.start);
            last = b.sig;
        }
    file.addTrack (conductor);

    const int channel = options.guitarChannel;
    juce::MidiMessageSequence guitar;
    guitar.addEvent (juce::MidiMessage::textMetaEvent (3, "Guitar"), 0);
    guitar.addEvent (juce::MidiMessage::programChange (channel, options.guitarProgram), 0);
    for (const auto& n : perf.notes)
    {
        guitar.addEvent (juce::MidiMessage::noteOn (channel, n.midi, static_cast<juce::uint8> (n.velocity)), n.on);
        guitar.addEvent (juce::MidiMessage::noteOff (channel, n.midi), n.off);
    }
    guitar.updateMatchedPairs();
    file.addTrack (guitar);

    if (options.includeDrums)
    {
        juce::MidiMessageSequence drums;
        drums.addEvent (juce::MidiMessage::textMetaEvent (3, "Drum Guide"), 0);
        for (const auto& d : perf.drums)
        {
            const int note = riff::gmDrumNote (d.voice);
            drums.addEvent (juce::MidiMessage::noteOn (kDrumChannel, note, static_cast<juce::uint8> (d.velocity)), d.on);
            drums.addEvent (juce::MidiMessage::noteOff (kDrumChannel, note), d.on + kDrumNoteTicks);
        }
        drums.updateMatchedPairs();
        file.addTrack (drums);
    }
    return file;
}

bool writeMidiFile (const riff::Performance& perf, const juce::File& target, const MidiExportOptions& options,
                    juce::String& error)
{
    if (! target.getParentDirectory().isDirectory())
    {
        error = "Folder does not exist: " + target.getParentDirectory().getFullPathName();
        return false;
    }
    target.deleteFile();                       // FileOutputStream appends to an existing file
    juce::FileOutputStream out (target);
    if (out.failedToOpen())
    {
        error = out.getStatus().getErrorMessage();
        return false;
    }
    if (! buildMidiFile (perf, options).writeTo (out))
    {
        error = "Could not write " + target.getFullPathName();
        return false;
    }
    out.flush();
    return true;
}

juce::File writeTempMidi (const riff::Performance& perf, const juce::String& baseName, const MidiExportOptions& options)
{
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("riff-forge");
    if (! dir.createDirectory().wasOk())
        return {};
    const auto file = dir.getChildFile (juce::File::createLegalFileName (baseName) + ".mid");
    juce::String error;
    return writeMidiFile (perf, file, options, error) ? file : juce::File();
}
}
