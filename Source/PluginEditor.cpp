// LinkDrop - AGPL-3.0 (see LICENSE)
#include "PluginEditor.h"
#include "Core/LinkFileParser.h"
#include "Core/ToolLocator.h"

namespace linkdrop
{

//==============================================================================
const juce::Colour LinkDropLookAndFeel::background { 0xff15171c };
const juce::Colour LinkDropLookAndFeel::panel      { 0xff1f232b };
const juce::Colour LinkDropLookAndFeel::panelHi    { 0xff2a2f3a };
const juce::Colour LinkDropLookAndFeel::text       { 0xffe6e8ee };
const juce::Colour LinkDropLookAndFeel::textDim    { 0xff8a90a0 };
const juce::Colour LinkDropLookAndFeel::accent     { 0xff4fd1c5 };
const juce::Colour LinkDropLookAndFeel::error      { 0xffff6b6b };
const juce::Colour LinkDropLookAndFeel::ok         { 0xff7ee081 };

LinkDropLookAndFeel::LinkDropLookAndFeel()
{
    setColourScheme ({ background, panel, panel, textDim, text, accent, juce::Colours::black, panelHi, text });

    setColour (juce::ResizableWindow::backgroundColourId, background);
    setColour (juce::TextEditor::backgroundColourId, panel);
    setColour (juce::TextEditor::outlineColourId, panelHi);
    setColour (juce::TextEditor::focusedOutlineColourId, accent);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::highlightColourId, accent.withAlpha (0.35f));
    setColour (juce::CaretComponent::caretColourId, accent);
    setColour (juce::TextButton::buttonColourId, panelHi);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::Label::textColourId, text);
    setColour (juce::ListBox::backgroundColourId, panel);
    setColour (juce::ListBox::outlineColourId, panelHi);
    setColour (juce::ProgressBar::backgroundColourId, panel);
    setColour (juce::ProgressBar::foregroundColourId, accent);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, panelHi);
}

void LinkDropLookAndFeel::drawProgressBar (juce::Graphics& g, juce::ProgressBar& bar, int width, int height,
                                           double progress, const juce::String&)
{
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (0.5f);
    const auto radius = r.getHeight() * 0.5f;

    g.setColour (bar.findColour (juce::ProgressBar::backgroundColourId));
    g.fillRoundedRectangle (r, radius);

    g.setColour (bar.findColour (juce::ProgressBar::foregroundColourId));

    if (progress > 0.0)
    {
        g.fillRoundedRectangle (r.withWidth (juce::jmax (r.getHeight(), r.getWidth() * (float) juce::jmin (1.0, progress))), radius);
    }
    else if (progress < 0.0)
    {
        // Indeterminate: a sliding segment.
        const auto t = (float) ((juce::Time::getMillisecondCounter() % 1400) / 1400.0);
        const auto segment = r.getWidth() * 0.25f;
        const auto x = r.getX() - segment + (r.getWidth() + segment) * t;
        g.saveState();
        g.reduceClipRegion (r.toNearestInt());
        g.fillRoundedRectangle ({ x, r.getY(), segment, r.getHeight() }, radius);
        g.restoreState();
    }
}

//==============================================================================
namespace
{
    juce::String prettyPath (const juce::File& f)
    {
        const auto home = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getFullPathName();
        const auto path = f.getFullPathName();
        return path.startsWith (home + "/") ? "~" + path.substring (home.length()) : path;
    }

