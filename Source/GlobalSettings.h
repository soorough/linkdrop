// LinkDrop - AGPL-3.0 (see LICENSE)
#pragma once

#include <juce_data_structures/juce_data_structures.h>

namespace linkdrop
{

/** Machine-wide settings shared by every LinkDrop instance (tool paths are a
    property of the computer, not of a song). Stored in
    ~/Library/Application Support/LinkDrop/LinkDrop.settings.

    Use through juce::SharedResourcePointer<GlobalSettings>. Thread-safe. */
class GlobalSettings
{
public:
    GlobalSettings();

    juce::String getYtDlpOverride() const;
    juce::String getFfmpegOverride() const;
    void setYtDlpOverride (const juce::String& path);
    void setFfmpegOverride (const juce::String& path);

    // LinkDrop app (single-window version) only.
    bool getAppAlwaysOnTop() const;
    void setAppAlwaysOnTop (bool);
    juce::String getAppWindowState() const;
    void setAppWindowState (const juce::String&);

private:
    std::unique_ptr<juce::PropertiesFile> props;
};

} // namespace linkdrop
