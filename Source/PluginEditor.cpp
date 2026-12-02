// LinkDrop - AGPL-3.0 (see LICENSE)
#include "PluginEditor.h"
#include "Core/LinkFileParser.h"
#include "Core/ToolLocator.h"

namespace linkdrop
{

//==============================================================================
const juce::Colour LinkDropLookAndFeel::background { 0xff0a0b0f };
const juce::Colour LinkDropLookAndFeel::panel      { 0xff12141b };
const juce::Colour LinkDropLookAndFeel::panelHi    { 0xff1b1e29 };
const juce::Colour LinkDropLookAndFeel::line       { 0xff252a39 };
const juce::Colour LinkDropLookAndFeel::text       { 0xffeef1f8 };
const juce::Colour LinkDropLookAndFeel::textDim    { 0xff737a8f };
const juce::Colour LinkDropLookAndFeel::accent     { 0xff00e5ff };
const juce::Colour LinkDropLookAndFeel::accent2    { 0xffff2e88 };
const juce::Colour LinkDropLookAndFeel::error      { 0xffff4d6d };
const juce::Colour LinkDropLookAndFeel::ok         { 0xff3ef0a0 };

juce::ColourGradient LinkDropLookAndFeel::accentGradient (juce::Rectangle<float> area)
{
    return juce::ColourGradient::horizontal (accent, area.getX(), accent2, area.getRight());
}

LinkDropLookAndFeel::LinkDropLookAndFeel()
{
    setColourScheme ({ background, panel, panel, textDim, text, accent, juce::Colours::black, panelHi, text });

    setColour (juce::ResizableWindow::backgroundColourId, background);
    setColour (juce::DocumentWindow::textColourId, text);
    setColour (juce::TextEditor::backgroundColourId, panel);
    setColour (juce::TextEditor::outlineColourId, line);
    setColour (juce::TextEditor::focusedOutlineColourId, accent);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::highlightColourId, accent.withAlpha (0.3f));
    setColour (juce::TextEditor::highlightedTextColourId, text);
    setColour (juce::CaretComponent::caretColourId, accent);
    setColour (juce::TextButton::buttonColourId, panelHi);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::Label::textColourId, text);
    setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::headerTextColourId, textDim);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, panelHi);
    setColour (juce::PopupMenu::highlightedTextColourId, accent);
    setColour (juce::TooltipWindow::backgroundColourId, panelHi);
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::TooltipWindow::outlineColourId, line);
    setColour (juce::ScrollBar::thumbColourId, line);
}

void LinkDropLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& base,
                                                bool isOver, bool isDown)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    auto fill = base;

    if (! b.isEnabled())   fill = fill.withMultipliedAlpha (0.5f);
    else if (isDown)       fill = fill.brighter (0.15f);
    else if (isOver)       fill = fill.brighter (0.08f);

    g.setColour (fill);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (isOver && b.isEnabled() ? accent.withAlpha (0.6f) : line);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
}

juce::Font LinkDropLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return juce::FontOptions (juce::jmin (13.0f, (float) buttonHeight * 0.55f));
}

void LinkDropLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int width, int height, juce::TextEditor& e)
{
    g.setColour (e.findColour (juce::TextEditor::backgroundColourId));
    g.fillRoundedRectangle (juce::Rectangle<float> ((float) width, (float) height).reduced (0.5f), 7.0f);
}

void LinkDropLookAndFeel::drawTextEditorOutline (juce::Graphics& g, int width, int height, juce::TextEditor& e)
{
    if (! e.isEnabled())
        return;

    const auto r = juce::Rectangle<float> ((float) width, (float) height).reduced (0.5f);
    const auto focused = e.hasKeyboardFocus (true) && ! e.isReadOnly();

    g.setColour (focused ? e.findColour (juce::TextEditor::focusedOutlineColourId)
                         : e.findColour (juce::TextEditor::outlineColourId));
    g.drawRoundedRectangle (r, 7.0f, focused ? 1.4f : 1.0f);
}

void LinkDropLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int width, int height,
                                         bool vertical, int thumbStart, int thumbSize, bool isMouseOver, bool isMouseDown)
{
    auto thumb = vertical ? juce::Rectangle<int> (x, thumbStart, width, thumbSize)
                          : juce::Rectangle<int> (thumbStart, y, thumbSize, height);

    g.setColour (isMouseDown ? accent.withAlpha (0.7f) : isMouseOver ? textDim : line);
    g.fillRoundedRectangle (thumb.toFloat().reduced (2.0f), 2.5f);
}

juce::Font LinkDropLookAndFeel::getPopupMenuFont()
{
    return juce::FontOptions (13.5f);
}

juce::Rectangle<int> LinkDropLookAndFeel::getTooltipBounds (const juce::String& tip, juce::Point<int> pos,
                                                            juce::Rectangle<int> parentArea)
{
    const juce::Font font (juce::FontOptions (12.0f));
    const auto w = juce::jmin (320, (int) juce::GlyphArrangement::getStringWidth (font, tip) + 18);
    const auto h = w >= 320 ? 40 : 24;

    return juce::Rectangle<int> (pos.x > parentArea.getCentreX() ? pos.x - (w + 12) : pos.x + 18,
                                 pos.y > parentArea.getCentreY() ? pos.y - (h + 6) : pos.y + 6,
                                 w, h).constrainedWithin (parentArea);
}

void LinkDropLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& tip, int width, int height)
{
    const auto r = juce::Rectangle<float> ((float) width, (float) height);
    g.setColour (panelHi);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (line);
    g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
    g.setColour (text);
    g.setFont (juce::FontOptions (12.0f));
    g.drawFittedText (tip, r.toNearestInt().reduced (9, 3), juce::Justification::centredLeft, 2, 1.0f);
}