    void styleSmallButton (juce::TextButton& b)
    {
        b.setColour (juce::TextButton::buttonColourId, LinkDropLookAndFeel::panelHi);
        b.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
}

//==============================================================================
/** One row of the recent-grabs list. Drag it out of the window to drop the
    file on a DAW track; double-click or "Reveal" to show it in Finder. */
class RecentRow final : public juce::Component,
                        public juce::SettableTooltipClient
{
public:
    RecentRow()
    {
        addAndMakeVisible (revealButton);
        revealButton.setButtonText (
           #if JUCE_MAC
            "Reveal in Finder"
           #else
            "Show in folder"
           #endif
        );
        styleSmallButton (revealButton);
        revealButton.onClick = [this] { if (record.file.exists()) record.file.revealToUser(); };
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    }

    std::function<void (const GrabRecord&, const juce::MouseEvent&)> onContextMenu;

    void setRecord (const GrabRecord& r, bool isSelected)
    {
        record = r;
        selected = isSelected;
        exists = record.file.existsAsFile();
        revealButton.setEnabled (exists);
        setTooltip (exists ? "Drag onto a track. " + record.file.getFullPathName()
                           : "File no longer exists: " + record.file.getFullPathName());
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().reduced (10, 4);
        r.removeFromRight (revealButton.getWidth() + 8);

        if (selected)
            g.fillAll (LinkDropLookAndFeel::panelHi);

        g.setColour (LinkDropLookAndFeel::panelHi);
        g.drawHorizontalLine (getHeight() - 1, 0.0f, (float) getWidth());

        // A small "audio file" glyph that hints the row is draggable.
        auto icon = r.removeFromLeft (18).toFloat().withSizeKeepingCentre (14.0f, 18.0f);
        g.setColour (exists ? LinkDropLookAndFeel::accent : LinkDropLookAndFeel::textDim);
        g.drawRoundedRectangle (icon, 2.0f, 1.2f);
        for (int i = 0; i < 3; ++i)
        {
            const auto x = icon.getX() + 3.5f + (float) i * 3.5f;
            const auto h = (i == 1 ? 8.0f : 5.0f);
            g.drawLine (x, icon.getCentreY() - h * 0.5f, x, icon.getCentreY() + h * 0.5f, 1.2f);
        }
        r.removeFromLeft (8);

        g.setColour (exists ? LinkDropLookAndFeel::text : LinkDropLookAndFeel::textDim);
        g.setFont (juce::FontOptions (14.0f));
        g.drawFittedText (record.file.getFileNameWithoutExtension() + (exists ? "" : "  (missing)"),
                          r.removeFromTop (r.getHeight() / 2 + 1), juce::Justification::bottomLeft, 1);

        g.setColour (LinkDropLookAndFeel::textDim);
        g.setFont (juce::FontOptions (11.5f));
        g.drawFittedText (record.url, r, juce::Justification::topLeft, 1);
    }

    void resized() override
    {
        revealButton.setBounds (getLocalBounds().removeFromRight (128).reduced (8, 12));
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragStarted = false;

        if (auto* list = findParentComponentOfClass<juce::ListBox>())
            list->selectRow (row);

        if (e.mods.isPopupMenu() && onContextMenu)
            onContextMenu (record, e);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragStarted || ! exists || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 5)
            return;

        dragStarted = true;
        // Copy (not move) so the original stays in the LinkDrop folder.
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ record.file.getFullPathName() }, false, this);
    }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (exists)
            record.file.revealToUser();
    }

    int row = -1;

private:
    GrabRecord record;
    bool selected = false, exists = false, dragStarted = false;
    juce::TextButton revealButton;
};

