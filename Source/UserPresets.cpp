#include "UserPresets.h"

namespace sporalia
{

static juce::File& presetFolderSlot()
{
    static juce::File folder;
    return folder;
}

void setUserPresetFolder (const juce::File& folder)
{
    presetFolderSlot() = folder;
}

juce::File userPresetFolder()
{
    auto& slot = presetFolderSlot();

    if (slot == juce::File())
        slot = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("trockenmoos")
                   .getChildFile ("Sporalia")
                   .getChildFile ("Presets");

    if (! slot.isDirectory())
        slot.createDirectory();

    return slot;
}

juce::String sanitisePresetName (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());

    // A leading dot hides the file on two of the three platforms, and a
    // trailing one confuses Windows.
    while (clean.startsWithChar ('.') || clean.startsWithChar (' '))
        clean = clean.substring (1);

    while (clean.endsWithChar ('.') || clean.endsWithChar (' '))
        clean = clean.dropLastCharacters (1);

    clean = clean.substring (0, 64).trim();

    // Windows still reserves these for its devices, so a sound called "con"
    // would silently fail to save there. One underscore is cheaper than an
    // explanation, and the same name is then used on every platform.
    static const juce::StringArray reserved {
        "CON", "PRN", "AUX", "NUL",
        "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9",
        "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"
    };

    if (reserved.contains (clean.upToFirstOccurrenceOf (".", false, false).toUpperCase()))
        clean += "_";

    return clean;
}

juce::File userPresetFile (const juce::String& name)
{
    const auto clean = sanitisePresetName (name);

    if (clean.isEmpty())
        return {};

    return userPresetFolder().getChildFile (clean + "." + userPresetExtension());
}

juce::StringArray userPresetNames()
{
    juce::StringArray names;

    for (const auto& f : userPresetFolder().findChildFiles (
             juce::File::findFiles, false, juce::String ("*.") + userPresetExtension()))
        names.add (f.getFileNameWithoutExtension());

    // Case-insensitive, so "Birch" and "birch dust" sit together rather than
    // splitting the list in two.
    names.sortNatural();
    return names;
}

} // namespace sporalia