//==============================================================================
namespace
{
    using LF = LinkDropLookAndFeel;

    juce::String prettyPath (const juce::File& f)
    {
        const auto home = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getFullPathName();
        const auto path = f.getFullPathName();
        return path.startsWith (home + juce::File::getSeparatorString())
                   ? "~" + path.substring (home.length()) : path;
    }

    juce::String revealText()
    {
       #if JUCE_MAC
        return "Reveal in Finder";
       #else
        return "Show in folder";
       #endif
    }

    juce::String hostOf (const juce::String& url)
    {
        auto host = url.fromFirstOccurrenceOf ("://", false, false).upToFirstOccurrenceOf ("/", false, false)
                       .upToFirstOccurrenceOf (":", false, false).upToFirstOccurrenceOf ("?", false, false);
        return host.startsWith ("www.") ? host.substring (4) : host;
    }

    juce::String timeAgo (juce::Time t)
    {
        const auto secs = (juce::Time::getCurrentTime() - t).inSeconds();

        if (secs < 60)          return "just now";
        if (secs < 3600)        return juce::String ((int) (secs / 60)) + "m ago";
        if (secs < 86400)       return juce::String ((int) (secs / 3600)) + "h ago";
        if (secs < 86400 * 30)  return juce::String ((int) (secs / 86400)) + "d ago";
        return t.formatted ("%d %b %Y");
    }

    juce::String sizeText (juce::int64 bytes)
    {
        if (bytes < 1024 * 1024)
            return juce::String (juce::jmax ((juce::int64) 1, bytes / 1024)) + " KB";

        return juce::String ((double) bytes / (1024.0 * 1024.0), 1) + " MB";
    }

    juce::String installHint (const juce::String& tool)
    {
       #if JUCE_WINDOWS
        return "winget install " + juce::String (tool == "yt-dlp" ? "yt-dlp.yt-dlp" : "Gyan.FFmpeg");
       #else
        return "brew install " + tool;
       #endif
    }

    juce::Font wordmarkFont (float height)
    {
        return juce::FontOptions (height, juce::Font::bold).withKerningFactor (0.14f);
    }

    juce::Font capsFont (float height)
    {
        return juce::FontOptions (height, juce::Font::bold).withKerningFactor (0.12f);
    }

    /** The LinkDrop mark: a drop with a downward arrow, on a 24x24 grid. */
    juce::Path logoPath()
    {
        juce::Path p;
        p.startNewSubPath (12.0f, 2.0f);
        p.cubicTo (14.5f, 6.0f, 19.5f, 10.0f, 19.5f, 14.5f);
        p.cubicTo (19.5f, 18.6f, 16.2f, 22.0f, 12.0f, 22.0f);
        p.cubicTo (7.8f, 22.0f, 4.5f, 18.6f, 4.5f, 14.5f);
        p.cubicTo (4.5f, 10.0f, 9.5f, 6.0f, 12.0f, 2.0f);
        p.closeSubPath();
        return p;
    }

    void drawWaveGlyph (juce::Graphics& g, juce::Rectangle<float> r, float lineWidth)
    {
        constexpr float heights[] = { 0.35f, 0.75f, 0.5f, 1.0f, 0.6f, 0.3f };
        const auto step = r.getWidth() / (float) std::size (heights);

        for (size_t i = 0; i < std::size (heights); ++i)
        {
            const auto x = r.getX() + step * ((float) i + 0.5f);
            const auto h = r.getHeight() * heights[i];
            g.drawLine (x, r.getCentreY() - h * 0.5f, x, r.getCentreY() + h * 0.5f, lineWidth);
        }
    }
}

//==============================================================================
/** A small button that draws a stroked line icon. */
class IconButton final : public juce::Button
{
public:
    enum class Icon { settings, paste, folder, reveal, trash, close, pin };

    IconButton (Icon i, const juce::String& tip) : juce::Button (tip), icon (i)
    {
        setTooltip (tip);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setWantsKeyboardFocus (false);
    }