//==============================================================================
class RecentList final : public juce::Component,
                         private juce::ListBoxModel
{
public:
    explicit RecentList (LinkDropEditor& e) : editor (e)
    {
        addAndMakeVisible (list);
        list.setModel (this);
        list.setRowHeight (48);
        list.setOutlineThickness (1);
        list.getViewport()->setScrollBarThickness (8);

        emptyLabel.setText ("Nothing grabbed yet. Paste a link above.", juce::dontSendNotification);
        emptyLabel.setJustificationType (juce::Justification::centred);
        emptyLabel.setColour (juce::Label::textColourId, LinkDropLookAndFeel::textDim);
        emptyLabel.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (emptyLabel);
    }

    void setRecords (std::vector<GrabRecord> r)
    {
        records = std::move (r);
        list.updateContent();
        list.repaint();
        emptyLabel.setVisible (records.empty());
    }

    /** Re-checks which files still exist. */
    void refresh() { list.updateContent(); list.repaint(); }

    void resized() override
    {
        list.setBounds (getLocalBounds());
        emptyLabel.setBounds (getLocalBounds());
    }

private:
    int getNumRows() override { return (int) records.size(); }
    void paintListBoxItem (int, juce::Graphics&, int, int, bool) override {}

    juce::Component* refreshComponentForRow (int rowNumber, bool isRowSelected, juce::Component* existing) override
    {
        auto* row = dynamic_cast<RecentRow*> (existing);

        if (rowNumber < 0 || rowNumber >= (int) records.size())
        {
            delete existing;
            return nullptr;
        }

        if (row == nullptr)
        {
            delete existing;
            row = new RecentRow();
            row->onContextMenu = [this] (const GrabRecord& r, const juce::MouseEvent&) { showMenu (r); };
        }

        row->row = rowNumber;
        row->setRecord (records[(size_t) rowNumber], isRowSelected);
        return row;
    }

    void showMenu (const GrabRecord& record)
    {
        juce::PopupMenu m;
        m.addItem ("Reveal in Finder", record.file.exists(), false, [record] { record.file.revealToUser(); });
        m.addItem ("Copy link", [record] { juce::SystemClipboard::copyTextToClipboard (record.url); });
        m.addItem ("Paste link into box", [this, record] { editor.showMessage ({}, false); pasteHandler (record.url); });
        m.addSeparator();
        m.addItem ("Remove from list", [this, record] { editor.getProcessor().removeRecent (record.file); });
        m.showMenuAsync (juce::PopupMenu::Options().withParentComponent (&editor));
    }

public:
    std::function<void (const juce::String&)> pasteHandler;

private:
    LinkDropEditor& editor;
    juce::ListBox list;
    juce::Label emptyLabel;
    std::vector<GrabRecord> records;
};

//==============================================================================
/** Overlay for tool locations and yt-dlp updates. Settings here are global
    (shared by all LinkDrop instances), not saved in the song. */
class SettingsPanel final : public juce::Component
{
public:
    explicit SettingsPanel (LinkDropEditor& e) : editor (e)
    {
        heading.setText ("Settings", juce::dontSendNotification);
        heading.setFont (juce::FontOptions (18.0f, juce::Font::bold));
        addAndMakeVisible (heading);

        note.setText ("LinkDrop runs yt-dlp and ffmpeg installed on this Mac. It looks on PATH, "
                      "/opt/homebrew/bin and /usr/local/bin. Leave a path empty to auto-detect.",
                      juce::dontSendNotification);
        note.setColour (juce::Label::textColourId, LinkDropLookAndFeel::textDim);
        note.setMinimumHorizontalScale (1.0f);
        addAndMakeVisible (note);

        setUpRow (ytDlpRow, "yt-dlp",
                  [this] { return editor.getProcessor().getGlobalSettings().getYtDlpOverride(); },
                  [this] (const juce::String& p) { editor.getProcessor().getGlobalSettings().setYtDlpOverride (p); });
        setUpRow (ffmpegRow, "ffmpeg",
                  [this] { return editor.getProcessor().getGlobalSettings().getFfmpegOverride(); },
                  [this] (const juce::String& p) { editor.getProcessor().getGlobalSettings().setFfmpegOverride (p); });

        updateNote.setText ("Update runs \"yt-dlp -U\". A Homebrew install updates with "
                            "\"brew upgrade yt-dlp\" instead.", juce::dontSendNotification);
        updateNote.setColour (juce::Label::textColourId, LinkDropLookAndFeel::textDim);
        updateNote.setFont (juce::FontOptions (12.0f));
        addAndMakeVisible (updateNote);

        jobStatus.setJustificationType (juce::Justification::topLeft);
        jobStatus.setFont (juce::FontOptions (13.0f));
        addAndMakeVisible (jobStatus);

        addAndMakeVisible (updateButton);
        updateButton.onClick = [this]
        {
            const auto err = editor.getProcessor().startUpdate();
            editor.showMessage (err, err.isNotEmpty());
        };

        addAndMakeVisible (doneButton);
        doneButton.setColour (juce::TextButton::buttonColourId, LinkDropLookAndFeel::accent);
        doneButton.setColour (juce::TextButton::textColourOffId, juce::Colours::black);
        doneButton.onClick = [this] { if (onClose) onClose(); };

        refresh();
    }

