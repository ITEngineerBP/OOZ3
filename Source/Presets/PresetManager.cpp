#include "PresetManager.h"

#include "RenamedFactory.h"

namespace ooz3
{
PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s)
    : state (s), presets (createFactoryPresets())
{
    numFactory = (int) presets.size();
    rescanUserPresets();
}

juce::File PresetManager::getUserFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("OOZ3").getChildFile ("Presets");
}

juce::StringArray PresetManager::getCategories() const
{
    juce::StringArray cats;
    for (auto& p : presets)
        cats.addIfNotAlreadyThere (p.category);
    return cats;
}

void PresetManager::rescanUserPresets()
{
    const juce::String currentName = juce::isPositiveAndBelow (getCurrentIndex(), size()) ? get (getCurrentIndex()).name : juce::String();
    const bool currentWasUser = isUserPreset (getCurrentIndex());

    presets.resize ((size_t) numFactory);

    auto files = getUserFolder().findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension);
    files.sort();
    for (auto& f : files)
        presets.push_back ({ f.getFileNameWithoutExtension(), userCategory, {}, f });

    // Keep pointing at the same preset if its index moved.
    if (currentWasUser)
    {
        for (int i = numFactory; i < size(); ++i)
            if (get (i).name == currentName)
                current = i;
    }
    current = juce::jlimit (0, size() - 1, current.load());

    state.processor.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withProgramChanged (true));
}

void PresetManager::applyValue (juce::RangedAudioParameter& param, float plainValue)
{
    // No change gestures: a preset load is a program change, not a user edit, so it mustn't add one
    // undo step (or automation point, when recording) per parameter in the host. Unchanged
    // parameters are skipped so only real differences reach the host.
    const float normalised = param.convertTo0to1 (plainValue);
    if (std::abs (param.getValue() - normalised) > 1.0e-6f)
        param.setValueNotifyingHost (normalised);
}

void PresetManager::load (int index)
{
    if (! juce::isPositiveAndBelow (index, size()))
        return;

    const auto& preset = presets[(size_t) index];
    std::unique_ptr<juce::XmlElement> xml;

    if (preset.file != juce::File())
    {
        xml = juce::XmlDocument::parse (preset.file);
        if (xml == nullptr || ! xml->hasTagName ("OOZ3Preset"))
        {
            current = index; // unreadable: leave the sound alone, but let Next/Previous step past it
            return;
        }
    }

    for (auto* p : state.processor.getParameters())
    {
        auto* param = dynamic_cast<juce::RangedAudioParameter*> (p);
        if (param == nullptr)
            continue;

        float value = param->convertFrom0to1 (param->getDefaultValue());

        if (xml != nullptr)
        {
            if (auto* e = xml->getChildByAttribute ("id", param->getParameterID()))
                value = (float) e->getDoubleAttribute ("value", value);
        }
        else
        {
            for (auto& [id, v] : preset.values)
                if (param->getParameterID() == id)
                    value = v;
        }

        applyValue (*param, value);
    }

    // A preset is the whole sound, including the sample osc's file (empty clears it).
    if (setSamplePath)
        setSamplePath (xml != nullptr ? xml->getStringAttribute ("samplePath") : preset.sample);

    select (index);
    state.processor.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withProgramChanged (true));
}

void PresetManager::select (int index)
{
    current = index;
    state.state.setProperty (indexProperty, index, nullptr);
    state.state.setProperty (nameProperty, get (index).name, nullptr);
    state.state.setProperty (isUserProperty, isUserPreset (index), nullptr);
}

juce::String PresetManager::saveUserPreset (const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty())
        return "Please enter a name.";

    auto folder = getUserFolder();
    if (! folder.createDirectory())
        return "Couldn't create " + folder.getFullPathName();

    juce::XmlElement xml ("OOZ3Preset");
    xml.setAttribute ("name", name);
    xml.setAttribute ("version", 1);
    if (getSamplePath)
        xml.setAttribute ("samplePath", getSamplePath());

    for (auto* p : state.processor.getParameters())
        if (auto* param = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            auto* e = xml.createNewChildElement ("PARAM");
            e->setAttribute ("id", param->getParameterID());
            e->setAttribute ("value", param->convertFrom0to1 (param->getValue()));
        }

    const auto file = folder.getChildFile (name + fileExtension);
    if (! xml.writeTo (file))
        return "Couldn't write " + file.getFullPathName();

    rescanUserPresets();
    for (int i = numFactory; i < size(); ++i)
        if (get (i).file == file)
            select (i);

    return {};
}

bool PresetManager::deleteUserPreset (int index)
{
    if (! isUserPreset (index) || ! get (index).file.deleteFile())
        return false;

    const bool wasCurrent = index == getCurrentIndex();
    rescanUserPresets();
    if (wasCurrent)
        select (0);
    return true;
}

void PresetManager::syncFromState()
{
    // Prefer the stored name: user preset indices shift as files are added or removed. Search only the
    // factory or user half, so a user preset named like a factory one reopens as the user preset.
    // Projects saved before the flag existed fall back to "user if its index was past the factory list".
    juce::String name = state.state.getProperty (nameProperty).toString();
    const int index = state.state.getProperty (indexProperty, 0);
    const bool wasUser = state.state.getProperty (isUserProperty, index >= numFactory);

    if (! wasUser)
        for (const auto& [oldName, newName] : renamedPresets)
            if (name == oldName)
            {
                name = newName;
                break;
            }

    const int first = wasUser ? numFactory : 0;
    const int last = wasUser ? size() : numFactory;
    for (int i = first; i < last; ++i)
        if (name.isNotEmpty() && get (i).name == name)
        {
            current = i;
            return;
        }

    current = juce::jlimit (0, size() - 1, index);
}
} // namespace ooz3
