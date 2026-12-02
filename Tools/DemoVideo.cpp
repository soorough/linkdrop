// LinkDrop - AGPL-3.0 (see LICENSE)
//
// Dev tool: renders the launch video (1920x1080, 30 fps, ~27 s) to an MP4.
//
// The LinkDrop windows in the video are the real editor (plug-in and app),
// captured frame by frame while doing a real grab of a CC0 loop from
// Wikimedia Commons. The DAW around them is an illustration (not any
// particular product); the dropped track's waveform and meter come from the
// grabbed file. The soundtrack is synthesised (Tools/DemoSoundtrack.h), so it
// is free of any copyright, and every cut lands on its beat grid.
//
// Usage: LinkDropDemoVideo <output.mp4>     (needs yt-dlp and ffmpeg on PATH)

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "DemoSoundtrack.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <cstdio>

using demo::at;

namespace
{
    using LF = linkdrop::LinkDropLookAndFeel;
    using Rect = juce::Rectangle<float>;
    using Pt = juce::Point<float>;

    constexpr int W = 1920, H = 1080, fps = 30;
    constexpr float snapScale = 4.0f;     // editor snapshots are rendered at 4x for close-ups
    constexpr float worldEditorScale = 1.5f;

    const juce::String demoUrl = "https://commons.wikimedia.org/wiki/File:Funk_carioca_8_bar_loop.ogg";

    //==========================================================================
    // Beat-grid timeline (see demo::at). 124 BPM, one bar = 1.94 s.
    const double tPaste      = at (1, 2);     // click paste
    const double tWhipToGrab = at (2, 1);
    const double tGrab       = at (2, 2);     // click GRAB
    const double tToProgress = at (2, 3);
    const double tToRow      = at (3, 2.5);
    const double tPullBack   = at (3, 4);
    const double tPress      = at (4, 1.25);  // press the row
    const double tDrop       = at (5, 1);     // file lands: the music drops
    const double tFeatures   = at (7, 1);
    const double tApp        = at (9, 1);
    const double tFree       = at (11, 1);
    const double tEnd        = at (12, 1);
    const double tTotal      = at (15, 1);

    //==========================================================================
    double clamp01 (double x)                   { return juce::jlimit (0.0, 1.0, x); }
    double phase (double t, double a, double b) { return clamp01 ((t - a) / (b - a)); }
    double easeInOut (double x)                 { return x < 0.5 ? 16 * x * x * x * x * x : 1 - std::pow (-2 * x + 2, 5) / 2; }
    double easeOut (double x)                   { return 1 - std::pow (1 - x, 3); }
    double easeOutExpo (double x)               { return x >= 1.0 ? 1.0 : 1 - std::pow (2.0, -10.0 * x); }
    double easeOutBack (double x)               { const auto c = 1.9; return 1 + (c + 1) * std::pow (x - 1, 3) + c * std::pow (x - 1, 2); }

    float lerp (float a, float b, double u) { return a + (b - a) * (float) u; }
    Pt lerp (Pt a, Pt b, double u)          { return a + (b - a) * (float) u; }

    struct Fade
    {
        Fade (juce::Graphics& gr, float alpha) : g (gr), active (alpha < 0.999f)
        {
            if (active) g.beginTransparencyLayer (juce::jlimit (0.0f, 1.0f, alpha));
        }
        ~Fade() { if (active) g.endTransparencyLayer(); }
        juce::Graphics& g;
        bool active;
    };

