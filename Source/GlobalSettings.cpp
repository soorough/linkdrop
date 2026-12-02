// LinkDrop - AGPL-3.0 (see LICENSE)
#include "GlobalSettings.h"

namespace linkdrop
{

namespace
{
    constexpr const char* ytDlpKey = "ytDlpPath";
    constexpr const char* ffmpegKey = "ffmpegPath";
    constexpr const char* onTopKey = "appAlwaysOnTop";
    constexpr const char* windowKey = "appWindowState";
}

GlobalSettings::GlobalSettings()
{
    juce::PropertiesFile::Options options;
    options.applicationName = "LinkDrop";
    options.folderName = "LinkDrop";
    options.filenameSuffix = ".settings";
    options.osxLibrarySubFolder = "Application Support";
    options.storageFormat = juce::PropertiesFile::storeAsXML;
    options.processLock = nullptr;
    options.millisecondsBeforeSaving = 0;

    props = std::make_unique<juce::PropertiesFile> (options);
}

juce::String GlobalSettings::getYtDlpOverride() const  { return props->getValue (ytDlpKey); }
juce::String GlobalSettings::getFfmpegOverride() const { return props->getValue (ffmpegKey); }

void GlobalSettings::setYtDlpOverride (const juce::String& path)
{
    props->setValue (ytDlpKey, path.trim());
    props->saveIfNeeded();
}

void GlobalSettings::setFfmpegOverride (const juce::String& path)
{
    props->setValue (ffmpegKey, path.trim());
    props->saveIfNeeded();
}

bool GlobalSettings::getAppAlwaysOnTop() const          { return props->getBoolValue (onTopKey, false); }
juce::String GlobalSettings::getAppWindowState() const  { return props->getValue (windowKey); }

void GlobalSettings::setAppAlwaysOnTop (bool onTop)
{
    props->setValue (onTopKey, onTop);
    props->saveIfNeeded();
}

void GlobalSettings::setAppWindowState (const juce::String& state)
{
    props->setValue (windowKey, state);
    props->saveIfNeeded();
}

} // namespace linkdrop