    std::function<void()> onClose;

    void setJobStatus (const juce::String& message, bool isError, bool busy)
    {
        if (jobStatus.getText() != message)
            jobStatus.setText (message, juce::dontSendNotification);

        jobStatus.setColour (juce::Label::textColourId, isError ? LinkDropLookAndFeel::error : LinkDropLookAndFeel::text);
        updateButton.setEnabled (! busy && haveYtDlp);
    }

    void refresh()
    {
        const auto tools = editor.getProcessor().locateTools();
        updateRow (ytDlpRow, tools.ytDlp);
        updateRow (ffmpegRow, tools.ffmpeg);
        haveYtDlp = tools.ytDlp != juce::File();
        updateButton.setEnabled (haveYtDlp && ! editor.getProcessor().getJobStatus().busy);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (LinkDropLookAndFeel::background.withAlpha (0.92f));
        g.setColour (LinkDropLookAndFeel::panel);
        g.fillRoundedRectangle (card.toFloat(), 8.0f);
        g.setColour (LinkDropLookAndFeel::panelHi);
        g.drawRoundedRectangle (card.toFloat(), 8.0f, 1.0f);
    }

    void resized() override
    {
        card = getLocalBounds().reduced (16);
        auto r = card.reduced (16);

        auto top = r.removeFromTop (28);
        doneButton.setBounds (top.removeFromRight (80));
        heading.setBounds (top);
        r.removeFromTop (4);
        note.setBounds (r.removeFromTop (40));
        r.removeFromTop (8);

        for (auto* row : { &ytDlpRow, &ffmpegRow })
        {
            auto line = r.removeFromTop (26);
            row->label.setBounds (line.removeFromLeft (64));
            row->autoButton.setBounds (line.removeFromRight (64));
            line.removeFromRight (6);
            row->browseButton.setBounds (line.removeFromRight (84));
            line.removeFromRight (6);
            row->path.setBounds (line);
            row->status.setBounds (r.removeFromTop (22).withTrimmedLeft (64));
            r.removeFromTop (10);
        }

        r.removeFromTop (6);
        updateButton.setBounds (r.removeFromTop (28).removeFromLeft (160));
        r.removeFromTop (6);
        updateNote.setBounds (r.removeFromTop (22));
        r.removeFromTop (6);
        jobStatus.setBounds (r.removeFromTop (60));
    }

private:
    struct ToolRow
    {
        juce::Label label;
        juce::TextEditor path;
        juce::TextButton browseButton { "Browse..." };
        juce::TextButton autoButton { "Auto" };
        juce::Label status;
        std::function<juce::String()> get;
        std::function<void (const juce::String&)> set;
    };

