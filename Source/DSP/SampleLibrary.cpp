#include "SampleLibrary.h"

#include "../Presets/RenamedFactory.h"

namespace ooz3
{
namespace
{
    const juce::String audioWildcard = "*.wav;*.aif;*.aiff;*.flac;*.ogg";

    juce::Array<juce::File> audioFilesIn (const juce::File& dir)
    {
        auto files = dir.findChildFiles (juce::File::findFiles, false, audioWildcard);
        files.sort();
        return files;
    }
}

SampleLibrary::SampleLibrary() : root (locate()) {}

juce::File SampleLibrary::locate()
{
    const auto binary = juce::File::getSpecialLocation (juce::File::currentExecutableFile);

    // VST3: OOZ3.vst3/Contents/x86_64-win/OOZ3.vst3 -> OOZ3.vst3/Contents/Resources/Samples
    // Standalone: <folder>/OOZ3.exe -> <folder>/Samples
    for (auto candidate : { binary.getParentDirectory().getParentDirectory().getChildFile ("Resources").getChildFile ("Samples"),
                            binary.getParentDirectory().getChildFile ("Samples") })
        if (candidate.isDirectory())
            return candidate;

   #ifdef OOZ3_DEV_SAMPLES_DIR
    // Development tools (tests, UI snapshots) read straight from the source tree.
    return juce::File (OOZ3_DEV_SAMPLES_DIR);
   #else
    return {};
   #endif
}

juce::StringArray SampleLibrary::getCategories() const
{
    juce::StringArray names;
    for (auto& d : root.findChildFiles (juce::File::findDirectories, false))
        names.add (d.getFileName());
    names.sort (true);
    return names;
}

juce::Array<juce::File> SampleLibrary::getFiles (const juce::String& category) const
{
    return audioFilesIn (root.getChildFile (category));
}

juce::File SampleLibrary::resolve (const juce::String& reference) const
{
    if (reference.startsWith (prefix))
    {
        const auto path = reference.fromFirstOccurrenceOf (prefix, false, false);
        for (const auto& [oldName, newName] : renamedSamples)
            if (path == oldName)
                return root.getChildFile (newName);
        return root.getChildFile (path);
    }
    return juce::File (reference);
}

juce::String SampleLibrary::toReference (const juce::File& file) const
{
    if (root != juce::File() && file.isAChildOf (root))
        return prefix + file.getRelativePathFrom (root).replaceCharacter ('\\', '/');
    return file.getFullPathName();
}

juce::Array<juce::File> SampleLibrary::siblings (const juce::File& file)
{
    return audioFilesIn (file.getParentDirectory());
}
} // namespace ooz3
