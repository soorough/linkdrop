// LinkDrop - AGPL-3.0 (see LICENSE)
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Core/LinkDropState.h"
#include "GlobalSettings.h"
#include "Grabber.h"

class LinkDropProcessor final : public juce::AudioProcessor
{
public:
    LinkDropProcessor();
    ~LinkDropProcessor() override;

    //==============================================================================
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer&) override;
    bool supportsDoublePrecisionProcessing() const override { return true; }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    // Message-thread API used by the editor.

    struct Tools
    {
        juce::File ytDlp, ffmpeg;
    };

    Tools locateTools() const;

    /** Validates, locates tools and starts a grab. Returns an error message, or {} on success. */
    juce::String startGrab (const juce::String& urlText);

    /** Starts "yt-dlp -U". Returns an error message, or {} on success. */
    juce::String startUpdate();

    void cancelJob()                              { grabber.cancel(); }
    linkdrop::Grabber::Status getJobStatus() const { return grabber.getStatus(); }

    linkdrop::LinkDropState getState() const;
    int getStateVersion() const noexcept          { return stateVersion.load(); }

    void setDestination (const juce::File& folder);
    void setLastUrl (const juce::String& url);
    void removeRecent (const juce::File& file);
    void clearRecent();

    linkdrop::GlobalSettings& getGlobalSettings() { return *globalSettings; }

private:
    template <typename Fn>
    void modifyState (Fn&& fn);

    juce::SharedResourcePointer<linkdrop::GlobalSettings> globalSettings;

    mutable juce::CriticalSection stateLock;
    linkdrop::LinkDropState state;
    std::atomic<int> stateVersion { 0 };

    linkdrop::Grabber grabber; // declared last: destroyed (and joined) first

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LinkDropProcessor)
};