    void setUpRow (ToolRow& row, const juce::String& name,
                   std::function<juce::String()> get, std::function<void (const juce::String&)> set)
    {
        row.get = std::move (get);
        row.set = std::move (set);

        row.label.setText (name, juce::dontSendNotification);
        row.path.setTextToShowWhenEmpty ("Auto-detect", LinkDropLookAndFeel::textDim);
        row.path.setText (row.get(), false);

        auto commit = [this, &row]
        {
            row.set (row.path.getText());
            refresh();
        };
        row.path.onReturnKey = commit;
        row.path.onFocusLost = commit;

        row.browseButton.onClick = [this, &row, name]
        {
            chooser = std::make_unique<juce::FileChooser> ("Locate " + name, juce::File ("/opt/homebrew/bin"));
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this, &row] (const juce::FileChooser& fc)
                                  {
                                      if (fc.getResult() != juce::File())
                                      {
                                          row.path.setText (fc.getResult().getFullPathName(), false);
                                          row.set (row.path.getText());
                                          refresh();
                                      }
                                  });
        };

        row.autoButton.onClick = [this, &row]
        {
            row.path.clear();
            row.set ({});
            refresh();
        };

        row.status.setFont (juce::FontOptions (12.0f));

        for (juce::Component* c : { (juce::Component*) &row.label, (juce::Component*) &row.path,
                                    (juce::Component*) &row.browseButton, (juce::Component*) &row.autoButton,
                                    (juce::Component*) &row.status })
            addAndMakeVisible (c);

    }

    void updateRow (ToolRow& row, const juce::File& found)
    {
        const auto overridePath = row.get();
        const auto foundPath = found.getFullPathName();
        const auto overrideUsed = overridePath.isNotEmpty() && found != juce::File()
                               && (foundPath == overridePath || found.getParentDirectory().getFullPathName() == overridePath);

        juce::String text;
        auto colour = LinkDropLookAndFeel::ok;

        if (overridePath.isNotEmpty() && ! overrideUsed)
        {
            text = "Not executable: " + overridePath + (found != juce::File() ? " (using " + foundPath + ")" : juce::String());
            colour = LinkDropLookAndFeel::error;
        }
        else if (found != juce::File())
        {
            text = (overrideUsed ? "Using " : "Found ") + foundPath;
        }
        else
        {
            text = "Not found. Install with: brew install " + row.label.getText();
            colour = LinkDropLookAndFeel::error;
        }

        row.status.setText (text, juce::dontSendNotification);
        row.status.setColour (juce::Label::textColourId, colour);
    }

    LinkDropEditor& editor;
    juce::Rectangle<int> card;
    juce::Label heading, note, updateNote, jobStatus;
    bool haveYtDlp = false;
    ToolRow ytDlpRow, ffmpegRow;
    juce::TextButton updateButton { "Update yt-dlp" };
    juce::TextButton doneButton { "Done" };
    std::unique_ptr<juce::FileChooser> chooser;
};

} // namespace linkdrop

using namespace linkdrop;

//==============================================================================
LinkDropEditor::LinkDropEditor (LinkDropProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setLookAndFeel (&lookAndFeel);

    title.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, LinkDropLookAndFeel::accent);
    addAndMakeVisible (title);

    styleSmallButton (settingsButton);
    settingsButton.onClick = [this] { showSettings (true); };
    addAndMakeVisible (settingsButton);

    urlBox.setTextToShowWhenEmpty ("Paste or drop a link (https://...)", LinkDropLookAndFeel::textDim);
    urlBox.setFont (juce::FontOptions (15.0f));
    urlBox.setIndents (10, 0);
    urlBox.setJustification (juce::Justification::centredLeft);
    urlBox.setText (audioProcessor.getState().lastUrl, false);
    urlBox.onReturnKey = [this] { grab(); };
    urlBox.onTextChange = [this] { audioProcessor.setLastUrl (urlBox.getText()); };
    addAndMakeVisible (urlBox);

    grabButton.setColour (juce::TextButton::buttonColourId, LinkDropLookAndFeel::accent);
    grabButton.setColour (juce::TextButton::textColourOffId, juce::Colours::black);
    grabButton.onClick = [this] { grab(); };
    addAndMakeVisible (grabButton);

    progressBar.setPercentageDisplay (false);
    addAndMakeVisible (progressBar);

    styleSmallButton (cancelButton);
    cancelButton.onClick = [this] { audioProcessor.cancelJob(); };
    addChildComponent (cancelButton);

    statusLine.setFont (juce::FontOptions (13.0f));
    statusLine.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (statusLine);

    destinationLabel.setColour (juce::Label::textColourId, LinkDropLookAndFeel::textDim);
    addAndMakeVisible (destinationLabel);

    styleSmallButton (changeDestinationButton);
    changeDestinationButton.onClick = [this] { chooseDestination(); };
    addAndMakeVisible (changeDestinationButton);

    styleSmallButton (openDestinationButton);
    openDestinationButton.onClick = [this]
    {
        const auto dest = audioProcessor.getState().destination;
        dest.createDirectory();
        dest.startAsProcess();
    };
    addAndMakeVisible (openDestinationButton);

    recentHeader.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    recentHeader.setColour (juce::Label::textColourId, LinkDropLookAndFeel::textDim);
    addAndMakeVisible (recentHeader);

    styleSmallButton (clearRecentButton);
    clearRecentButton.onClick = [this] { audioProcessor.clearRecent(); };
    addAndMakeVisible (clearRecentButton);

    recentList = std::make_unique<RecentList> (*this);
    recentList->pasteHandler = [this] (const juce::String& url) { urlBox.setText (url, true); };
    addAndMakeVisible (*recentList);

    setResizable (true, true);
    setResizeLimits (460, 400, 1200, 1000);
    setSize (580, 480);

    timerCallback();
    startTimerHz (20);
}