    void paintButton (juce::Graphics& g, bool isOver, bool isDown) override
    {
        const auto r = getLocalBounds().toFloat();

        if ((isOver || isDown) && isEnabled())
        {
            g.setColour (LF::panelHi.brighter (isDown ? 0.1f : 0.0f));
            g.fillRoundedRectangle (r, 6.0f);
        }

        auto colour = getToggleState() ? LF::accent : isOver ? LF::text : LF::textDim;

        if (! isEnabled())
            colour = colour.withMultipliedAlpha (0.35f);

        const auto side = juce::jmin (r.getWidth(), r.getHeight(), 30.0f) * 0.62f;
        const auto area = r.withSizeKeepingCentre (side, side);

        auto p = makePath();
        p.applyTransform (juce::AffineTransform::scale (side / 24.0f).translated (area.getX(), area.getY()));

        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

private:
    juce::Path makePath() const
    {
        juce::Path p;

        switch (icon)
        {
            case Icon::settings:
                p.startNewSubPath (3, 7);   p.lineTo (6.5f, 7);   p.addEllipse (6.5f, 4.5f, 5, 5);
                p.startNewSubPath (11.5f, 7); p.lineTo (21, 7);
                p.startNewSubPath (3, 17);  p.lineTo (12.5f, 17); p.addEllipse (12.5f, 14.5f, 5, 5);
                p.startNewSubPath (17.5f, 17); p.lineTo (21, 17);
                break;

            case Icon::paste:
                p.addRoundedRectangle (5.0f, 5.0f, 14.0f, 16.0f, 2.5f);
                p.addRoundedRectangle (9.0f, 3.0f, 6.0f, 4.0f, 1.2f);
                p.startNewSubPath (9, 12);  p.lineTo (15, 12);
                p.startNewSubPath (9, 16);  p.lineTo (13, 16);
                break;

            case Icon::folder:
                p.startNewSubPath (3, 6.5f);
                p.lineTo (9.5f, 6.5f); p.lineTo (11.5f, 8.5f); p.lineTo (21, 8.5f);
                p.lineTo (21, 19);     p.lineTo (3, 19);       p.closeSubPath();
                break;

            case Icon::reveal:
                p.startNewSubPath (13, 4);  p.lineTo (20, 4); p.lineTo (20, 11);
                p.startNewSubPath (20, 4);  p.lineTo (11, 13);
                p.startNewSubPath (17, 14); p.lineTo (17, 20); p.lineTo (4, 20); p.lineTo (4, 7); p.lineTo (10, 7);
                break;

            case Icon::trash:
                p.startNewSubPath (4, 7);   p.lineTo (20, 7);
                p.startNewSubPath (9, 7);   p.lineTo (9, 4.5f); p.lineTo (15, 4.5f); p.lineTo (15, 7);
                p.startNewSubPath (6, 7);   p.lineTo (7, 20);   p.lineTo (17, 20);   p.lineTo (18, 7);
                break;

            case Icon::close:
                p.startNewSubPath (6, 6);   p.lineTo (18, 18);
                p.startNewSubPath (18, 6);  p.lineTo (6, 18);
                break;

            case Icon::pin:
                p.startNewSubPath (9, 3.5f); p.lineTo (15, 3.5f);
                p.startNewSubPath (10, 3.5f); p.lineTo (10, 9.5f); p.lineTo (6.5f, 14); p.lineTo (17.5f, 14);
                p.lineTo (14, 9.5f); p.lineTo (14, 3.5f);
                p.startNewSubPath (12, 14); p.lineTo (12, 21);
                break;
        }

        return p;
    }

    Icon icon;
};

//==============================================================================
/** The main action: GRAB with the accent gradient, or STOP while a job runs. */
class GrabButton final : public juce::Button
{
public:
    GrabButton() : juce::Button ("Grab")
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setWantsKeyboardFocus (false);
    }

    void setStopMode (bool shouldStop)
    {
        if (stopMode != shouldStop)
        {
            stopMode = shouldStop;
            setTooltip (stopMode ? "Cancel the running job" : "Grab the audio as WAV (Return)");
            repaint();
        }
    }

    bool isStopMode() const { return stopMode; }

    void paintButton (juce::Graphics& g, bool isOver, bool isDown) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);

        if (stopMode)
        {
            g.setColour (LF::error.withAlpha (isDown ? 0.3f : isOver ? 0.2f : 0.12f));
            g.fillRoundedRectangle (r, 7.0f);
            g.setColour (LF::error);
            g.drawRoundedRectangle (r, 7.0f, 1.2f);
        }
        else
        {
            g.setGradientFill (LF::accentGradient (r));
            g.fillRoundedRectangle (r, 7.0f);

            // A soft top sheen, and a darker press state.
            g.setGradientFill (juce::ColourGradient::vertical (juce::Colours::white.withAlpha (isOver ? 0.28f : 0.18f), r.getY(),
                                                               juce::Colours::transparentWhite, r.getCentreY()));
            g.fillRoundedRectangle (r, 7.0f);

            if (isDown)
            {
                g.setColour (juce::Colours::black.withAlpha (0.18f));
                g.fillRoundedRectangle (r, 7.0f);
            }
        }

        g.setColour (stopMode ? LF::error : LF::background);
        g.setFont (capsFont (13.0f));
        g.drawText (stopMode ? "STOP" : "GRAB", getLocalBounds(), juce::Justification::centred);
    }

private:
    bool stopMode = false;
};

//==============================================================================
/** Shows where grabs are saved; click for Open / Change. */
class FolderChip final : public juce::Button
{
public:
    FolderChip() : juce::Button ("Folder")
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setWantsKeyboardFocus (false);
    }

    void setFolder (const juce::File& f)
    {
        path = prettyPath (f);
        setTooltip ("Saving to " + f.getFullPathName() + ". Click to open or change.");
        repaint();
    }

    int getIdealWidth() const
    {
        return 40 + (int) std::ceil (juce::GlyphArrangement::getStringWidth (juce::FontOptions (11.5f), path));
    }

    void paintButton (juce::Graphics& g, bool isOver, bool) override
    {
        auto r = getLocalBounds().toFloat();

        if (isOver)
        {
            g.setColour (LF::panelHi);
            g.fillRoundedRectangle (r, 5.0f);
        }

        const auto colour = isOver ? LF::text : LF::textDim;
        auto icon = r.removeFromLeft (r.getHeight()).reduced (4.0f);

        juce::Path p;
        p.startNewSubPath (3, 6.5f);
        p.lineTo (9.5f, 6.5f); p.lineTo (11.5f, 8.5f); p.lineTo (21, 8.5f);
        p.lineTo (21, 19);     p.lineTo (3, 19);       p.closeSubPath();
        p.applyTransform (juce::AffineTransform::scale (icon.getWidth() / 24.0f).translated (icon.getX(), icon.getY()));

        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        g.setFont (juce::FontOptions (11.5f));
        g.drawText (path, r.withTrimmedRight (6.0f), juce::Justification::centredLeft, true);
    }

private:
    juce::String path;
};

//==============================================================================
/** One row of the recent-grabs list. Drag it out of the window to drop the
    file on a DAW track; double-click or the reveal icon shows it in Finder. */
