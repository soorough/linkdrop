// LinkDrop - AGPL-3.0 (see LICENSE)
#pragma once

#include <juce_core/juce_core.h>

/** Turns a POSIX-style absolute path from a test into an absolute path on
    this platform ("/tmp/a.wav" stays as is on macOS, becomes C:\tmp\a.wav on Windows). */
inline juce::File testFile (const juce::String& posixPath)
{
   #if JUCE_WINDOWS
    return juce::File ("C:" + posixPath.replaceCharacter ('/', '\\'));
   #else
    return juce::File (posixPath);
   #endif
}

inline juce::String testPath (const juce::String& posixPath)
{
    return testFile (posixPath).getFullPathName();
}