LinkDropEditor::~LinkDropEditor()
{
    settingsPanel = nullptr;
    recentList = nullptr;
    setLookAndFeel (nullptr);
}

//==============================================================================
void LinkDropEditor::paint (juce::Graphics& g)
{
    g.fillAll (LinkDropLookAndFeel::background);
}

void LinkDropEditor::paintOverChildren (juce::Graphics& g)
{
    if (dropHighlight)
    {
        g.setColour (LinkDropLookAndFeel::accent);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (2.0f), 6.0f, 3.0f);
    }
}

void LinkDropEditor::resized()
{
    auto r = getLocalBounds().reduced (16, 12);

    auto header = r.removeFromTop (32);
    settingsButton.setBounds (header.removeFromRight (90).reduced (0, 3));
    title.setBounds (header);
    r.removeFromTop (8);

    auto urlRow = r.removeFromTop (36);
    grabButton.setBounds (urlRow.removeFromRight (120));
    urlRow.removeFromRight (8);
    urlBox.setBounds (urlRow);
    r.removeFromTop (10);

    auto progressRow = r.removeFromTop (22);
    if (cancelButton.isVisible())
    {
        cancelButton.setBounds (progressRow.removeFromRight (80));
        progressRow.removeFromRight (8);
    }
    progressBar.setBounds (progressRow.withSizeKeepingCentre (progressRow.getWidth(), 8));
    r.removeFromTop (4);
    statusLine.setBounds (r.removeFromTop (36));
    r.removeFromTop (6);

    auto destRow = r.removeFromTop (28);
    openDestinationButton.setBounds (destRow.removeFromRight (64));
    destRow.removeFromRight (6);
    changeDestinationButton.setBounds (destRow.removeFromRight (90));
    destRow.removeFromRight (6);
    destinationLabel.setBounds (destRow);
    r.removeFromTop (12);

    auto recentRow = r.removeFromTop (24);
    clearRecentButton.setBounds (recentRow.removeFromRight (64).reduced (0, 1));
    recentHeader.setBounds (recentRow);
    r.removeFromTop (6);
    recentList->setBounds (r);

    if (settingsPanel != nullptr)
        settingsPanel->setBounds (getLocalBounds());
}