class RecentRow final : public juce::Component,
                        public juce::SettableTooltipClient
{
public:
    RecentRow()
    {
        addAndMakeVisible (revealButton);
        revealButton.onClick = [this] { if (record.file.exists()) record.file.revealToUser(); };
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    }

    std::function<void (const GrabRecord&)> onContextMenu;

    void setRecord (const GrabRecord& r, bool isSelected)
    {
        record = r;
        selected = isSelected;
        exists = record.file.existsAsFile();
        details = hostOf (record.url);

        if (exists)
            details << "  \xc2\xb7  " << sizeText (record.file.getSize());

        details << "  \xc2\xb7  " << (exists ? timeAgo (record.time) : juce::String ("file missing"));

        revealButton.setEnabled (exists);
        setTooltip (exists ? "Drag onto a track. " + record.file.getFullPathName()
                           : "File no longer exists: " + record.file.getFullPathName());
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (4.0f, 2.0f);
        const auto hot = isMouseOverOrDragging (true);

        if (selected || hot)
        {
            g.setColour (selected ? LF::panelHi : LF::panelHi.withAlpha (0.55f));
            g.fillRoundedRectangle (r, 6.0f);
        }

        if (selected)
        {
            g.setGradientFill (juce::ColourGradient::vertical (LF::accent, r.getY(), LF::accent2, r.getBottom()));
            g.fillRoundedRectangle (r.withWidth (2.5f).reduced (0.0f, 6.0f), 1.25f);
        }

        r.removeFromRight ((float) revealButton.getWidth() + 6.0f);

        // Waveform badge: hints that the row is an audio file you can drag.
        auto badge = r.removeFromLeft (r.getHeight()).reduced (4.0f);
        g.setColour (LF::background);
        g.fillRoundedRectangle (badge, 5.0f);

        if (exists)
            g.setGradientFill (juce::ColourGradient::vertical (LF::accent, badge.getY(), LF::accent2, badge.getBottom()));
        else
            g.setColour (LF::textDim.withAlpha (0.5f));

        drawWaveGlyph (g, badge.reduced (badge.getWidth() * 0.2f, badge.getHeight() * 0.22f), 1.6f);

        r.removeFromLeft (8.0f);
        auto top = r.removeFromTop (r.getHeight() * 0.54f);

        g.setColour (exists ? LF::text : LF::textDim);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (record.file.getFileNameWithoutExtension(), top, juce::Justification::bottomLeft, true);

        g.setColour (exists ? LF::textDim : LF::error.withAlpha (0.8f));
        g.setFont (juce::FontOptions (10.5f));
        g.drawText (details, r.withTrimmedTop (1.0f), juce::Justification::topLeft, true);
    }

    void resized() override
    {
        revealButton.setBounds (getLocalBounds().removeFromRight (36).withSizeKeepingCentre (28, 28).translated (-6, 0));
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragStarted = false;

        if (auto* list = findParentComponentOfClass<juce::ListBox>())
            list->selectRow (row);

        if (e.mods.isPopupMenu() && onContextMenu)
            onContextMenu (record);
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
    juce::String details;
    bool selected = false, exists = false, dragStarted = false;
    IconButton revealButton { IconButton::Icon::reveal, revealText() };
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
        list.setRowHeight (42);
        list.setOutlineThickness (0);
        list.getViewport()->setScrollBarThickness (7);
    }

    std::function<void (const juce::String&)> pasteHandler;

    void setRecords (std::vector<GrabRecord> r)
    {
        records = std::move (r);
        list.updateContent();
        list.repaint();
        list.setVisible (! records.empty());
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        if (! records.empty())
            return;

        // Empty state: a dashed drop zone.
        const auto r = getLocalBounds().toFloat().reduced (6.0f);
        juce::Path outline;
        outline.addRoundedRectangle (r, 8.0f);
        juce::Path dashed;
        const float dashes[] = { 5.0f, 4.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, outline, dashes, 2);
        g.setColour (LF::line);
        g.fillPath (dashed);

        auto content = r.withSizeKeepingCentre (r.getWidth(), 58.0f);
        auto glyph = content.removeFromTop (22.0f).withSizeKeepingCentre (30.0f, 18.0f);
        g.setGradientFill (LF::accentGradient (glyph));
        drawWaveGlyph (g, glyph, 2.0f);

        content.removeFromTop (8.0f);
        g.setColour (LF::text.withAlpha (0.85f));
        g.setFont (juce::FontOptions (13.0f));
        g.drawText ("Paste or drop a link, then hit GRAB", content.removeFromTop (16.0f), juce::Justification::centred);
        g.setColour (LF::textDim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText ("Your audio lands here. Drag it onto a track.", content.removeFromTop (14.0f), juce::Justification::centred);
    }

    void resized() override
    {
        list.setBounds (getLocalBounds());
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
            row->onContextMenu = [this] (const GrabRecord& r) { showMenu (r); };
        }

        row->row = rowNumber;
        row->setRecord (records[(size_t) rowNumber], isRowSelected);
        return row;
    }

    void showMenu (const GrabRecord& record)
    {
        juce::PopupMenu m;
        m.addItem (revealText(), record.file.exists(), false, [record] { record.file.revealToUser(); });
        m.addItem ("Copy link", [record] { juce::SystemClipboard::copyTextToClipboard (record.url); });
        m.addItem ("Put link back in the box", [this, record] { editor.showMessage ({}, false); pasteHandler (record.url); });
        m.addSeparator();
        m.addItem ("Remove from list", [this, record] { editor.getProcessor().removeRecent (record.file); });
        m.showMenuAsync (juce::PopupMenu::Options().withParentComponent (&editor));
    }

    LinkDropEditor& editor;
    juce::ListBox list;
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
        note.setText (
           #if JUCE_WINDOWS
            "LinkDrop runs the yt-dlp and ffmpeg installed on this PC (PATH, winget, Scoop, Chocolatey). "
           #else
            "LinkDrop runs the yt-dlp and ffmpeg installed on this Mac (PATH, /opt/homebrew/bin, /usr/local/bin). "
           #endif
            "Leave a path empty to auto-detect.", juce::dontSendNotification);
        note.setColour (juce::Label::textColourId, LF::textDim);
        note.setFont (juce::FontOptions (11.5f));
        note.setJustificationType (juce::Justification::topLeft);
        note.setBorderSize ({});
        addAndMakeVisible (note);

        setUpRow (ytDlpRow, "yt-dlp",
                  [this] { return editor.getProcessor().getGlobalSettings().getYtDlpOverride(); },
                  [this] (const juce::String& p) { editor.getProcessor().getGlobalSettings().setYtDlpOverride (p); });
        setUpRow (ffmpegRow, "ffmpeg",
                  [this] { return editor.getProcessor().getGlobalSettings().getFfmpegOverride(); },
                  [this] (const juce::String& p) { editor.getProcessor().getGlobalSettings().setFfmpegOverride (p); });

        updateNote.setText (
           #if JUCE_WINDOWS
            "Runs \"yt-dlp -U\". winget installs update with \"winget upgrade yt-dlp.yt-dlp\".",
           #else
            "Runs \"yt-dlp -U\". Homebrew installs update with \"brew upgrade yt-dlp\".",
           #endif
            juce::dontSendNotification);
        updateNote.setColour (juce::Label::textColourId, LF::textDim);
        updateNote.setFont (juce::FontOptions (11.0f));
        updateNote.setBorderSize ({});
        addAndMakeVisible (updateNote);

        jobStatus.setJustificationType (juce::Justification::topLeft);
        jobStatus.setFont (juce::FontOptions (11.5f));
        jobStatus.setBorderSize ({});
        addAndMakeVisible (jobStatus);

        addAndMakeVisible (updateButton);
        updateButton.onClick = [this]
        {
            const auto err = editor.getProcessor().startUpdate();
            editor.showMessage (err, err.isNotEmpty());
        };

        addAndMakeVisible (closeButton);
        closeButton.onClick = [this] { if (onClose) onClose(); };

        refresh();
    }

    std::function<void()> onClose;

    void setJobStatus (const juce::String& message, bool isError, bool busy)
    {
        if (jobStatus.getText() != message)
            jobStatus.setText (message, juce::dontSendNotification);

        jobStatus.setColour (juce::Label::textColourId, isError ? LF::error : LF::text);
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

    void mouseDown (const juce::MouseEvent& e) override
    {
        // Clicking the dimmed area outside the card closes the panel.
        if (! card.contains (e.getPosition()) && onClose)
            onClose();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (LF::background.withAlpha (0.88f));

        const auto c = card.toFloat();
        g.setColour (LF::panel);
        g.fillRoundedRectangle (c, 10.0f);
        g.setColour (LF::line);
        g.drawRoundedRectangle (c.reduced (0.5f), 10.0f, 1.0f);

        g.setGradientFill (LF::accentGradient (c));
        g.fillRoundedRectangle (c.withHeight (2.0f).reduced (10.0f, 0.0f), 1.0f);

        g.setColour (LF::text);
        g.setFont (capsFont (12.5f));
        g.drawText ("SETTINGS", headingArea, juce::Justification::centredLeft);
    }

    void resized() override
    {
        card = getLocalBounds().reduced (10);
        auto r = card.reduced (14, 10);

        headingArea = r.removeFromTop (26);
        closeButton.setBounds (headingArea.removeFromRight (26));
        r.removeFromTop (2);
        note.setBounds (r.removeFromTop (30));
        r.removeFromTop (6);

        for (auto* row : { &ytDlpRow, &ffmpegRow })
        {
            auto line = r.removeFromTop (26);
            row->label.setBounds (line.removeFromLeft (52));
            row->autoButton.setBounds (line.removeFromRight (48));
            line.removeFromRight (4);
            row->browseButton.setBounds (line.removeFromRight (64));
            line.removeFromRight (4);
            row->path.setBounds (line);
            row->status.setBounds (r.removeFromTop (18).withTrimmedLeft (52).withTrimmedTop (3));
            r.removeFromTop (6);
        }

        r.removeFromTop (2);
        auto updateLine = r.removeFromTop (26);
        updateButton.setBounds (updateLine.removeFromLeft (112));
        updateLine.removeFromLeft (10);
        updateNote.setBounds (updateLine);
        r.removeFromTop (6);
        jobStatus.setBounds (r);
    }

private:
    struct ToolRow
    {
        juce::Label label;
        juce::TextEditor path;
        juce::TextButton browseButton { "Browse" };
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
        row.label.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        row.label.setBorderSize ({});

        row.path.setTextToShowWhenEmpty ("Auto-detect", LF::textDim);
        row.path.setFont (juce::FontOptions (12.0f));
        row.path.setIndents (8, 0);
        row.path.setJustification (juce::Justification::centredLeft);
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
            auto startDir = juce::File::getSpecialLocation (juce::File::userHomeDirectory);

            for (const auto& d : wellKnownToolDirectories())
                if (juce::File (d).isDirectory()) { startDir = juce::File (d); break; }

            chooser = std::make_unique<juce::FileChooser> ("Locate " + name, startDir);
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

        row.status.setFont (juce::FontOptions (11.0f));
        row.status.setBorderSize ({});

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
        auto colour = LF::ok;

        if (overridePath.isNotEmpty() && ! overrideUsed)
        {
            text = "Not executable: " + overridePath + (found != juce::File() ? " (using " + foundPath + ")" : juce::String());
            colour = LF::error;
        }
        else if (found != juce::File())
        {
            text = (overrideUsed ? "Using " : "Found ") + foundPath;
        }
        else
        {
            text = "Not found. Install with: " + installHint (row.label.getText());
            colour = LF::error;
        }

        row.status.setText (text, juce::dontSendNotification);
        row.status.setColour (juce::Label::textColourId, colour);
        row.status.setTooltip (text);
    }

    LinkDropEditor& editor;
    juce::Rectangle<int> card, headingArea;
    juce::Label note, updateNote, jobStatus;
    bool haveYtDlp = false;
    ToolRow ytDlpRow, ffmpegRow;
    juce::TextButton updateButton { "Update yt-dlp" };
    IconButton closeButton { IconButton::Icon::close, "Close settings (Esc)" };
    std::unique_ptr<juce::FileChooser> chooser;
};

} // namespace linkdrop

