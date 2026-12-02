// LinkDrop - AGPL-3.0 (see LICENSE)
//
// The LinkDrop app: the plug-in's UI in a single window, with no audio engine.
// It works next to any DAW (FL Studio, Ableton Live, Bitwig, Pro Tools...)
// without loading a plug-in: grab a link, then drag the file onto a track.
// It replaces JUCE's default standalone wrapper, which would open an audio
// device and show audio settings we don't need.

#include <juce_audio_processors/juce_audio_processors.h>

#if JucePlugin_Build_Standalone && JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP

#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace linkdrop
{

namespace
{
    /** Where the app keeps its "project": destination, recent grabs, last URL. */
    juce::File appStateFile()
    {
        auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);

       #if JUCE_MAC
        dir = dir.getChildFile ("Application Support");
       #endif

        return dir.getChildFile ("LinkDrop").getChildFile ("LinkDrop App.state");
    }
}

class MainWindow final : public juce::DocumentWindow,
                         private juce::Timer
{
public:
    explicit MainWindow (LinkDropProcessor& p)
        : juce::DocumentWindow (JucePlugin_Name, LinkDropLookAndFeel::background,
                                juce::DocumentWindow::closeButton | juce::DocumentWindow::minimiseButton),
          processor (p)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (processor.createEditorAndMakeActive(), true);
        setResizable (true, false);
        setResizeLimits (LinkDropEditor::minWidth, LinkDropEditor::minHeight,
                         LinkDropEditor::maxWidth, LinkDropEditor::maxHeight);

        auto& settings = processor.getGlobalSettings();

        if (! restoreWindowStateFromString (settings.getAppWindowState()))
            centreWithSize (getWidth(), getHeight());

        setVisible (true);
        setAlwaysOnTop (settings.getAppAlwaysOnTop());

        savedVersion = processor.getStateVersion();
        startTimer (1000);
    }

    ~MainWindow() override
    {
        stopTimer();
        processor.getGlobalSettings().setAppWindowState (getWindowStateAsString());
        clearContentComponent(); // the editor must go before the processor
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

private:
    // Save as soon as something changes, so a crash or force-quit loses nothing.
    void timerCallback() override
    {
        if (const auto v = processor.getStateVersion(); v != savedVersion)
        {
            savedVersion = v;
            saveState (processor);
        }
    }

public:
    static void saveState (LinkDropProcessor& p)
    {
        juce::MemoryBlock block;
        p.getStateInformation (block);

        const auto file = appStateFile();
        file.getParentDirectory().createDirectory();
        file.replaceWithData (block.getData(), block.getSize());
    }

    static void loadState (LinkDropProcessor& p)
    {
        juce::MemoryBlock block;

        if (appStateFile().loadFileAsData (block) && block.getSize() > 0)
            p.setStateInformation (block.getData(), (int) block.getSize());
    }

private:
    LinkDropProcessor& processor;
    int savedVersion = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
};

//==============================================================================
class LinkDropApp final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return JucePlugin_Name; }
    const juce::String getApplicationVersion() override { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override          { return false; }

    void initialise (const juce::String&) override
    {
        constexpr auto type = juce::AudioProcessor::wrapperType_Standalone;
        juce::PluginHostType::jucePlugInClientCurrentWrapperType = type;
        juce::AudioProcessor::setTypeOfNextNewPlugin (type);
        processor = std::make_unique<LinkDropProcessor>();
        juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_Undefined);
        MainWindow::loadState (*processor);
        window = std::make_unique<MainWindow> (*processor);
    }

    void shutdown() override
    {
        window = nullptr;

        if (processor != nullptr)
            MainWindow::saveState (*processor);

        processor = nullptr; // stops any running job and waits for it
    }

    void systemRequestedQuit() override { quit(); }

    void anotherInstanceStarted (const juce::String&) override
    {
        if (window != nullptr)
            window->toFront (true);
    }

private:
    std::unique_ptr<LinkDropProcessor> processor;
    std::unique_ptr<MainWindow> window;
};

} // namespace linkdrop

juce::JUCEApplicationBase* juce_CreateApplication();
juce::JUCEApplicationBase* juce_CreateApplication() { return new linkdrop::LinkDropApp(); }

#endif