    juce::Font heavy (float size, float kerning = -0.01f) { return juce::FontOptions ("Avenir Next", "Heavy", size).withKerningFactor (kerning); }
    juce::Font demi (float size, float kerning = 0.0f)    { return juce::FontOptions ("Avenir Next", "Demi Bold", size).withKerningFactor (kerning); }
    juce::Font ui (float size, bool bold = false)         { return juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain); }

    float textWidth (const juce::Font& f, const juce::String& s) { return juce::GlyphArrangement::getStringWidth (f, s); }

    juce::ColourGradient accentH (Rect r) { return juce::ColourGradient::horizontal (LF::accent, r.getX(), LF::accent2, r.getRight()); }

    juce::Path logoPath (Rect r)
    {
        juce::Path p;
        p.startNewSubPath (12.0f, 2.0f);
        p.cubicTo (14.5f, 6.0f, 19.5f, 10.0f, 19.5f, 14.5f);
        p.cubicTo (19.5f, 18.6f, 16.2f, 22.0f, 12.0f, 22.0f);
        p.cubicTo (7.8f, 22.0f, 4.5f, 18.6f, 4.5f, 14.5f);
        p.cubicTo (4.5f, 10.0f, 9.5f, 6.0f, 12.0f, 2.0f);
        p.closeSubPath();
        p.applyTransform (juce::AffineTransform::scale (r.getHeight() / 24.0f).translated (r.getX(), r.getY()));
        return p;
    }

    void drawLogo (juce::Graphics& g, Rect r)
    {
        auto drop = logoPath (r);
        juce::DropShadow (LF::accent.withAlpha (0.55f), (int) (r.getHeight() * 0.6f), {}).drawForPath (g, drop);
        g.setGradientFill (juce::ColourGradient::vertical (LF::accent, r.getY(), LF::accent2, r.getBottom()));
        g.fillPath (drop);

        const auto s = r.getHeight() / 24.0f;
        juce::Path arrow;
        arrow.startNewSubPath (12.0f, 10.0f); arrow.lineTo (12.0f, 17.0f);
        arrow.startNewSubPath (9.0f, 14.2f);  arrow.lineTo (12.0f, 17.2f); arrow.lineTo (15.0f, 14.2f);
        arrow.applyTransform (juce::AffineTransform::scale (s).translated (r.getX(), r.getY()));
        g.setColour (LF::background);
        g.strokePath (arrow, juce::PathStrokeType (2.0f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void drawCursor (juce::Graphics& g, Pt p, float scale = 1.5f)
    {
        juce::Path arrow;
        arrow.startNewSubPath (0, 0);
        arrow.lineTo (0, 25); arrow.lineTo (6.5f, 19.5f); arrow.lineTo (11, 29);
        arrow.lineTo (15, 27); arrow.lineTo (10.5f, 18); arrow.lineTo (19, 18);
        arrow.closeSubPath();
        arrow.applyTransform (juce::AffineTransform::scale (scale).translated (p));
        juce::DropShadow (juce::Colours::black.withAlpha (0.55f), 10, { 2, 4 }).drawForPath (g, arrow);
        g.setColour (juce::Colours::black);
        g.fillPath (arrow);
        g.setColour (juce::Colours::white);
        g.strokePath (arrow, juce::PathStrokeType (2.0f, juce::PathStrokeType::mitered));
    }

    void drawRing (juce::Graphics& g, Pt p, double since, float maxR = 60.0f)
    {
        if (since < 0.0 || since > 0.5) return;
        const auto u = (float) (since / 0.5);
        const auto r = 12.0f + maxR * (float) easeOutExpo (u);
        g.setColour (LF::accent.withAlpha (0.9f * (1.0f - u)));
        g.drawEllipse (p.x - r, p.y - r, r * 2, r * 2, 4.0f * (1.0f - u) + 1.0f);
    }

    void drawWave (juce::Graphics& g, Rect r, const std::function<float (float)>& level, float step = 3.0f)
    {
        const auto mid = r.getCentreY();
        for (float x = r.getX() + 1.0f; x < r.getRight() - 1.0f; x += step)
        {
            const auto h = juce::jmax (1.0f, level ((x - r.getX()) / r.getWidth()) * r.getHeight() * 0.48f);
            g.fillRect (x, mid - h, step * 0.66f, h * 2.0f);
        }
    }

    //==========================================================================
    /** Generic DAW arrangement in world coordinates. */
    struct Daw
    {
        Rect bounds { 80.0f, 110.0f, 1760.0f, 840.0f };
        static constexpr float headerW = 270.0f, transportH = 58.0f, rulerH = 30.0f, laneH = 96.0f;
        static constexpr int barsVisible = 8;

        struct Track { juce::String name; juce::Colour colour; std::vector<std::pair<float, float>> regions; };
        std::vector<Track> tracks {
            { "Drums",  juce::Colour (0xffff8a3d), { { 0.0f, 4.0f }, { 4.0f, 8.0f } } },
            { "Bass",   juce::Colour (0xffa86bff), { { 0.0f, 3.5f }, { 4.0f, 7.5f } } },
            { "Keys",   juce::Colour (0xff3ddc97), { { 2.0f, 6.0f } } },
            { "Vocals", juce::Colour (0xff4da3ff), { { 4.0f, 8.0f } } },
        };

        float timelineX() const { return bounds.getX() + headerW; }
        float pxPerBar() const  { return (bounds.getRight() - timelineX()) / (float) barsVisible; }
        float lanesTop() const  { return bounds.getY() + transportH + rulerH; }
        Rect lane (int i) const { return { bounds.getX(), lanesTop() + laneH * (float) i, bounds.getWidth(), laneH }; }
        float xForBar (float bar) const { return timelineX() + bar * pxPerBar(); }

        void drawHeader (juce::Graphics& g, Rect lane, const juce::String& name, juce::Colour c, float meter) const
        {
            auto h = lane.withWidth (headerW).reduced (0.0f, 0.5f);
            g.setColour (LF::panel);
            g.fillRect (h);
            g.setColour (c);
            g.fillRect (h.removeFromLeft (5.0f));
            h.removeFromLeft (14.0f);

            auto buttons = h.removeFromRight (78.0f).withSizeKeepingCentre (64.0f, 26.0f);
            for (auto label : { "M", "S" })
            {
                auto b = buttons.removeFromLeft (28.0f);
                buttons.removeFromLeft (8.0f);
                g.setColour (LF::panelHi);
                g.fillRoundedRectangle (b, 5.0f);
                g.setColour (LF::textDim);
                g.setFont (ui (13.0f, true));
                g.drawText (label, b, juce::Justification::centred);
            }

            auto m = h.removeFromRight (10.0f).reduced (0.0f, 18.0f);
            g.setColour (LF::background);
            g.fillRoundedRectangle (m, 2.0f);
            if (meter > 0.0f)
            {
                g.setGradientFill (juce::ColourGradient::vertical (LF::accent2, m.getY(), LF::ok, m.getBottom()));
                g.fillRoundedRectangle (m.withTrimmedTop (m.getHeight() * (1.0f - juce::jlimit (0.0f, 1.0f, meter))), 2.0f);
            }

            g.setColour (LF::text);
            g.setFont (ui (17.0f, true));
            g.drawText (name, h.withTrimmedRight (10.0f), juce::Justification::centredLeft, true);
        }

        void draw (juce::Graphics& g, double playBar, bool playing) const
        {
            juce::Path frame;
            frame.addRoundedRectangle (bounds, 14.0f);
            juce::DropShadow (juce::Colours::black.withAlpha (0.6f), 60, { 0, 24 }).drawForPath (g, frame);
            g.setColour (juce::Colour (0xff0e1016));
            g.fillPath (frame);

            juce::Graphics::ScopedSaveState clip (g);
            g.reduceClipRegion (frame);

            auto top = bounds.withHeight (transportH);
            g.setColour (LF::panel);
            g.fillRect (top);
            auto dots = top.withWidth (90.0f).translated (18.0f, 0.0f);
            for (auto c : { 0xffff5f57, 0xfffebc2e, 0xff28c840 })
            {
                g.setColour (juce::Colour ((juce::uint32) c).withAlpha (0.85f));
                g.fillEllipse (dots.removeFromLeft (22.0f).withSizeKeepingCentre (13.0f, 13.0f));
            }

            auto centre = top.withSizeKeepingCentre (420.0f, 38.0f);
            g.setColour (LF::background);
            g.fillRoundedRectangle (centre, 8.0f);
            auto c = centre.reduced (14.0f, 0.0f);
            {
                auto b = c.removeFromLeft (30.0f).withSizeKeepingCentre (14.0f, 16.0f);
                juce::Path tri;
                tri.addTriangle (b.getX(), b.getY(), b.getX(), b.getBottom(), b.getRight(), b.getCentreY());
                g.setColour (playing ? LF::ok : LF::textDim);
                g.fillPath (tri);
                c.removeFromLeft (8.0f);
                g.setColour (LF::textDim);
                g.fillRect (c.removeFromLeft (30.0f).withSizeKeepingCentre (13.0f, 13.0f));
                c.removeFromLeft (8.0f);
                g.setColour (LF::error.withAlpha (0.8f));
                g.fillEllipse (c.removeFromLeft (30.0f).withSizeKeepingCentre (14.0f, 14.0f));
            }

            const auto bar = (int) std::floor (playBar);
            const auto beat = (int) std::floor ((playBar - bar) * 4.0);
            g.setColour (LF::text);
            g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 19.0f, juce::Font::bold));
            g.drawText (juce::String (bar + 1) + " . " + juce::String (beat + 1) + " . 1", c.removeFromLeft (150.0f), juce::Justification::centred);
            g.setColour (LF::textDim);
            g.setFont (ui (16.0f, true));
            g.drawText ("124 BPM", c, juce::Justification::centredRight);

            auto ruler = Rect (bounds.getX(), bounds.getY() + transportH, bounds.getWidth(), rulerH);
            g.setColour (LF::panel.darker (0.2f));
            g.fillRect (ruler);
            g.setFont (ui (13.0f, true));
            for (int b = 0; b < barsVisible; ++b)
            {
                const auto x = xForBar ((float) b);
                g.setColour (LF::textDim);
                g.drawText (juce::String (b + 1), Rect (x + 6.0f, ruler.getY(), 40.0f, rulerH), juce::Justification::centredLeft);
                g.setColour (LF::line);
                g.fillRect (x, ruler.getY() + 8.0f, 1.0f, rulerH - 8.0f);
            }

            for (size_t i = 0; i < tracks.size(); ++i)
            {
                const auto& tr = tracks[i];
                const auto l = lane ((int) i);
                juce::Random rnd ((juce::int64) (i * 7919 + 17));
                drawHeader (g, l, tr.name, tr.colour,
                            playing ? 0.35f + 0.45f * (float) std::abs (std::sin (playBar * 9.0 + (double) i)) : 0.0f);

                for (const auto& [a, b] : tr.regions)
                {
                    const auto seed = rnd.nextInt();
                    const auto r = Rect (xForBar (a) + 1.0f, l.getY() + 6.0f, (b - a) * pxPerBar() - 2.0f, laneH - 12.0f);
                    g.setColour (tr.colour.withAlpha (0.28f));
                    g.fillRoundedRectangle (r, 5.0f);
                    g.setColour (tr.colour.withAlpha (0.9f));
                    g.drawRoundedRectangle (r.reduced (0.75f), 5.0f, 1.5f);
                    g.fillRoundedRectangle (r.withHeight (20.0f), 5.0f);
                    g.setColour (LF::background);
                    g.setFont (ui (13.0f, true));
                    g.drawText (tr.name, r.withHeight (20.0f).reduced (8.0f, 0.0f), juce::Justification::centredLeft, true);
                    g.setColour (tr.colour.brighter (0.4f).withAlpha (0.9f));
                    drawWave (g, r.withTrimmedTop (22.0f).reduced (2.0f, 4.0f), [seed] (float u)
                    {
                        juce::Random rr ((juce::int64) seed + (juce::int64) (u * 600.0f));
                        const auto pulse = std::pow (1.0f - std::fmod (u * 16.0f, 1.0f), 2.5f);
                        return 0.15f + 0.45f * pulse + 0.3f * rr.nextFloat();
                    });
                }

                g.setColour (LF::line.withAlpha (0.6f));
                g.fillRect (l.getX(), l.getBottom() - 0.5f, l.getWidth(), 1.0f);
            }

            for (int b = 1; b < barsVisible; ++b)
            {
                g.setColour (juce::Colours::white.withAlpha (0.03f));
                g.fillRect (xForBar ((float) b), lanesTop(), 1.0f, bounds.getBottom() - lanesTop());
            }
        }
    };

    //==========================================================================
    struct Capture
    {
        juce::Image idle, pasted, done, selected, app;
        std::vector<juce::Image> grab;
        Pt paste, grabButton, urlBox, progress, row, pin; // editor coordinates
        juce::File wav;
    };

    template <typename Pred>
    juce::Component* findChild (juce::Component& root, Pred&& pred)
    {
        for (auto* c : root.getChildren())
        {
            if (pred (*c)) return c;
            if (auto* found = findChild (*c, pred)) return found;
        }
        return nullptr;
    }

    juce::Image snapshot (juce::Component& c) { return c.createComponentSnapshot (c.getLocalBounds(), true, snapScale); }

    Pt centreIn (juce::Component& editor, juce::Component* c)
    {
        return c == nullptr ? Pt() : editor.getLocalArea (c->getParentComponent(), c->getBounds()).getCentre().toFloat();
    }

    void setUpState (LinkDropProcessor& p, const juce::File& destination, const std::vector<linkdrop::GrabRecord>& recent = {})
    {
        linkdrop::LinkDropState state;
        state.destination = destination;
        state.recent = recent;
        juce::MemoryBlock block;
        juce::AudioProcessor::copyXmlToBinary (*state.toXml(), block);
        p.setStateInformation (block.getData(), (int) block.getSize());
    }

    juce::Button* findButtonWithTooltip (juce::Component& root, const juce::String& start)
    {
        return dynamic_cast<juce::Button*> (findChild (root, [start] (juce::Component& c)
        {
            auto* b = dynamic_cast<juce::Button*> (&c);
            return b != nullptr && b->getTooltip().startsWith (start);
        }));
    }

    Capture captureEditors (const juce::File& destination)
    {
        Capture cap;
        LinkDropProcessor processor;
        setUpState (processor, destination);

        std::unique_ptr<LinkDropEditor> editor (dynamic_cast<LinkDropEditor*> (processor.createEditorAndMakeActive()));
        auto* urlBox = dynamic_cast<juce::TextEditor*> (findChild (*editor, [] (juce::Component& c) { return dynamic_cast<juce::TextEditor*> (&c) != nullptr; }));
        auto* grab = findChild (*editor, [] (juce::Component& c) { return c.getName() == "Grab"; });

        cap.paste = centreIn (*editor, findButtonWithTooltip (*editor, "Paste link"));
        cap.grabButton = centreIn (*editor, grab);
        cap.urlBox = centreIn (*editor, urlBox);
        cap.progress = { cap.urlBox.x, cap.urlBox.y + 34.0f };

        editor->showMessage ({}, false);
        cap.idle = snapshot (*editor);

        urlBox->setText (demoUrl, false);
        urlBox->setCaretPosition (0);
        editor->showMessage ("Link pasted. Hit GRAB.", false);
        cap.pasted = snapshot (*editor);

        if (const auto err = processor.startGrab (demoUrl); err.isNotEmpty())
        {
            std::cerr << "grab failed to start: " << err << "\n";
            return cap;
        }

        auto tail = 0;
        const auto deadline = juce::Time::getMillisecondCounter() + 60000;
        while (tail < 4 && juce::Time::getMillisecondCounter() < deadline)
        {
            editor->showMessage ({}, false);
            cap.grab.push_back (snapshot (*editor));
            if (! processor.getJobStatus().busy) ++tail;
            juce::Thread::sleep (1000 / fps);
        }

        editor->showMessage ({}, false);
        cap.done = snapshot (*editor);

        const auto st = processor.getState();
        if (st.recent.empty() || processor.getJobStatus().isError)
        {
            std::cerr << "grab failed: " << processor.getJobStatus().message << "\n";
            return cap;
        }

        cap.wav = st.recent.front().file;

        if (auto* list = dynamic_cast<juce::ListBox*> (findChild (*editor, [] (juce::Component& c) { return dynamic_cast<juce::ListBox*> (&c) != nullptr; })))
        {
            cap.row = editor->getLocalArea (list, list->getRowPosition (0, true)).getCentre().toFloat().translated (-90.0f, 0.0f);
            list->selectRow (0);
            cap.selected = snapshot (*editor);
        }

        // The app (single-window) version, with the pin switched on.
        {
            juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_Standalone);
            LinkDropProcessor appProcessor;
            juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_Undefined);
            setUpState (appProcessor, destination, st.recent);

            std::unique_ptr<LinkDropEditor> appEditor (dynamic_cast<LinkDropEditor*> (appProcessor.createEditorAndMakeActive()));
            if (auto* pin = findButtonWithTooltip (*appEditor, "Keep LinkDrop on top"))
            {
                pin->setToggleState (true, juce::dontSendNotification);
                cap.pin = centreIn (*appEditor, pin);
            }

            appEditor->showMessage ("Saved Funk carioca 8 bar loop.wav", false);
            cap.app = snapshot (*appEditor);
        }

        std::cout << "captured " << cap.grab.size() << " grab frames, file " << cap.wav.getFileName() << "\n";
        return cap;
    }

    //==========================================================================
    struct Audio { std::vector<float> peaks, rms; double seconds = 0.0; };

    Audio analyse (const juce::File& wav)
    {
        Audio a;
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (wav));
        if (reader == nullptr) return a;

        juce::AudioBuffer<float> buf ((int) reader->numChannels, (int) reader->lengthInSamples);
        reader->read (&buf, 0, buf.getNumSamples(), 0, true, true);
        a.seconds = (double) buf.getNumSamples() / reader->sampleRate;

        constexpr int columns = 500;
        for (int c = 0; c < columns; ++c)
        {
            const auto s0 = buf.getNumSamples() * c / columns, n = buf.getNumSamples() / columns;
            float peak = 0.0f;
            for (int ch = 0; ch < buf.getNumChannels(); ++ch)
                peak = juce::jmax (peak, buf.getMagnitude (ch, s0, n));
            a.peaks.push_back (peak);
        }

        if (const auto top = *std::max_element (a.peaks.begin(), a.peaks.end()); top > 0.0f)
            for (auto& p : a.peaks) p /= top;

        const auto perFrame = (int) (reader->sampleRate / fps);
        for (int s = 0; s + perFrame <= buf.getNumSamples(); s += perFrame)
            a.rms.push_back (buf.getRMSLevel (0, s, perFrame));

        return a;
    }

    //==========================================================================
    struct Camera
    {
        Pt focus { W * 0.5f, H * 0.5f };   // world point...
        Pt anchor { W * 0.5f, H * 0.5f };  // ...that lands here on screen
        float zoom = 1.0f, rotation = 0.0f; // degrees

        juce::AffineTransform transform() const
        {
            return juce::AffineTransform::translation (-focus.x, -focus.y)
                .rotated (juce::degreesToRadians (rotation))
                .scaled (zoom)
                .translated (anchor.x, anchor.y);
        }

        static Camera mix (const Camera& a, const Camera& b, double u)
        {
            return { lerp (a.focus, b.focus, u), lerp (a.anchor, b.anchor, u), lerp (a.zoom, b.zoom, u), lerp (a.rotation, b.rotation, u) };
        }
    };

    //==========================================================================
    struct Renderer
    {
        Capture& cap;
        Audio& audio;
        Daw daw;
        juce::Image blurredDaw;
        std::vector<juce::Image> grain;

        Rect editorWorld() const { return { 1060.0f, 250.0f, 440.0f * worldEditorScale, 320.0f * worldEditorScale }; }
        Pt world (Pt editorPt) const { return editorWorld().getTopLeft() + editorPt * worldEditorScale; }

        int newLane() const      { return (int) daw.tracks.size(); }
        float regionBar() const  { return 1.0f; }
        float regionBars() const { return (float) (audio.seconds * demo::bpm / 240.0); }
        Pt dropPoint() const     { return { daw.xForBar (regionBar()) + 40.0f, daw.lane (newLane()).getCentreY() }; }
        Rect newRegion() const
        {
            const auto lane = daw.lane (newLane());
            return { daw.xForBar (regionBar()) + 1.0f, lane.getY() + 6.0f, regionBars() * daw.pxPerBar() - 2.0f, Daw::laneH - 12.0f };
        }

        //======================================================================
        Camera cameraAt (double t) const
        {
            const auto url = world (cap.urlBox), grabB = world (cap.grabButton), prog = world (cap.progress), row = world (cap.row);
            const Pt centre (W * 0.5f, H * 0.5f);

            struct Key { double t; Camera c; };
            const auto open = lerp (url, grabB, 0.32);
            const Pt deskFocus (1140.0f, 480.0f), dropFocus (1000.0f, 530.0f);

            const std::vector<Key> keys {
                { 0.0,                  { open, { W * 0.5f, H * 0.4f }, 2.1f, -5.0f } },
                { tWhipToGrab - 0.12,   { open, { W * 0.5f, H * 0.4f }, 2.35f, -3.0f } },
                { tWhipToGrab + 0.12,   { grabB, { W * 0.6f, H * 0.42f }, 3.1f, 3.0f } },
                { tToProgress,          { grabB, { W * 0.6f, H * 0.42f }, 3.25f, 2.0f } },
                { tToProgress + 0.45,   { prog, { W * 0.55f, H * 0.4f }, 2.2f, 1.0f } },
                { tToRow,               { prog, { W * 0.55f, H * 0.4f }, 2.3f, 0.0f } },
                { tToRow + 0.45,        { row,  { W * 0.55f, H * 0.42f }, 2.15f, -1.5f } },
                { tPullBack,            { row,  { W * 0.55f, H * 0.42f }, 2.25f, -1.0f } },
                { tPullBack + 0.5,      { deskFocus, centre, 1.26f, 0.0f } },
                { tPress,               { deskFocus, centre, 1.28f, 0.0f } },
                { tDrop,                { dropFocus, centre, 1.36f, 0.0f } },
                { tDrop + 0.05,         { dropFocus, centre, 1.36f, 0.0f } },
                { tFeatures,            { newRegion().getCentre().translated (120.0f, -60.0f), centre, 1.6f, 0.0f } },
            };

            if (t <= keys.front().t) return keys.front().c;
            for (size_t i = 1; i < keys.size(); ++i)
                if (t <= keys[i].t)
                {
                    const auto u = phase (t, keys[i - 1].t, keys[i].t);
                    return Camera::mix (keys[i - 1].c, keys[i].c, i == keys.size() - 1 ? easeOut (u) : easeInOut (u));
                }
            return keys.back().c;
        }

        Pt shake (double t) const
        {
            const auto since = t - tDrop;
            if (since < 0.0 || since > 0.45) return {};
            const auto amp = 14.0f * (float) std::exp (-since / 0.1);
            return { amp * (float) std::sin (since * 91.0), amp * (float) std::cos (since * 73.0) };
        }

        //======================================================================
        const juce::Image& editorFrame (double t) const
        {
            if (t < tPaste) return cap.idle;
            if (t < tGrab)  return cap.pasted;

            if (! cap.grab.empty())
            {
                const auto i = (int) ((t - tGrab) * fps);
                if (i < (int) cap.grab.size()) return cap.grab[(size_t) i];
            }

            if (t >= tPress && t < tFeatures) return cap.selected;
            return cap.done;
        }

        void drawEditorWindow (juce::Graphics& g, Rect content, const juce::Image& img, const juce::String& title, float glow) const
        {
            const auto frame = content.withTop (content.getY() - 32.0f).expanded (1.0f);
            juce::Path p;
            p.addRoundedRectangle (frame, 12.0f);
            juce::DropShadow (juce::Colours::black.withAlpha (0.75f), 70, { 0, 30 }).drawForPath (g, p);
            juce::DropShadow (LF::accent.withAlpha (0.10f + 0.25f * glow), 90, {}).drawForPath (g, p);

            g.setColour (juce::Colour (0xff15171f));
            g.fillPath (p);
            auto bar = frame.withHeight (32.0f);
            auto dots = bar.withWidth (76.0f).translated (12.0f, 0.0f);
            for (auto c : { 0xffff5f57, 0xfffebc2e, 0xff28c840 })
            {
                g.setColour (juce::Colour ((juce::uint32) c).withAlpha (0.9f));
                g.fillEllipse (dots.removeFromLeft (19.0f).withSizeKeepingCentre (11.0f, 11.0f));
            }
            g.setColour (LF::textDim);
            g.setFont (ui (14.0f, true));
            g.drawText (title, bar, juce::Justification::centred);

            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (p);
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (img, content, juce::RectanglePlacement::stretchToFit);
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.drawRoundedRectangle (frame.reduced (0.5f), 12.0f, 1.0f);
        }

        void drawNewTrack (juce::Graphics& g, double t, double playBar, bool playing) const
        {
            const auto appear = (float) easeOutExpo (phase (t, tDrop, tDrop + 0.35));
            if (appear <= 0.0f) return;

            const auto lane = daw.lane (newLane());
            const auto name = cap.wav.getFileNameWithoutExtension();

            Fade fade (g, appear);
            const auto flash = 1.0f - (float) phase (t, tDrop, tDrop + 0.9);
            g.setColour (LF::accent.withAlpha (0.22f * flash));
            g.fillRect (lane);

            const auto frameIndex = (int) ((playBar - regionBar()) / regionBars() * audio.seconds * fps);
            const auto meter = playing && frameIndex >= 0 && frameIndex < (int) audio.rms.size()
                                   ? juce::jmin (1.0f, audio.rms[(size_t) frameIndex] * 3.2f) : 0.0f;
            daw.drawHeader (g, lane, name, LF::accent, meter);

            const auto full = newRegion();
            const auto reveal = (float) easeOut (phase (t, tDrop, tDrop + 0.5));
            const auto region = full.withWidth (full.getWidth() * reveal);

            juce::Path rp;
            rp.addRoundedRectangle (region, 5.0f);
            juce::DropShadow (LF::accent2.withAlpha (0.5f * flash), 30, {}).drawForPath (g, rp);
            g.setColour (LF::accent.withAlpha (0.18f));
            g.fillPath (rp);
            g.setGradientFill (accentH (full));
            g.strokePath (rp, juce::PathStrokeType (1.5f));
            {
                juce::Graphics::ScopedSaveState s (g);
                g.reduceClipRegion (rp);
                g.fillRect (full.withHeight (20.0f));
                g.setColour (LF::background);
                g.setFont (ui (13.0f, true));
                g.drawText (name, full.withHeight (20.0f).reduced (8.0f, 0.0f), juce::Justification::centredLeft, true);

                const auto& peaks = audio.peaks;
                g.setColour (LF::accent.brighter (0.3f));
                drawWave (g, full.withTrimmedTop (22.0f).reduced (2.0f, 4.0f), [&peaks] (float u)
                {
                    return peaks.empty() ? 0.0f : 0.08f + 0.92f * peaks[(size_t) juce::jlimit (0, (int) peaks.size() - 1, (int) (u * (float) peaks.size()))];
                }, 2.5f);
            }
        }

        void drawPlayhead (juce::Graphics& g, double playBar) const
        {
            const auto x = daw.xForBar ((float) playBar);
            const auto top = daw.bounds.getY() + Daw::transportH;
            g.setColour (juce::Colours::white.withAlpha (0.9f));
            g.fillRect (x - 1.0f, top, 2.0f, daw.bounds.getBottom() - top);
            juce::Path head;
            head.addTriangle (x - 8.0f, top, x + 8.0f, top, x, top + 12.0f);
            g.fillPath (head);
        }

        void drawDragGhost (juce::Graphics& g, Pt at, float alpha) const
        {
            const auto name = cap.wav.getFileNameWithoutExtension();
            const auto f = demi (22.0f);
            auto card = Rect (at.x + 18.0f, at.y + 18.0f, 92.0f + textWidth (f, name), 64.0f);

            Fade fade (g, alpha);
            juce::Path p;
            p.addRoundedRectangle (card, 14.0f);
            juce::DropShadow (LF::accent2.withAlpha (0.55f), 40, {}).drawForPath (g, p);
            g.setColour (LF::panelHi);
            g.fillPath (p);
            g.setGradientFill (accentH (card));
            g.strokePath (p, juce::PathStrokeType (2.0f));

            auto badge = card.reduced (10.0f).removeFromLeft (44.0f);
            g.setColour (LF::background);
            g.fillRoundedRectangle (badge, 8.0f);
            g.setGradientFill (juce::ColourGradient::vertical (LF::accent, badge.getY(), LF::accent2, badge.getBottom()));
            constexpr float hs[] = { 0.35f, 0.75f, 0.5f, 1.0f, 0.6f, 0.3f };
            for (int i = 0; i < 6; ++i)
            {
                const auto x = badge.getX() + 8.0f + (float) i * 5.4f, h = 26.0f * hs[i];
                g.fillRoundedRectangle (x, badge.getCentreY() - h * 0.5f, 2.8f, h, 1.4f);
            }
            g.setColour (LF::text);
            g.setFont (f);
            g.drawText (name, card.withTrimmedLeft (68.0f), juce::Justification::centredLeft);
        }

        //======================================================================
        void drawBackground (juce::Graphics& g, double t) const
        {
            g.fillAll (juce::Colour (0xff06070a));
            const auto d = (float) std::sin (t * 0.4);
            const Pt c1 (W * (0.2f + 0.05f * d), H * 0.2f), c2 (W * (0.85f - 0.05f * d), H * 0.85f);
            g.setGradientFill (juce::ColourGradient (LF::accent.withAlpha (0.16f), c1, juce::Colours::transparentBlack, c1.translated (850, 0), true));
            g.fillRect (0, 0, W, H);
            g.setGradientFill (juce::ColourGradient (LF::accent2.withAlpha (0.14f), c2, juce::Colours::transparentBlack, c2.translated (850, 0), true));
            g.fillRect (0, 0, W, H);
        }

        void drawFinish (juce::Graphics& g, int frameIndex) const
        {
            g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, W * 0.5f, H * 0.5f,
                                                     juce::Colours::black.withAlpha (0.55f), 0.0f, 0.0f, true));
            g.fillRect (0, 0, W, H);

            // Static grain: animated grain looks nice but makes the file ~10x bigger.
            juce::ignoreUnused (frameIndex);
            const auto& tile = grain.front();
            for (int y = 0; y < H; y += tile.getHeight())
                for (int x = 0; x < W; x += tile.getWidth())
                    g.drawImageAt (tile, x, y);
        }

        /** A line of big type that slides up into place. Parts starting with '*' get the gradient. */
        void drawLine (juce::Graphics& g, const juce::StringArray& parts, float x, float baselineY, float size,
                       double t, double in, double out, bool centred = false) const
        {
            if (t < in || t > out + 0.25) return;
            const auto p = (float) easeOutExpo (phase (t, in, in + 0.45));
            const auto leave = (float) easeInOut (phase (t, out, out + 0.22));
            const auto f = heavy (size);

            float total = 0.0f;
            for (auto& s : parts) total += textWidth (f, s.trimCharactersAtStart ("*"));
            auto px = centred ? x - total * 0.5f : x;

            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (Rect (0.0f, baselineY - size * 1.05f, (float) W, size * 1.3f).toNearestInt());
            const auto dy = size * 1.1f * (1.0f - p) - size * 1.1f * leave;

            for (auto& part : parts)
            {
                const auto grad = part.startsWith ("*");
                const auto text = part.trimCharactersAtStart ("*");
                const auto w = textWidth (f, text);
                const auto r = Rect (px, baselineY - size + dy, w + 4.0f, size * 1.25f);
                if (grad) g.setGradientFill (accentH (r));
                else      g.setColour (LF::text);
                g.setFont (f);
                g.drawText (text, r, juce::Justification::topLeft, false);
                px += w;
            }
        }

        void drawScrim (juce::Graphics& g, float alpha) const
        {
            if (alpha <= 0.0f) return;
            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.85f * alpha), 260.0f, 930.0f,
                                                     juce::Colours::transparentBlack, 1250.0f, 520.0f, true));
            g.fillRect (0, 0, W, H);
        }

        //======================================================================
        void drawProductScenes (juce::Graphics& g, double t) const
        {
            if (t >= tFeatures + 0.05) return;

            const auto cam = cameraAt (t);
            const auto sh = shake (t);
            const auto xf = cam.transform().translated (sh.x, sh.y);
            const auto outFade = 1.0f - (float) phase (t, tFeatures - 0.12, tFeatures);

            Fade fade (g, outFade);
            juce::Graphics::ScopedSaveState s (g);
            g.addTransform (xf);

            const auto dawAlpha = (float) phase (t, tPullBack - 0.15, tPullBack + 0.35);
            const auto playing = t >= tDrop + 0.1;
            const auto playBar = playing ? regionBar() + (t - tDrop - 0.1) * demo::bpm / 240.0 : (double) regionBar();

            if (dawAlpha > 0.0f)
            {
                Fade dawFade (g, dawAlpha);
                daw.draw (g, playBar, playing);
                drawNewTrack (g, t, playBar, playing);
                if (t >= tDrop) drawPlayhead (g, playBar);
            }

            // The LinkDrop window; steps aside after the drop so the track takes focus.
            const auto aside = (float) easeInOut (phase (t, tDrop + 0.3, tDrop + 1.2));
            juce::Graphics::ScopedSaveState ws (g);
            g.addTransform (juce::AffineTransform::translation (140.0f * aside, 40.0f * aside));
            drawEditorWindow (g, editorWorld(), editorFrame (t), "LinkDrop", t < tPullBack ? 1.0f : 0.3f);

            // Glow on the URL box as the link lands.
            if (const auto since = t - tPaste; since >= 0.0 && since < 0.6)
            {
                const auto box = Rect (0, 0, 314.0f, 38.0f).withCentre (cap.urlBox);
                juce::Path p;
                p.addRoundedRectangle (Rect (world (box.getTopLeft()), world (box.getBottomRight())), 10.0f);
                juce::DropShadow (LF::accent.withAlpha (0.8f * (1.0f - (float) (since / 0.6))), 24, {}).drawForPath (g, p);
            }
        }

        void drawProductOverlay (juce::Graphics& g, double t) const
        {
            if (t >= tFeatures) return;
            const auto cam = cameraAt (t);
            const auto sh = shake (t);
            const auto xf = cam.transform().translated (sh.x, sh.y);
            auto screen = [&] (Pt w) { xf.transformPoint (w.x, w.y); return w; };

            const auto paste = world (cap.paste), grabB = world (cap.grabButton), row = world (cap.row);
            const auto drop = dropPoint();

            Pt cur;
            bool pressed = false;
            auto move = [] (Pt a, Pt b, double u) { return lerp (a, b, easeInOut (clamp01 (u))); };

            if (t < tPaste)                 cur = move (paste.translated (70.0f, 50.0f), paste, phase (t, 0.05, tPaste - 0.05));
            else if (t < tWhipToGrab)       cur = paste;
            else if (t < tGrab)             cur = move (paste, grabB, phase (t, tWhipToGrab, tGrab - 0.06));
            else if (t < tToRow + 0.3)      cur = grabB;
            else if (t < tPress)            cur = move (grabB, row, phase (t, tToRow + 0.3, tPress - 0.05));
            else if (t < tDrop)
            {
                const auto u = easeInOut (phase (t, tPress + 0.1, tDrop));
                cur = lerp (row, drop, u) + Pt (0.0f, (float) std::sin (u * juce::MathConstants<double>::pi) * -140.0f);
                pressed = true;
            }
            else                            cur = drop;

            const std::array<std::pair<double, Pt>, 4> clicks { { { tPaste, paste }, { tGrab, grabB }, { tPress, row }, { tDrop, drop } } };
            for (const auto& [when, where] : clicks)
                drawRing (g, screen (where), t - when, when == tDrop ? 160.0f : 60.0f);

            if (const auto cursorAlpha = 1.0f - (float) phase (t, tDrop + 0.6, tDrop + 0.9); cursorAlpha > 0.0f)
            {
                Fade f (g, cursorAlpha);
                if (pressed) drawDragGhost (g, screen (cur), (float) phase (t, tPress, tPress + 0.15));
                drawCursor (g, screen (cur), 1.6f);
            }

            if (const auto since = t - tDrop; since >= 0.0 && since < 0.3)
            {
                g.setColour (juce::Colours::white.withAlpha (0.35f * (1.0f - (float) (since / 0.3))));
                g.fillAll();
            }

            drawScrim (g, (float) (phase (t, 0.0, 0.2) * (1.0 - phase (t, tFeatures - 0.3, tFeatures))));
            const auto x = 110.0f, y = 965.0f, size = 118.0f;
            drawLine (g, { "Paste a link." },            x, y, size, t, tPaste, tWhipToGrab - 0.1);
            drawLine (g, { "Hit ", "*GRAB." },           x, y, size, t, tGrab - 0.05, at (3, 1) - 0.1);
            drawLine (g, { "Get a clean ", "*WAV." },    x, y, size, t, at (3, 1), tPullBack);
            drawLine (g, { "Drag it in." },              x, y, size, t, tPress, tDrop - 0.08);
            drawLine (g, { "It's on your ", "*track." }, x, y, size, t, tDrop, at (6, 1) - 0.1);
            drawLine (g, { "In ", "*seconds." },         x, y, size, t, at (6, 1), tFeatures - 0.15);
        }

        void drawFeatures (juce::Graphics& g, double t) const
        {
            if (t < tFeatures || t >= tApp) return;

            struct Slam { const char* label; const char* word; };
            const Slam slams[] = {
                { "PLUG-IN", "AU + VST3" }, { "OR", "Standalone app" }, { "RUNS ON", "macOS" }, { "AND", "Windows" },
                { "WORKS IN", "Logic Pro" }, { "WORKS IN", "Ableton Live" }, { "WORKS IN", "FL Studio" }, { "AND", "Reaper" },
            };

            const auto i = juce::jlimit (0, 7, (int) ((t - tFeatures) / demo::spb));
            const auto since = t - (tFeatures + i * demo::spb);
            const auto p = (float) easeOutExpo (clamp01 (since / 0.22));

            Fade fade (g, 1.0f - (float) phase (t, tApp - 0.12, tApp));

            const Pt c (W * (i % 2 == 0 ? 0.35f : 0.65f), H * 0.5f);
            g.setGradientFill (juce::ColourGradient ((i % 2 == 0 ? LF::accent : LF::accent2).withAlpha (0.22f * (1.0f - 0.6f * p)), c,
                                                     juce::Colours::transparentBlack, c.translated (900.0f, 0.0f), true));
            g.fillRect (0, 0, W, H);

            {
                juce::Graphics::ScopedSaveState s (g);
                const auto scale = 1.0f + 0.3f * (1.0f - p);
                g.addTransform (juce::AffineTransform::scale (scale, scale, W * 0.5f, H * 0.52f));
                const auto f = heavy (200.0f, -0.02f);
                const auto r = Rect (0, 0, textWidth (f, slams[i].word) + 20.0f, 240.0f).withCentre ({ W * 0.5f, H * 0.53f });
                if (i % 2 == 1) g.setGradientFill (accentH (r));
                else            g.setColour (LF::text);
                g.setFont (f);
                g.drawText (slams[i].word, r, juce::Justification::centred, false);
            }

            g.setColour (LF::textDim);
            g.setFont (demi (34.0f, 0.3f));
            g.drawText (slams[i].label, Rect (0, H * 0.53f - 190.0f, W, 50.0f), juce::Justification::centred);

            for (int k = 0; k < 8; ++k)
            {
                const auto r = Rect (W * 0.5f - 4 * 28.0f + (float) k * 28.0f, H * 0.53f + 200.0f, 16.0f, 4.0f);
                g.setColour (k <= i ? LF::accent : LF::line);
                g.fillRoundedRectangle (r, 2.0f);
            }
        }

        void drawAppScene (juce::Graphics& g, double t) const
        {
            if (t < tApp - 0.05 || t >= tFree) return;
            const auto u = phase (t, tApp, tFree);
            const auto inP = (float) easeOutExpo (phase (t, tApp, tApp + 0.6));

            Fade fade (g, (1.0f - (float) phase (t, tFree - 0.12, tFree)) * (float) phase (t, tApp - 0.05, tApp + 0.1));

            {
                juce::Graphics::ScopedSaveState s (g);
                g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
                const auto z = 1.08f + 0.05f * (float) u;
                g.addTransform (juce::AffineTransform::scale (z, z, W * 0.5f, H * 0.5f));
                Fade dim (g, 0.55f);
                g.drawImage (blurredDaw, Rect (0, 0, W, H));
            }
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.fillAll();

            const auto scale = 1.75f;
            const auto content = Rect (0, 0, 440.0f * scale, 320.0f * scale).withCentre ({ 1330.0f, 560.0f + 60.0f * (1.0f - inP) });
            {
                juce::Graphics::ScopedSaveState s (g);
                g.addTransform (juce::AffineTransform::rotation (juce::degreesToRadians (lerp (-3.0f, 1.0f, u)), content.getCentreX(), content.getCentreY()));
                drawEditorWindow (g, content, cap.app, "LinkDrop", 0.8f);

                const auto pin = content.getTopLeft() + cap.pin * scale;
                drawRing (g, pin, t - at (9, 3), 70.0f);
                if (t > at (9, 3) && t < at (10, 4))
                {
                    g.setColour (LF::accent.withAlpha (0.95f));
                    g.setFont (demi (28.0f));
                    g.drawText ("Always on top", Rect (pin.x - 330.0f, pin.y - 96.0f, 300.0f, 40.0f), juce::Justification::centredRight);
                    g.drawLine (pin.x - 30.0f, pin.y - 56.0f, pin.x - 12.0f, pin.y - 24.0f, 2.5f);
                }
            }

            drawLine (g, { "Or use the ", "*app." }, 110.0f, 520.0f, 104.0f, t, tApp + 0.1, tFree - 0.2);
            if (t > tApp + 0.35)
            {
                Fade f (g, (float) phase (t, tApp + 0.35, tApp + 0.7) * (1.0f - (float) phase (t, tFree - 0.2, tFree)));
                g.setColour (LF::textDim);
                g.setFont (demi (40.0f));
                g.drawText ("Floats on top of any DAW.", Rect (114.0f, 560.0f, 800.0f, 60.0f), juce::Justification::centredLeft);
            }
        }

        void drawFree (juce::Graphics& g, double t) const
        {
            if (t < tFree || t >= tEnd) return;
            const auto second = t >= at (11, 3);
            const auto p = (float) easeOutExpo (clamp01 ((t - (second ? at (11, 3) : tFree)) / 0.25));
            Fade fade (g, 1.0f - (float) phase (t, tEnd - 0.1, tEnd));

            const auto f = heavy (230.0f, -0.02f);
            const juce::String word = second ? "Open source." : "Free.";
            const auto scale = 1.0f + 0.25f * (1.0f - p);
            juce::Graphics::ScopedSaveState s (g);
            g.addTransform (juce::AffineTransform::scale (scale, scale, W * 0.5f, H * 0.5f));
            const auto r = Rect (0, 0, textWidth (f, word) + 20.0f, 280.0f).withCentre ({ W * 0.5f, H * 0.52f });
            if (second) g.setGradientFill (accentH (r));
            else        g.setColour (LF::text);
            g.setFont (f);
            g.drawText (word, r, juce::Justification::centred, false);
        }

        void drawEndCard (juce::Graphics& g, double t) const
        {
            if (t < tEnd - 0.3) return;

            const auto land = tEnd;
            const auto fall = phase (t, land - 0.3, land);
            const auto logoH = 150.0f;
            const auto f = heavy (132.0f, 0.06f);
            const auto wLink = textWidth (f, "LINK"), wDrop = textWidth (f, "DROP");
            const auto total = logoH * 0.8f + 28.0f + wLink + wDrop;
            const auto x0 = (W - total) * 0.5f, cy = 430.0f;

            const auto logoY = lerp (-200.0f, cy - logoH * 0.5f, fall * fall);
            const auto squash = t > land ? 1.0f - 0.12f * (float) std::exp (-(t - land) / 0.08) : 1.0f;
            {
                juce::Graphics::ScopedSaveState s (g);
                g.addTransform (juce::AffineTransform::scale (1.0f / squash, squash, x0 + logoH * 0.4f, cy + logoH * 0.45f));
                drawLogo (g, Rect (x0 - logoH * 0.1f, logoY, logoH, logoH));
            }
            drawRing (g, { x0 + logoH * 0.4f, cy + logoH * 0.4f }, t - land, 420.0f);

            const juce::String word ("LINKDROP");
            auto x = x0 + logoH * 0.8f + 28.0f;
            const auto dropRect = Rect (x + wLink, 0.0f, wDrop, 10.0f);
            for (int i = 0; i < word.length(); ++i)
            {
                const auto ch = word.substring (i, i + 1);
                const auto w = textWidth (f, ch);
                const auto start = land + 0.05 + i * demo::spb * 0.25;
                if (const auto p = (float) easeOutExpo (phase (t, start, start + 0.3)); p > 0.0f)
                {
                    Fade lf (g, p);
                    const auto r = Rect (x, cy - 78.0f + 30.0f * (1.0f - p), w + 4.0f, 160.0f);
                    if (i >= 4) g.setGradientFill (accentH (dropRect));
                    else        g.setColour (LF::text);
                    g.setFont (f);
                    g.drawText (ch, r, juce::Justification::topLeft, false);
                }
                x += w;
            }

            drawLine (g, { "Free. Open source. ", "*Made for producers." }, W * 0.5f, 672.0f, 48.0f, t, at (13, 1), 1e9, true);

            if (t >= at (13, 2))
            {
                const auto p = (float) easeOutBack (phase (t, at (13, 2), at (13, 2) + 0.4));
                const auto pf = demi (40.0f);
                const juce::String link ("github.com/soorough/linkdrop");
                auto pill = Rect (0, 0, textWidth (pf, link) + 96.0f, 90.0f).withCentre ({ W * 0.5f, 790.0f });
                juce::Graphics::ScopedSaveState s (g);
                g.addTransform (juce::AffineTransform::scale (p, p, W * 0.5f, 790.0f));
                juce::Path pp;
                pp.addRoundedRectangle (pill, 45.0f);
                juce::DropShadow (LF::accent2.withAlpha (0.5f), 50, {}).drawForPath (g, pp);
                g.setGradientFill (accentH (pill));
                g.fillPath (pp);
                g.setColour (LF::background);
                g.setFont (pf);
                g.drawText (link, pill, juce::Justification::centred);
            }

            if (t >= at (13, 3))
            {
                Fade ff (g, (float) phase (t, at (13, 3), at (13, 3) + 0.4));
                g.setColour (LF::textDim);
                g.setFont (demi (26.0f));
                g.drawText ("Only grab audio you have the rights to use.  yt-dlp and ffmpeg installed separately.",
                            Rect (0, 960, W, 40), juce::Justification::centred);
            }
        }

        //======================================================================
        void render (juce::Graphics& g, double t, int frameIndex) const
        {
            drawBackground (g, t);
            drawProductScenes (g, t);
            drawProductOverlay (g, t);
            drawFeatures (g, t);
            drawAppScene (g, t);
            drawFree (g, t);
            drawEndCard (g, t);
            drawFinish (g, frameIndex);

            if (const auto f = (float) phase (t, tTotal - 0.6, tTotal); f > 0.0f)
            {
                g.setColour (juce::Colours::black.withAlpha (f));
                g.fillAll();
            }
        }

        /** How far the picture moves in one frame, in screen pixels (for motion blur). */
        float cameraSpeed (double t) const
        {
            if (t >= tFeatures) return 0.0f;
            const auto a = cameraAt (t), b = cameraAt (t + 1.0 / fps);
            Pt p (W * 0.5f, H * 0.5f), q = p;
            a.transform().inverted().transformPoint (p.x, p.y);
            q = p;
            b.transform().transformPoint (q.x, q.y);
            return q.getDistanceFrom ({ W * 0.5f, H * 0.5f }) + std::abs (a.zoom - b.zoom) * 900.0f;
        }
    };

    bool run (const juce::StringArray& args)
    {
        juce::ChildProcess p;
        if (! p.start (args, juce::ChildProcess::wantStdErr)) return false;
        const auto out = p.readAllProcessOutput();
        if (p.getExitCode() != 0) { std::cerr << out << "\n"; return false; }
        return true;
    }

    juce::Image makeBlurredDaw (const Daw& daw)
    {
        juce::Image full (juce::Image::ARGB, W, H, true, juce::SoftwareImageType());
        {
            juce::Graphics g (full);
            g.fillAll (juce::Colour (0xff06070a));
            daw.draw (g, 1.0, false);
        }
        // Downscale hard; smooth upscaling when drawn does the blur.
        return full.rescaled (W / 14, H / 14, juce::Graphics::highResamplingQuality);
    }

    std::vector<juce::Image> makeGrain()
    {
        std::vector<juce::Image> tiles;
        juce::Random r (42);
        for (int n = 0; n < 4; ++n)
        {
            juce::Image img (juce::Image::ARGB, 256, 256, true, juce::SoftwareImageType());
            juce::Image::BitmapData d (img, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < 256; ++y)
                for (int x = 0; x < 256; ++x)
                {
                    const auto v = (juce::uint8) r.nextInt (256);
                    d.setPixelColour (x, y, juce::Colour (v, v, v, (juce::uint8) 9));
                }
            tiles.push_back (img);
        }
        return tiles;
    }
}

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::cerr << "usage: LinkDropDemoVideo <output.mp4>\n";
        return 1;
    }

    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File output (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    const auto work = output.getSiblingFile (output.getFileNameWithoutExtension() + "-work");
    work.deleteRecursively();
    work.createDirectory();

    auto cap = captureEditors (juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("LinkDrop"));
    if (cap.wav == juce::File() || ! cap.wav.existsAsFile())
        return 1;

    auto audio = analyse (cap.wav);
    Renderer renderer { cap, audio, {}, {}, makeGrain() };
    renderer.blurredDaw = makeBlurredDaw (renderer.daw);

    // Soundtrack, with clicks and whooshes on the picture's cues.
    {
        demo::SoundtrackCues cues;
        cues.clicks = { tPaste, tGrab, tPress };
        cues.whooshes = { tWhipToGrab, tToProgress + 0.2, tToRow + 0.2, tPullBack + 0.2, tFeatures, tApp, tFree };
        cues.impacts = { tDrop, tEnd };
        const auto music = demo::makeSoundtrack (48000.0, cues);

        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (work.getChildFile ("soundtrack.wav"));
        auto writer = juce::WavAudioFormat().createWriterFor (stream, juce::AudioFormatWriterOptions{}
                                                                          .withSampleRate (48000.0).withNumChannels (2).withBitsPerSample (24));
        if (writer == nullptr) return 1;
        writer->writeFromAudioSampleBuffer (music, 0, music.getNumSamples());
    }

    const auto silent = work.getChildFile ("video.mp4");
    const auto cmd = juce::String ("ffmpeg -loglevel error -y -f rawvideo -pix_fmt bgra -s ") + juce::String (W) + "x" + juce::String (H)
                   + " -r " + juce::String (fps) + " -i - -c:v libx264 -preset slow -crf 19 -maxrate 9M -bufsize 18M -pix_fmt yuv420p -movflags +faststart '"
                   + silent.getFullPathName() + "'";
    auto* pipe = ::popen (cmd.toRawUTF8(), "w");
    if (pipe == nullptr) return 1;

    juce::Image frame (juce::Image::ARGB, W, H, true, juce::SoftwareImageType());
    juce::Image sub (juce::Image::ARGB, W, H, true, juce::SoftwareImageType());
    const auto frames = (int) std::ceil (tTotal * fps);
    const double stills[] = { 0.3, 1.2, 2.6, 4.6, 6.6, 7.9, 9.0, 10.5, 12.0, 13.3, 16.5, 19.6, 20.6, 22.2, 25.5 };

    for (int i = 0; i < frames; ++i)
    {
        const auto t = (double) i / fps;
        const auto speed = renderer.cameraSpeed (t);
        const auto subframes = speed > 60.0f ? 5 : speed > 25.0f ? 3 : 1;

        {
            juce::Graphics g (frame);
            renderer.render (g, t, i);
        }

        // Motion blur on fast camera moves: average a few sub-frames.
        for (int s = 1; s < subframes; ++s)
        {
            {
                juce::Graphics sg (sub);
                renderer.render (sg, t + (double) s / (subframes * fps), i);
            }
            juce::Graphics g (frame);
            g.setOpacity (1.0f / (float) (s + 1));
            g.drawImageAt (sub, 0, 0);
        }

        const juce::Image::BitmapData data (frame, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < H; ++y)
            std::fwrite (data.getLinePointer (y), 1, (size_t) W * 4, pipe);

        if (i % 90 == 0)
            std::cout << "frame " << i << "/" << frames << "\n" << std::flush;

        for (auto s : stills)
            if (i == (int) (s * fps))
            {
                juce::FileOutputStream out (work.getChildFile ("still-" + juce::String (s, 1) + ".png"));
                juce::PNGImageFormat().writeImageToStream (frame, out);
            }
    }

    if (::pclose (pipe) != 0) return 1;

    const auto ok = run ({ "ffmpeg", "-loglevel", "error", "-y",
                           "-i", silent.getFullPathName(),
                           "-i", work.getChildFile ("soundtrack.wav").getFullPathName(),
                           "-map", "0:v", "-map", "1:a", "-c:v", "copy", "-c:a", "aac", "-b:a", "256k",
                           "-t", juce::String (tTotal), "-movflags", "+faststart", output.getFullPathName() });

    std::cout << (ok ? "wrote " : "failed to write ") << output.getFullPathName() << "\n";
    return ok ? 0 : 1;
}