using namespace linkdrop;

//==============================================================================
LinkDropEditor::LinkDropEditor (LinkDropProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setLookAndFeel (&lookAndFeel);
    setWantsKeyboardFocus (true);

    using Icon = IconButton::Icon;

    settingsButton = std::make_unique<IconButton> (Icon::settings, "Settings: tool paths, update yt-dlp");
    settingsButton->onClick = [this] { showSettings (true); };
    addAndMakeVisible (*settingsButton);

    pinButton = std::make_unique<IconButton> (Icon::pin, "Keep LinkDrop on top of your DAW");
    pinButton->setClickingTogglesState (true);
    pinButton->onClick = [this] { setAlwaysOnTop (pinButton->getToggleState()); };

    if (isStandaloneApp())
    {
        pinButton->setToggleState (audioProcessor.getGlobalSettings().getAppAlwaysOnTop(), juce::dontSendNotification);
        addAndMakeVisible (*pinButton);
    }

    urlBox.setTextToShowWhenEmpty ("Paste or drop a link  (https://...)", LF::textDim);
    urlBox.setFont (juce::FontOptions (14.0f));
    urlBox.setIndents (12, 0);
    urlBox.setBorder ({ 0, 0, 0, 30 });
    urlBox.setJustification (juce::Justification::centredLeft);
    urlBox.setText (audioProcessor.getState().lastUrl, false);
    urlBox.onReturnKey = [this] { if (! busy) grabOrStop(); };
    urlBox.onTextChange = [this] { audioProcessor.setLastUrl (urlBox.getText()); };
    addAndMakeVisible (urlBox);

    // Many hosts swallow Cmd+V, so pasting has a button too.
    pasteButton = std::make_unique<IconButton> (Icon::paste, "Paste link from clipboard");
    pasteButton->onClick = [this] { pasteLinkFromClipboard(); };
    addAndMakeVisible (*pasteButton);

    grabButton = std::make_unique<GrabButton>();
    grabButton->setStopMode (false);
    grabButton->onClick = [this] { grabOrStop(); };
    addAndMakeVisible (*grabButton);

    folderChip = std::make_unique<FolderChip>();
    folderChip->onClick = [this] { showFolderMenu(); };
    addAndMakeVisible (*folderChip);

    clearButton = std::make_unique<IconButton> (Icon::trash, "Clear the list (files stay on disk)");
    clearButton->onClick = [this] { audioProcessor.clearRecent(); };
    addAndMakeVisible (*clearButton);

    recentList = std::make_unique<RecentList> (*this);
    recentList->pasteHandler = [this] (const juce::String& url) { urlBox.setText (url, true); };
    addAndMakeVisible (*recentList);

    // In the LinkDrop app the window itself resizes; in a host we offer a corner.
    setResizable (! isStandaloneApp(), true);
    setResizeLimits (minWidth, minHeight, maxWidth, maxHeight);
    setSize (defaultWidth, defaultHeight);

    timerCallback();
    startTimerHz (30);
}