//==============================================================================
void LinkDropEditor::timerCallback()
{
    const auto status = audioProcessor.getJobStatus();

    if (status.busy)
        localMessage.clear();

    progress = status.isError ? 0.0 : status.progress; // -1 shows the indeterminate bar

    if (status.busy && status.progress < 0.0)
        progressBar.repaint(); // animate the indeterminate bar

    const auto message = localMessage.isNotEmpty() ? localMessage : status.message;
    const auto isError = localMessage.isNotEmpty() ? localMessageIsError : status.isError;

    if (statusLine.getText() != message)
        statusLine.setText (message, juce::dontSendNotification);

    statusLine.setColour (juce::Label::textColourId, isError ? LinkDropLookAndFeel::error : LinkDropLookAndFeel::text);

    grabButton.setEnabled (! status.busy);

    if (cancelButton.isVisible() != status.busy)
    {
        cancelButton.setVisible (status.busy);
        resized();
    }

    if (settingsPanel != nullptr)
    {
        settingsPanel->setJobStatus (message, isError, status.busy);

        if (wasBusy && ! status.busy)
            settingsPanel->refresh();
    }

    wasBusy = status.busy;

    if (const auto version = audioProcessor.getStateVersion(); version != lastStateVersion)
    {
        lastStateVersion = version;
        const auto state = audioProcessor.getState();
        recentList->setRecords (state.recent);
        clearRecentButton.setEnabled (! state.recent.empty());
        refreshDestination();
    }
}

void LinkDropEditor::showMessage (const juce::String& message, bool isError)
{
    localMessage = message;
    localMessageIsError = isError;
    timerCallback();
}

void LinkDropEditor::grab()
{
    const auto err = audioProcessor.startGrab (urlBox.getText());
    showMessage (err, err.isNotEmpty());
}

void LinkDropEditor::refreshDestination()
{
    const auto dest = audioProcessor.getState().destination;
    destinationLabel.setText ("Save to: " + prettyPath (dest), juce::dontSendNotification);
    destinationLabel.setTooltip (dest.getFullPathName());
}

void LinkDropEditor::chooseDestination()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose where LinkDrop saves audio", audioProcessor.getState().destination);

    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories
                              | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              auto result = fc.getResult();

                              if (result == juce::File())
                                  return;

                              if (! result.isDirectory())
                                  result = result.getParentDirectory();

                              audioProcessor.setDestination (result);
                          });
}

void LinkDropEditor::showSettings (bool shouldShow)
{
    if (shouldShow)
    {
        settingsPanel = std::make_unique<SettingsPanel> (*this);
        settingsPanel->onClose = [this] { juce::MessageManager::callAsync ([sp = juce::Component::SafePointer (this)]
                                                                           { if (sp != nullptr) sp->showSettings (false); }); };
        addAndMakeVisible (*settingsPanel);
        settingsPanel->setBounds (getLocalBounds());
        localMessage.clear();
        timerCallback();
    }
    else
    {
        settingsPanel = nullptr;
    }
}

//==============================================================================
void LinkDropEditor::acceptDroppedLink (const juce::String& link)
{
    if (link.isEmpty())
        return showMessage ("That drop didn't contain a link.", true);

    urlBox.setText (link, true);
    urlBox.grabKeyboardFocus();
    showMessage ("Link dropped. Press Grab audio.", false);
}

bool LinkDropEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (juce::File (f).hasFileExtension ("webloc;url"))
            return true;

    return false;
}

void LinkDropEditor::filesDropped (const juce::StringArray& files, int, int)
{
    setDropHighlight (false);

    for (const auto& f : files)
        if (const auto link = extractLinkFromFile (juce::File (f)); link.isNotEmpty())
            return acceptDroppedLink (link);

    acceptDroppedLink ({});
}

bool LinkDropEditor::isInterestedInTextDrag (const juce::String& text)
{
    return extractLinkFromText (text).isNotEmpty();
}

void LinkDropEditor::textDropped (const juce::String& text, int, int)
{
    setDropHighlight (false);
    acceptDroppedLink (extractLinkFromText (text));
}

void LinkDropEditor::setDropHighlight (bool shouldHighlight)
{
    if (dropHighlight != shouldHighlight)
    {
        dropHighlight = shouldHighlight;
        repaint();
    }
}
