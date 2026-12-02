// LinkDrop - AGPL-3.0 (see LICENSE)
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

namespace linkdrop
{
    class LinkDropLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LinkDropLookAndFeel();

        static const juce::Colour background, panel, panelHi, text, textDim, accent, error, ok;

        void drawProgressBar (juce::Graphics&, juce::ProgressBar&, int width, int height,
                              double progress, const juce::String& textToShow) override;
    };

    class SettingsPanel;
    class RecentList;
}

class LinkDropEditor final : public juce::AudioProcessorEditor,
                             public juce::DragAndDropContainer,
                             public juce::FileDragAndDropTarget,
                             public juce::TextDragAndDropTarget,
                             private juce::Timer
{
public:
    explicit LinkDropEditor (LinkDropProcessor&);
    ~LinkDropEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    // Dropping a link (text from a browser, or a .webloc/.url file) onto the window.
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override  { setDropHighlight (true); }
    void fileDragExit (const juce::StringArray&) override             { setDropHighlight (false); }
    bool isInterestedInTextDrag (const juce::String& text) override;
    void textDropped (const juce::String& text, int, int) override;
    void textDragEnter (const juce::String&, int, int) override       { setDropHighlight (true); }
    void textDragExit (const juce::String&) override                  { setDropHighlight (false); }

    LinkDropProcessor& getProcessor() { return audioProcessor; }
    void showMessage (const juce::String& message, bool isError);

private:
    void timerCallback() override;
    void grab();
    void acceptDroppedLink (const juce::String& link);
    void chooseDestination();
    void refreshDestination();
    void setDropHighlight (bool);
    void showSettings (bool);

    LinkDropProcessor& audioProcessor;
    linkdrop::LinkDropLookAndFeel lookAndFeel;

    juce::Label title { {}, "LinkDrop" };
    juce::TextButton settingsButton { "Settings" };

    juce::TextEditor urlBox;
    juce::TextButton grabButton { "Grab audio" };

    double progress = 0.0;
    juce::ProgressBar progressBar { progress };
    juce::TextButton cancelButton { "Cancel" };
    juce::Label statusLine;

    juce::Label destinationLabel;
    juce::TextButton changeDestinationButton { "Change..." };
    juce::TextButton openDestinationButton { "Open" };

    juce::Label recentHeader { {}, "Recent grabs - drag a row onto a track" };
    juce::TextButton clearRecentButton { "Clear" };
    std::unique_ptr<linkdrop::RecentList> recentList;

    std::unique_ptr<linkdrop::SettingsPanel> settingsPanel;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TooltipWindow tooltipWindow { this, 700 };

    juce::String localMessage; // validation errors etc. shown until the next job starts
    bool localMessageIsError = false;
    bool wasBusy = false;
    int lastStateVersion = -1;
    bool dropHighlight = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LinkDropEditor)
};