LinkDropEditor::~LinkDropEditor()
{
    settingsPanel = nullptr;
    recentList = nullptr;
    setLookAndFeel (nullptr);
}

bool LinkDropEditor::isStandaloneApp() const
{
    return audioProcessor.wrapperType == juce::AudioProcessor::wrapperType_Standalone;
}

//==============================================================================
void LinkDropEditor::paint (juce::Graphics& g)
{
    g.fillAll (LF::background);

    // Faint glow behind the header.
    g.setGradientFill (juce::ColourGradient (LF::accent.withAlpha (0.07f), 0.0f, 0.0f,
                                             juce::Colours::transparentBlack, 0.0f, (float) headerArea.getBottom() + 40.0f, false));
    g.fillRect (getLocalBounds().withHeight (headerArea.getBottom() + 40));

    paintHeader (g);

    // Glow under the Grab button when it's ready.
    if (! grabButton->isStopMode() && grabButton->isEnabled())
    {
        juce::Path p;
        p.addRoundedRectangle (grabButton->getBounds().toFloat().reduced (3.0f, 4.0f).translated (0.0f, 3.0f), 7.0f);
        juce::DropShadow (LF::accent2.withAlpha (0.35f), 14, {}).drawForPath (g, p);
    }

    paintProgress (g);

    // Status line.
    {
        auto r = statusArea;
        const auto showPercent = busy && progress >= 0.0;

        if (showPercent)
        {
            g.setColour (LF::accent);
            g.setFont (capsFont (11.0f));
            g.drawText (juce::String (juce::roundToInt (progress * 100.0)) + "%", r.removeFromRight (40),
                        juce::Justification::centredRight);
        }

        const auto hint = statusText.isEmpty();
        g.setColour (statusIsError ? LF::error : hint ? LF::textDim : LF::text);
        g.setFont (juce::FontOptions (11.5f));
        g.drawFittedText (hint ? juce::String ("Only grab audio you have the rights to use.") : statusText,
                          r, juce::Justification::centredLeft, 1, 1.0f);
    }

    // Section label.
    {
        auto r = sectionArea;
        g.setColour (LF::textDim);
        g.setFont (capsFont (10.5f));
        const juce::String label ("RECENT");
        g.drawText (label, r, juce::Justification::centredLeft);

        if (recentCount > 0)
        {
            const auto w = (int) juce::GlyphArrangement::getStringWidth (capsFont (10.5f), label);
            g.setColour (LF::accent.withAlpha (0.8f));
            g.drawText (juce::String (recentCount), r.withTrimmedLeft (w + 6), juce::Justification::centredLeft);
        }
    }

    // List panel.
    g.setColour (LF::panel);
    g.fillRoundedRectangle (listArea.toFloat(), 9.0f);
    g.setColour (LF::line.withAlpha (0.6f));
    g.drawRoundedRectangle (listArea.toFloat().reduced (0.5f), 9.0f, 1.0f);
}

