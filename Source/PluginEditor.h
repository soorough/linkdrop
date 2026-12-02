// LinkDrop - AGPL-3.0 (see LICENSE)
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

namespace linkdrop
{
    /** Palette and widget styling shared by every LinkDrop component. */
    class LinkDropLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LinkDropLookAndFeel();

        static const juce::Colour background, panel, panelHi, line, text, textDim, accent, accent2, error, ok;

        /** The cyan-to-magenta gradient used for the logo, Grab button and progress. */
        static juce::ColourGradient accentGradient (juce::Rectangle<float> area);

        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
        juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
        void fillTextEditorBackground (juce::Graphics&, int width, int height, juce::TextEditor&) override;
        void drawTextEditorOutline (juce::Graphics&, int width, int height, juce::TextEditor&) override;
        void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int width, int height,
                            bool isScrollbarVertical, int thumbStartPosition, int thumbSize,
                            bool isMouseOver, bool isMouseDown) override;
        juce::Font getPopupMenuFont() override;
        juce::Rectangle<int> getTooltipBounds (const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
        void drawTooltip (juce::Graphics&, const juce::String&, int width, int height) override;
    };

    class IconButton;
    class GrabButton;
    class FolderChip;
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

    static constexpr int defaultWidth = 440, defaultHeight = 320;
    static constexpr int minWidth = 380, minHeight = 300;
    static constexpr int maxWidth = 1000, maxHeight = 900;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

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
    void showSettings (bool);
    void pasteLinkFromClipboard();

private:
    void timerCallback() override;
    void grabOrStop();
    void acceptDroppedLink (const juce::String& link);
    void chooseDestination();
    void showFolderMenu();
    void refreshDestination();
    void setDropHighlight (bool);
    void setAlwaysOnTop (bool);
    bool isStandaloneApp() const;

    void paintHeader (juce::Graphics&);
    void paintProgress (juce::Graphics&);

    LinkDropProcessor& audioProcessor;
    linkdrop::LinkDropLookAndFeel lookAndFeel;

    std::unique_ptr<linkdrop::IconButton> pinButton, settingsButton, pasteButton, clearButton;
    std::unique_ptr<linkdrop::GrabButton> grabButton;
    std::unique_ptr<linkdrop::FolderChip> folderChip;

    juce::TextEditor urlBox;
    std::unique_ptr<linkdrop::RecentList> recentList;
    std::unique_ptr<linkdrop::SettingsPanel> settingsPanel;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TooltipWindow tooltipWindow { this, 600 };

    // Layout, filled in by resized() and used by paint().
    juce::Rectangle<int> headerArea, logoArea, meterArea, progressArea, statusArea, sectionArea, listArea;

    juce::String statusText;
    bool statusIsError = false;
    bool busy = false;
    double progress = 0.0;

    juce::String localMessage; // validation errors etc. shown until the next job starts
    bool localMessageIsError = false;
    bool wasBusy = false;
    int lastStateVersion = -1;
    int recentCount = 0;
    bool dropHighlight = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LinkDropEditor)
};