void LinkDropEditor::paintHeader (juce::Graphics& g)
{
    // Logo mark.
    const auto logo = logoArea.toFloat();
    auto drop = logoPath();
    drop.applyTransform (juce::AffineTransform::scale (logo.getHeight() / 24.0f).translated (logo.getX(), logo.getY()));
    juce::DropShadow (LF::accent.withAlpha (0.4f), 10, {}).drawForPath (g, drop);
    g.setGradientFill (juce::ColourGradient::vertical (LF::accent, logo.getY(), LF::accent2, logo.getBottom()));
    g.fillPath (drop);

    juce::Path arrow;
    const auto s = logo.getHeight() / 24.0f;
    arrow.startNewSubPath (12.0f, 10.0f); arrow.lineTo (12.0f, 17.0f);
    arrow.startNewSubPath (9.0f, 14.2f);  arrow.lineTo (12.0f, 17.2f); arrow.lineTo (15.0f, 14.2f);
    arrow.applyTransform (juce::AffineTransform::scale (s).translated (logo.getX(), logo.getY()));
    g.setColour (LF::background);
    g.strokePath (arrow, juce::PathStrokeType (2.0f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Wordmark: LINK in white, DROP in the gradient.
    const auto font = wordmarkFont (16.0f);
    auto textArea = headerArea.withLeft (logoArea.getRight() + 9).toFloat();
    const auto linkWidth = juce::GlyphArrangement::getStringWidth (font, "LINK");
    const auto dropWidth = juce::GlyphArrangement::getStringWidth (font, "DROP");

    g.setFont (font);
    g.setColour (LF::text);
    g.drawText ("LINK", textArea, juce::Justification::centredLeft);
    textArea.removeFromLeft (linkWidth);
    g.setGradientFill (LF::accentGradient (textArea.withWidth (dropWidth)));
    g.drawText ("DROP", textArea, juce::Justification::centredLeft);

    // Activity meter: idle bars, which come alive while a job runs.
    const auto m = meterArea.toFloat();
    constexpr int bars = 7;
    const auto step = m.getWidth() / (float) bars;
    const auto t = (double) juce::Time::getMillisecondCounter() * 0.001;

    for (int i = 0; i < bars; ++i)
    {
        auto level = 0.18f + 0.06f * (float) ((i * 5) % 3);

        if (busy)
            level = 0.25f + 0.75f * (float) std::abs (std::sin (t * (3.1 + i * 0.7) + i * 1.3));

        const auto h = m.getHeight() * level;
        const auto bar = juce::Rectangle<float> (m.getX() + step * (float) i + step * 0.3f, m.getBottom() - h,
                                                 step * 0.4f, h);

        if (busy)
            g.setGradientFill (juce::ColourGradient::vertical (LF::accent2, m.getY(), LF::accent, m.getBottom()));
        else
            g.setColour (LF::line);

        g.fillRoundedRectangle (bar, 1.0f);
    }
}

void LinkDropEditor::paintProgress (juce::Graphics& g)
{
    const auto r = progressArea.toFloat();
    g.setColour (LF::panelHi);
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);

    juce::Rectangle<float> fill;

    if (busy && progress < 0.0)
    {
        const auto t = (float) ((juce::Time::getMillisecondCounter() % 1300) / 1300.0);
        const auto segment = r.getWidth() * 0.28f;
        fill = juce::Rectangle<float> (r.getX() - segment + (r.getWidth() + segment) * t, r.getY(), segment, r.getHeight())
                   .getIntersection (r);
    }
    else if (progress > 0.0)
    {
        fill = r.withWidth (juce::jmax (r.getHeight(), r.getWidth() * (float) juce::jmin (1.0, progress)));
    }

    if (fill.isEmpty())
        return;

    juce::Path p;
    p.addRoundedRectangle (fill, r.getHeight() * 0.5f);
    juce::DropShadow (LF::accent.withAlpha (0.55f), 8, {}).drawForPath (g, p);
    g.setGradientFill (LF::accentGradient (r));
    g.fillPath (p);
}

void LinkDropEditor::paintOverChildren (juce::Graphics& g)
{
    if (! dropHighlight)
        return;

    const auto r = getLocalBounds().toFloat().reduced (4.0f);
    g.setColour (LF::background.withAlpha (0.75f));
    g.fillRoundedRectangle (r, 10.0f);

    juce::Path outline, dashed;
    outline.addRoundedRectangle (r, 10.0f);
    const float dashes[] = { 7.0f, 5.0f };
    juce::PathStrokeType (1.6f).createDashedStroke (dashed, outline, dashes, 2);
    g.setGradientFill (LF::accentGradient (r));
    g.fillPath (dashed);

    g.setFont (capsFont (15.0f));
    g.drawText ("DROP LINK", r, juce::Justification::centred);
}

void LinkDropEditor::resized()
{
    auto r = getLocalBounds().reduced (14, 10);

    headerArea = r.removeFromTop (30);
    {
        auto h = headerArea;
        logoArea = h.removeFromLeft (22).withSizeKeepingCentre (22, 22);
        settingsButton->setBounds (h.removeFromRight (28).withSizeKeepingCentre (28, 28));

        if (pinButton->isVisible())
        {
            h.removeFromRight (2);
            pinButton->setBounds (h.removeFromRight (28).withSizeKeepingCentre (28, 28));
        }

        h.removeFromRight (8);
        meterArea = h.removeFromRight (36).withSizeKeepingCentre (36, 14);
    }

    r.removeFromTop (10);
    auto urlRow = r.removeFromTop (38);
    grabButton->setBounds (urlRow.removeFromRight (84));
    urlRow.removeFromRight (8);
    urlBox.setBounds (urlRow);
    pasteButton->setBounds (urlRow.removeFromRight (34).withSizeKeepingCentre (28, 28));

    r.removeFromTop (9);
    progressArea = r.removeFromTop (3);
    r.removeFromTop (4);
    statusArea = r.removeFromTop (18);
    r.removeFromTop (6);

    sectionArea = r.removeFromTop (24);
    {
        auto s = sectionArea;
        clearButton->setBounds (s.removeFromRight (24).withSizeKeepingCentre (24, 24));
        s.removeFromRight (4);
        folderChip->setBounds (s.removeFromRight (juce::jmin (folderChip->getIdealWidth(), s.getWidth() - 70)));
    }

    r.removeFromTop (4);
    listArea = r;
    recentList->setBounds (listArea.reduced (2, 4));

    if (settingsPanel != nullptr)
        settingsPanel->setBounds (getLocalBounds());
}

bool LinkDropEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey && settingsPanel != nullptr)
    {
        showSettings (false);
        return true;
    }

    if (key == juce::KeyPress ('v', juce::ModifierKeys::commandModifier, 0) && settingsPanel == nullptr)
    {
        pasteLinkFromClipboard();
        return true;
    }

    return false;
}

//==============================================================================
void LinkDropEditor::timerCallback()
{
    const auto status = audioProcessor.getJobStatus();

    if (status.busy)
        localMessage.clear();

    const auto message = localMessage.isNotEmpty() ? localMessage : status.message;
    const auto isError = localMessage.isNotEmpty() ? localMessageIsError : status.isError;
    const auto newProgress = status.isError ? 0.0 : status.progress; // -1 = indeterminate

    if (message != statusText || isError != statusIsError || ! juce::exactlyEqual (newProgress, progress) || status.busy != busy)
    {
        statusText = message;
        statusIsError = isError;
        progress = newProgress;
        busy = status.busy;
        repaint (progressArea.getUnion (statusArea).expanded (12));
    }

    if (busy)
        repaint (meterArea.expanded (2));

    if (busy && progress < 0.0)
        repaint (progressArea.expanded (12));

    if (grabButton->isStopMode() != busy)
    {
        grabButton->setStopMode (busy);
        repaint (grabButton->getBounds().expanded (20));
    }

    if (busy != wasBusy)
        repaint (meterArea.expanded (2));

    if (settingsPanel != nullptr)
    {
        settingsPanel->setJobStatus (message, isError, busy);

        if (wasBusy && ! busy)
            settingsPanel->refresh();
    }

    wasBusy = busy;

    if (const auto version = audioProcessor.getStateVersion(); version != lastStateVersion)
    {
        lastStateVersion = version;
        const auto state = audioProcessor.getState();
        recentList->setRecords (state.recent);
        recentCount = (int) state.recent.size();
        clearButton->setEnabled (recentCount > 0);
        refreshDestination();
        repaint (sectionArea);
    }
}

void LinkDropEditor::showMessage (const juce::String& message, bool isError)
{
    localMessage = message;
    localMessageIsError = isError;
    timerCallback();
}

void LinkDropEditor::grabOrStop()
{
    if (audioProcessor.getJobStatus().busy)
    {
        audioProcessor.cancelJob();
        return;
    }

    const auto err = audioProcessor.startGrab (urlBox.getText());
    showMessage (err, err.isNotEmpty());
}

void LinkDropEditor::pasteLinkFromClipboard()
{
    const auto clip = juce::SystemClipboard::getTextFromClipboard();
    const auto link = extractLinkFromText (clip);

    if (link.isEmpty())
        return showMessage (clip.trim().isEmpty() ? "The clipboard is empty." : "The clipboard doesn't contain a link.", true);

    urlBox.setText (link, true);
    urlBox.moveCaretToEnd();
    showMessage ("Link pasted. Hit GRAB.", false);
}

void LinkDropEditor::refreshDestination()
{
    folderChip->setFolder (audioProcessor.getState().destination);
    resized();
}

void LinkDropEditor::showFolderMenu()
{
    const auto dest = audioProcessor.getState().destination;

    juce::PopupMenu m;
    m.addSectionHeader (prettyPath (dest));
    m.addItem ("Open folder", [dest]
    {
        dest.createDirectory();
        dest.startAsProcess();
    });
    m.addItem ("Change folder...", [this] { chooseDestination(); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (folderChip.get()).withParentComponent (this));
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
        grabKeyboardFocus();
    }
}

void LinkDropEditor::setAlwaysOnTop (bool onTop)
{
    audioProcessor.getGlobalSettings().setAppAlwaysOnTop (onTop);

    if (auto* window = getTopLevelComponent())
        window->setAlwaysOnTop (onTop);
}

//==============================================================================
void LinkDropEditor::acceptDroppedLink (const juce::String& link)
{
    if (link.isEmpty())
        return showMessage ("That drop didn't contain a link.", true);

    urlBox.setText (link, true);
    urlBox.grabKeyboardFocus();
    showMessage ("Link dropped. Hit GRAB.", false);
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
