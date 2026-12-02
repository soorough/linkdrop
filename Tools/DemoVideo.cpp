// LinkDrop - AGPL-3.0 (see LICENSE)
//
// Dev tool: renders the launch video (1920x1080, 30 fps) to an MP4.
//
// The LinkDrop window in the video is the real editor, captured frame by
// frame while it does a real grab of a CC0 loop from Wikimedia Commons. The
// DAW around it is a generic illustration (not any particular product), and
// the waveform and meter of the dropped track come from the grabbed file.
//
// Usage: LinkDropDemoVideo <output.mp4>     (needs yt-dlp and ffmpeg on PATH)

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <cstdio>

namespace
{
    using LF = linkdrop::LinkDropLookAndFeel;
    using Rect = juce::Rectangle<float>;
    using Pt = juce::Point<float>;

    constexpr int W = 1920, H = 1080, fps = 30;
    constexpr float editorScale = 1.5f;   // logical editor px -> video px
    constexpr float snapshotScale = 2.0f; // editor snapshots are rendered at 2x

    // A CC0 loop on Wikimedia Commons: free to use with no attribution required.
    const juce::String demoUrl = "https://commons.wikimedia.org/wiki/File:Funk_carioca_8_bar_loop.ogg";

    //==========================================================================
    // Timeline (seconds)
    constexpr double tIntro = 0.0, tSlogan = 2.3, tDaw = 4.6, tPaste = 5.6, tGrab = 7.8,
                     tDrag = 11.4, tPlay = 15.2, tFeatures = 19.6, tEnd = 24.0, tTotal = 28.5;

    double clamp01 (double x)               { return juce::jlimit (0.0, 1.0, x); }
    double phase (double t, double a, double b) { return clamp01 ((t - a) / (b - a)); }
    double easeInOut (double x)              { return x < 0.5 ? 4 * x * x * x : 1 - std::pow (-2 * x + 2, 3) / 2; }
    double easeOut (double x)                { return 1 - std::pow (1 - x, 3); }

    /** 0 -> 1 over `fade` seconds after a, 1 -> 0 over `fade` seconds before b. */
    float window (double t, double a, double b, double fade = 0.3)
    {
        return (float) (clamp01 ((t - a) / fade) * clamp01 ((b - t) / fade));
    }

    /** Draws everything in its scope at the given opacity (JUCE resets opacity on setColour). */
    struct Fade
    {
        Fade (juce::Graphics& gr, float alpha) : g (gr), active (alpha < 0.999f)
        {
            if (active)
                g.beginTransparencyLayer (juce::jlimit (0.0f, 1.0f, alpha));
        }

        ~Fade()
        {
            if (active)
                g.endTransparencyLayer();
        }

        juce::Graphics& g;
        bool active;
    };

    juce::Font font (float size, bool bold = false, float kerning = 0.0f)
    {
        return juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain).withKerningFactor (kerning);
    }

    float textWidth (const juce::Font& f, const juce::String& s)
    {
        return juce::GlyphArrangement::getStringWidth (f, s);
    }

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
        juce::DropShadow (LF::accent.withAlpha (0.45f), (int) (r.getHeight() * 0.5f), {}).drawForPath (g, drop);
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

    /** "LINK" in white and "DROP" in the gradient, starting at x. Returns the width. */
    float drawWordmark (juce::Graphics& g, float x, float centreY, float size)
    {
        const auto f = font (size, true, 0.14f);
        const auto wLink = textWidth (f, "LINK"), wDrop = textWidth (f, "DROP");
        const Rect area (x, centreY - size, wLink + wDrop + 4.0f, size * 2.0f);

        g.setFont (f);
        g.setColour (LF::text);
        g.drawText ("LINK", area, juce::Justification::centredLeft);
        g.setGradientFill (accentH (area.withTrimmedLeft (wLink).withWidth (wDrop)));
        g.drawText ("DROP", area.withTrimmedLeft (wLink), juce::Justification::centredLeft);
        return wLink + wDrop;
    }

    void drawBackground (juce::Graphics& g, double t)
    {
        g.fillAll (LF::background);

        // Two slow-moving glows.
        const auto drift = (float) std::sin (t * 0.35);
        const Pt c1 (W * (0.22f + 0.04f * drift), H * 0.25f), c2 (W * (0.8f - 0.04f * drift), H * 0.82f);
        g.setGradientFill (juce::ColourGradient (LF::accent.withAlpha (0.10f), c1, juce::Colours::transparentBlack, c1.translated (720, 0), true));
        g.fillRect (0, 0, W, H);
        g.setGradientFill (juce::ColourGradient (LF::accent2.withAlpha (0.09f), c2, juce::Colours::transparentBlack, c2.translated (760, 0), true));
        g.fillRect (0, 0, W, H);

        // Faint dot grid.
        g.setColour (juce::Colours::white.withAlpha (0.025f));
        for (int y = 30; y < H; y += 40)
            for (int x = 30; x < W; x += 40)
                g.fillRect ((float) x, (float) y, 1.5f, 1.5f);
    }

    void drawCursor (juce::Graphics& g, Pt p, bool pressed)
    {
        juce::Path arrow;
        arrow.startNewSubPath (0, 0);
        arrow.lineTo (0, 25); arrow.lineTo (6.5f, 19.5f); arrow.lineTo (11, 29);
        arrow.lineTo (15, 27); arrow.lineTo (10.5f, 18); arrow.lineTo (19, 18);
        arrow.closeSubPath();
        const auto s = pressed ? 1.25f : 1.4f;
        arrow.applyTransform (juce::AffineTransform::scale (s).translated (p));

        juce::DropShadow (juce::Colours::black.withAlpha (0.5f), 8, { 1, 3 }).drawForPath (g, arrow);
        g.setColour (juce::Colours::black);
        g.fillPath (arrow);
        g.setColour (juce::Colours::white);
        g.strokePath (arrow, juce::PathStrokeType (2.0f, juce::PathStrokeType::mitered));
    }

    void drawClickRing (juce::Graphics& g, Pt p, double since)
    {
        if (since < 0.0 || since > 0.45)
            return;

        const auto u = (float) (since / 0.45);
        const auto r = 10.0f + 34.0f * (float) easeOut (u);
        g.setColour (LF::accent.withAlpha (0.8f * (1.0f - u)));
        g.drawEllipse (p.x - r, p.y - r, r * 2, r * 2, 3.0f);
    }

    void drawCaption (juce::Graphics& g, const juce::String& number, const juce::String& text, float alpha, float rise)
    {
        if (alpha <= 0.0f)
            return;

        const auto fNum = font (26.0f, true), fText = font (34.0f, true, 0.02f);
        const auto w = (number.isEmpty() ? 0.0f : 56.0f) + textWidth (fText, text) + 64.0f;
        auto pill = Rect (0, 0, w, 72.0f).withCentre ({ W * 0.5f, 1012.0f + rise });

        Fade fade (g, alpha);
        g.setColour (LF::panel.withAlpha (0.92f));
        g.fillRoundedRectangle (pill, 36.0f);
        g.setColour (LF::line);
        g.drawRoundedRectangle (pill.reduced (0.5f), 36.0f, 1.5f);

        auto r = pill.reduced (32.0f, 0.0f);

        if (number.isNotEmpty())
        {
            auto badge = r.removeFromLeft (40.0f).withSizeKeepingCentre (40.0f, 40.0f);
            g.setGradientFill (accentH (badge));
            g.fillEllipse (badge);
            g.setColour (LF::background);
            g.setFont (fNum);
            g.drawText (number, badge, juce::Justification::centred);
            r.removeFromLeft (16.0f);
        }

        g.setColour (LF::text);
        g.setFont (fText);
        g.drawText (text, r, juce::Justification::centredLeft);
    }

    //==========================================================================
    /** Generic DAW arrangement. Track lanes are 96 px tall. */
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

        static void drawWave (juce::Graphics& g, Rect r, const std::function<float (float)>& level)
        {
            const auto mid = r.getCentreY();
            for (float x = r.getX() + 1.0f; x < r.getRight() - 1.0f; x += 3.0f)
            {
                const auto h = juce::jmax (1.0f, level ((x - r.getX()) / r.getWidth()) * r.getHeight() * 0.48f);
                g.fillRect (x, mid - h, 2.0f, h * 2.0f);
            }
        }

        static void drawRegion (juce::Graphics& g, Rect r, juce::Colour c, const juce::String& name,
                                const std::function<float (float)>& level)
        {
            g.setColour (c.withAlpha (0.28f));
            g.fillRoundedRectangle (r, 5.0f);
            g.setColour (c.withAlpha (0.9f));
            g.drawRoundedRectangle (r.reduced (0.75f), 5.0f, 1.5f);
            g.fillRoundedRectangle (r.withHeight (20.0f), 5.0f);
            g.setColour (LF::background);
            g.setFont (font (13.0f, true));
            g.drawText (name, r.withHeight (20.0f).reduced (8.0f, 0.0f), juce::Justification::centredLeft, true);
            g.setColour (c.brighter (0.4f).withAlpha (0.9f));
            drawWave (g, r.withTrimmedTop (22.0f).reduced (2.0f, 4.0f), level);
        }

        void drawHeader (juce::Graphics& g, Rect lane, const juce::String& name, juce::Colour c, float meter) const
        {
            auto h = lane.withWidth (headerW).reduced (0.0f, 0.5f);
            g.setColour (LF::panel);
            g.fillRect (h);
            g.setColour (c);
            g.fillRect (h.removeFromLeft (5.0f));
            h.removeFromLeft (14.0f);

            // M / S buttons
            auto buttons = h.removeFromRight (78.0f).withSizeKeepingCentre (64.0f, 26.0f);
            for (auto label : { "M", "S" })
            {
                auto b = buttons.removeFromLeft (28.0f);
                buttons.removeFromLeft (8.0f);
                g.setColour (LF::panelHi);
                g.fillRoundedRectangle (b, 5.0f);
                g.setColour (LF::textDim);
                g.setFont (font (13.0f, true));
                g.drawText (label, b, juce::Justification::centred);
            }

            // Level meter
            auto m = h.removeFromRight (10.0f).reduced (0.0f, 18.0f);
            g.setColour (LF::background);
            g.fillRoundedRectangle (m, 2.0f);
            if (meter > 0.0f)
            {
                auto lit = m.withTrimmedTop (m.getHeight() * (1.0f - juce::jlimit (0.0f, 1.0f, meter)));
                g.setGradientFill (juce::ColourGradient::vertical (LF::accent2, m.getY(), LF::ok, m.getBottom()));
                g.fillRoundedRectangle (lit, 2.0f);
            }

            g.setColour (LF::text);
            g.setFont (font (17.0f, true));
            g.drawText (name, h.withTrimmedRight (10.0f), juce::Justification::centredLeft, true);
        }

        void draw (juce::Graphics& g, double playBar, bool playing) const
        {
            // Window
            juce::Path frame;
            frame.addRoundedRectangle (bounds, 14.0f);
            juce::DropShadow (juce::Colours::black.withAlpha (0.6f), 50, { 0, 20 }).drawForPath (g, frame);
            g.setColour (juce::Colour (0xff0e1016));
            g.fillPath (frame);

            juce::Graphics::ScopedSaveState clip (g);
            g.reduceClipRegion (frame);

            // Transport bar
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

            // Play / stop / record glyphs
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
            g.drawText (juce::String (bar + 1) + " . " + juce::String (beat + 1) + " . 1", c.removeFromLeft (150.0f),
                        juce::Justification::centred);
            g.setColour (LF::textDim);
            g.setFont (font (16.0f, true));
            g.drawText ("120 BPM", c, juce::Justification::centredRight);

            // Ruler
            auto ruler = Rect (bounds.getX(), bounds.getY() + transportH, bounds.getWidth(), rulerH);
            g.setColour (LF::panel.darker (0.2f));
            g.fillRect (ruler);
            g.setFont (font (13.0f, true));
            for (int b = 0; b < barsVisible; ++b)
            {
                const auto x = xForBar ((float) b);
                g.setColour (LF::textDim);
                g.drawText (juce::String (b + 1), Rect (x + 6.0f, ruler.getY(), 40.0f, rulerH), juce::Justification::centredLeft);
                g.setColour (LF::line);
                g.fillRect (x, ruler.getY() + 8.0f, 1.0f, rulerH - 8.0f);
            }

            // Lanes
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
                    drawRegion (g, Rect (xForBar (a) + 1.0f, l.getY() + 6.0f, (b - a) * pxPerBar() - 2.0f, laneH - 12.0f),
                                tr.colour, tr.name, [seed] (float u)
                                {
                                    juce::Random r ((juce::int64) seed + (juce::int64) (u * 600.0f));
                                    const auto beatPulse = std::pow (1.0f - std::fmod (u * 16.0f, 1.0f), 2.5f);
                                    return 0.15f + 0.45f * beatPulse + 0.3f * r.nextFloat();
                                });
                }

                g.setColour (LF::line.withAlpha (0.6f));
                g.fillRect (l.getX(), l.getBottom() - 0.5f, l.getWidth(), 1.0f);
            }

            // Bar grid over the empty area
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
        juce::Image idle, pasted, done, selected;
        std::vector<juce::Image> grab;
        Pt pasteButton, grabButton, firstRow; // centres, editor coordinates
        juce::File wav;
    };

    template <typename Pred>
    juce::Component* findChild (juce::Component& root, Pred&& pred)
    {
        for (auto* c : root.getChildren())
        {
            if (pred (*c))
                return c;

            if (auto* found = findChild (*c, pred))
                return found;
        }

        return nullptr;
    }

    juce::Image snapshot (juce::Component& c)
    {
        return c.createComponentSnapshot (c.getLocalBounds(), true, snapshotScale);
    }

    Capture captureEditor (const juce::File& destination)
    {
        Capture cap;

        LinkDropProcessor processor;
        linkdrop::LinkDropState state;
        state.destination = destination;
        juce::MemoryBlock block;
        juce::AudioProcessor::copyXmlToBinary (*state.toXml(), block);
        processor.setStateInformation (block.getData(), (int) block.getSize());

        std::unique_ptr<LinkDropEditor> editor (dynamic_cast<LinkDropEditor*> (processor.createEditorAndMakeActive()));
        auto* urlBox = dynamic_cast<juce::TextEditor*> (findChild (*editor, [] (juce::Component& c) { return dynamic_cast<juce::TextEditor*> (&c) != nullptr; }));
        auto* paste = findChild (*editor, [] (juce::Component& c)
        {
            auto* b = dynamic_cast<juce::Button*> (&c);
            return b != nullptr && b->getTooltip().startsWith ("Paste link");
        });
        auto* grab = findChild (*editor, [] (juce::Component& c) { return c.getName() == "Grab"; });
        jassert (urlBox != nullptr && paste != nullptr && grab != nullptr);

        cap.pasteButton = editor->getLocalArea (paste->getParentComponent(), paste->getBounds()).getCentre().toFloat();
        cap.grabButton = editor->getLocalArea (grab->getParentComponent(), grab->getBounds()).getCentre().toFloat();

        editor->showMessage ({}, false);
        cap.idle = snapshot (*editor);

        urlBox->setText (demoUrl, false);
        urlBox->setCaretPosition (0);
        editor->showMessage ("Link pasted. Hit GRAB.", false);
        cap.pasted = snapshot (*editor);

        // A real grab, captured at 30 fps.
        if (const auto err = processor.startGrab (demoUrl); err.isNotEmpty())
        {
            std::cerr << "grab failed to start: " << err << "\n";
            return cap;
        }

        auto tail = 0;
        const auto deadline = juce::Time::getMillisecondCounter() + 60000;

        while (tail < 6 && juce::Time::getMillisecondCounter() < deadline)
        {
            editor->showMessage ({}, false);
            cap.grab.push_back (snapshot (*editor));

            if (! processor.getJobStatus().busy)
                ++tail;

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
            cap.firstRow = editor->getLocalArea (list, list->getRowPosition (0, true)).getCentre().toFloat().translated (-80.0f, 0.0f);
            list->selectRow (0);
            cap.selected = snapshot (*editor);
        }

        std::cout << "captured " << cap.grab.size() << " grab frames, file " << cap.wav.getFileName() << "\n";
        return cap;
    }

    //==========================================================================
    struct Audio
    {
        std::vector<float> peaks;   // waveform for the region
        std::vector<float> rms;     // per video frame, for the meter
        double seconds = 0.0;
    };

    Audio analyse (const juce::File& wav)
    {
        Audio a;
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (wav));

        if (reader == nullptr)
            return a;

        juce::AudioBuffer<float> buf ((int) reader->numChannels, (int) reader->lengthInSamples);
        reader->read (&buf, 0, buf.getNumSamples(), 0, true, true);
        a.seconds = (double) buf.getNumSamples() / reader->sampleRate;

        constexpr int columns = 400;
        for (int c = 0; c < columns; ++c)
        {
            const auto s0 = buf.getNumSamples() * c / columns, n = buf.getNumSamples() / columns;
            float peak = 0.0f;
            for (int ch = 0; ch < buf.getNumChannels(); ++ch)
                peak = juce::jmax (peak, buf.getMagnitude (ch, s0, n));
            a.peaks.push_back (peak);
        }

        // Normalise so the region reads well at any loudness.
        if (const auto top = *std::max_element (a.peaks.begin(), a.peaks.end()); top > 0.0f)
            for (auto& p : a.peaks)
                p /= top;

        const auto perFrame = (int) (reader->sampleRate / fps);
        for (int s = 0; s + perFrame <= buf.getNumSamples(); s += perFrame)
            a.rms.push_back (buf.getRMSLevel (0, s, perFrame));

        return a;
    }

    //==========================================================================
    struct Renderer
    {
        Capture& cap;
        Audio& audio;
        Daw daw;

        Rect windowContent() const { return { 1150.0f, 236.0f, 440.0f * editorScale, 320.0f * editorScale }; }
        Pt toVideo (Pt editorPoint) const { return windowContent().getTopLeft() + editorPoint * editorScale; }

        // Where the drop lands: the empty area just below the last track, at bar 2.
        int newLane() const     { return (int) daw.tracks.size(); }
        float regionBar() const { return 1.0f; }
        Pt dropPoint() const    { return { daw.xForBar (regionBar()) + 40.0f, daw.lane (newLane()).getCentreY() }; }
        float regionBars() const { return (float) (audio.seconds * 120.0 / 60.0 / 4.0); }

        const juce::Image& editorFrame (double t) const
        {
            if (t < tPaste + 1.0) return cap.idle;
            if (t < tGrab + 0.7)  return cap.pasted;

            const auto grabStart = tGrab + 0.7, grabLen = 2.2;
            if (t < grabStart + grabLen && ! cap.grab.empty())
            {
                const auto i = (size_t) juce::jlimit (0, (int) cap.grab.size() - 1,
                                                      (int) (phase (t, grabStart, grabStart + grabLen) * (double) cap.grab.size()));
                return cap.grab[i];
            }

            if (t >= tDrag + 0.75 && t < tPlay + 1.0)
                return cap.selected;

            return cap.done;
        }

        void drawLinkDropWindow (juce::Graphics& g, double t, float alpha) const
        {
            const auto content = windowContent();
            const auto frame = content.withTop (content.getY() - 36.0f).expanded (1.0f);

            Fade fade (g, alpha);
            juce::Graphics::ScopedSaveState s (g);

            juce::Path p;
            p.addRoundedRectangle (frame, 12.0f);
            juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 60, { 0, 24 }).drawForPath (g, p);
            juce::DropShadow (LF::accent.withAlpha (0.12f), 80, {}).drawForPath (g, p);

            g.setColour (juce::Colour (0xff15171f));
            g.fillPath (p);

            auto title = frame.withHeight (36.0f);
            auto dots = title.withWidth (80.0f).translated (14.0f, 0.0f);
            for (auto c : { 0xffff5f57, 0xfffebc2e, 0xff28c840 })
            {
                g.setColour (juce::Colour ((juce::uint32) c).withAlpha (0.85f));
                g.fillEllipse (dots.removeFromLeft (20.0f).withSizeKeepingCentre (12.0f, 12.0f));
            }
            g.setColour (LF::textDim);
            g.setFont (font (15.0f, true));
            g.drawText ("LinkDrop", title, juce::Justification::centred);

            g.reduceClipRegion (p);
            g.drawImage (editorFrame (t), content, juce::RectanglePlacement::stretchToFit);
            g.setColour (LF::line);
            g.drawRoundedRectangle (frame.reduced (0.5f), 12.0f, 1.0f);
        }

        void drawDragGhost (juce::Graphics& g, Pt at, float alpha) const
        {
            const auto name = cap.wav.getFileNameWithoutExtension();
            const auto f = font (17.0f, true);
            auto card = Rect (at.x + 14.0f, at.y + 14.0f, 74.0f + textWidth (f, name), 52.0f);

            Fade fade (g, alpha);
            juce::Path p;
            p.addRoundedRectangle (card, 10.0f);
            juce::DropShadow (LF::accent2.withAlpha (0.45f), 30, {}).drawForPath (g, p);
            g.setColour (LF::panelHi.withAlpha (0.95f));
            g.fillPath (p);
            g.setGradientFill (accentH (card));
            g.strokePath (p, juce::PathStrokeType (1.5f));

            auto badge = card.reduced (8.0f).removeFromLeft (36.0f);
            g.setColour (LF::background);
            g.fillRoundedRectangle (badge, 6.0f);
            g.setGradientFill (juce::ColourGradient::vertical (LF::accent, badge.getY(), LF::accent2, badge.getBottom()));
            constexpr float hs[] = { 0.35f, 0.75f, 0.5f, 1.0f, 0.6f, 0.3f };
            for (int i = 0; i < 6; ++i)
            {
                const auto x = badge.getX() + 7.0f + (float) i * 4.4f, h = 20.0f * hs[i];
                g.fillRoundedRectangle (x, badge.getCentreY() - h * 0.5f, 2.2f, h, 1.0f);
            }

            g.setColour (LF::text);
            g.setFont (f);
            g.drawText (name, card.withTrimmedLeft (56.0f), juce::Justification::centredLeft);
        }

        void drawNewTrack (juce::Graphics& g, double t, double playBar, bool playing) const
        {
            const auto appear = (float) easeOut (phase (t, tDrag + 2.75, tDrag + 3.25));
            if (appear <= 0.0f)
                return;

            const auto lane = daw.lane (newLane());
            const auto name = cap.wav.getFileNameWithoutExtension();

            Fade fade (g, appear);

            // Brief highlight of the whole lane as it's created.
            const auto flash = 1.0f - (float) phase (t, tDrag + 2.75, tDrag + 3.8);
            g.setColour (LF::accent.withAlpha (0.12f * flash));
            g.fillRect (lane);

            const auto frameIndex = (int) ((playBar - regionBar()) / regionBars() * audio.seconds * fps);
            const auto meter = playing && frameIndex >= 0 && frameIndex < (int) audio.rms.size()
                                   ? juce::jmin (1.0f, audio.rms[(size_t) frameIndex] * 3.2f) : 0.0f;
            daw.drawHeader (g, lane, name, LF::accent, meter);

            const auto regionW = regionBars() * daw.pxPerBar() * (float) appear;
            const Rect region (daw.xForBar (regionBar()) + 1.0f, lane.getY() + 6.0f, regionW - 2.0f, Daw::laneH - 12.0f);

            // Region in the LinkDrop gradient, waveform from the real file.
            {
                juce::Graphics::ScopedSaveState rs (g);
                g.setColour (LF::accent.withAlpha (0.18f));
                g.fillRoundedRectangle (region, 5.0f);
                g.setGradientFill (accentH (region));
                g.drawRoundedRectangle (region.reduced (0.75f), 5.0f, 1.5f);
                g.fillRoundedRectangle (region.withHeight (20.0f), 5.0f);
                g.setColour (LF::background);
                g.setFont (font (13.0f, true));
                g.drawText (name, region.withHeight (20.0f).reduced (8.0f, 0.0f), juce::Justification::centredLeft, true);

                const auto& peaks = audio.peaks;
                const auto full = regionBars() * daw.pxPerBar();
                g.setColour (LF::accent.brighter (0.3f));
                Daw::drawWave (g, region.withWidth (full).withTrimmedTop (22.0f).reduced (2.0f, 4.0f), [&peaks] (float u)
                {
                    return peaks.empty() ? 0.0f : 0.08f + 0.92f * peaks[(size_t) juce::jlimit (0, (int) peaks.size() - 1, (int) (u * (float) peaks.size()))];
                });
            }
        }

        void drawPlayhead (juce::Graphics& g, double playBar, float alpha) const
        {
            if (alpha <= 0.0f)
                return;

            const auto x = daw.xForBar ((float) playBar);
            const auto top = daw.bounds.getY() + Daw::transportH;
            g.setColour (juce::Colours::white.withAlpha (0.9f * alpha));
            g.fillRect (x - 1.0f, top, 2.0f, daw.bounds.getBottom() - top);
            juce::Path head;
            head.addTriangle (x - 8.0f, top, x + 8.0f, top, x, top + 12.0f);
            g.fillPath (head);
        }

        //======================================================================
        void drawIntro (juce::Graphics& g, double t) const
        {
            if (const auto a = window (t, tIntro, tSlogan, 0.35); a > 0.0f)
            {
                Fade fade (g, a);
                const auto rise = 30.0f * (1.0f - (float) easeOut (phase (t, 0.0, 0.6)));
                g.setColour (LF::text);
                g.setFont (font (120.0f, true, 0.01f));
                g.drawText ("Hey producers.", Rect (0, H * 0.5f - 150.0f + rise, W, 140.0f), juce::Justification::centred);

                const auto a2 = (float) phase (t, 0.7, 1.2);
                if (a2 > 0.0f)
                {
                    Fade fade2 (g, a2);
                    const auto line = Rect (0, H * 0.5f + 10.0f + 20.0f * (1.0f - a2), W, 80.0f);
                    const auto f = font (60.0f, true);
                    const juce::String s ("We built you something.");
                    g.setGradientFill (accentH (line.withSizeKeepingCentre (textWidth (f, s), 80.0f)));
                    g.setFont (f);
                    g.drawText (s, line, juce::Justification::centred);
                }
            }

            if (const auto a = window (t, tSlogan, tDaw, 0.3); a > 0.0f)
            {
                Fade fade (g, a);
                const juce::StringArray words { "Paste.", "Grab.", "Drag.", "Done." };
                const auto f = font (110.0f, true, 0.01f);
                float total = 0.0f;
                for (auto& w : words) total += textWidth (f, w) + 44.0f;
                auto x = (W - total + 44.0f) * 0.5f;

                for (int i = 0; i < words.size(); ++i)
                {
                    const auto p = (float) easeOut (phase (t, tSlogan + 0.15 + 0.38 * i, tSlogan + 0.5 + 0.38 * i));
                    const auto w = textWidth (f, words[i]);
                    const auto r = Rect (x, H * 0.5f - 70.0f + 40.0f * (1.0f - p), w + 10.0f, 140.0f);
                    x += w + 44.0f;

                    if (p <= 0.0f)
                        continue;

                    Fade wordFade (g, p);
                    if (i == 3) g.setGradientFill (accentH (r));
                    else        g.setColour (LF::text);
                    g.setFont (f);
                    g.drawText (words[i], r, juce::Justification::centredLeft);
                }
            }
        }

        void drawFeatures (juce::Graphics& g, double t) const
        {
            const auto a = window (t, tFeatures, tEnd, 0.35);
            if (a <= 0.0f)
                return;

            struct Tile { const char* title; const char* sub; };
            const Tile tiles[] = {
                { "AU + VST3 plug-in", "Sits on any track. Zero-latency passthrough." },
                { "One-window app", "No plug-in slot needed. Floats over any DAW." },
                { "Mac + Windows", "Logic, Ableton, FL Studio, Reaper and more." },
                { "Free + open source", "AGPL-3.0. Built on yt-dlp and ffmpeg." },
            };

            Fade fade (g, a);
            g.setColour (LF::text);
            g.setFont (font (64.0f, true));
            g.drawText ("Made for your workflow", Rect (0, 190, W, 90), juce::Justification::centred);

            const auto tileW = 700.0f, tileH = 190.0f, gap = 40.0f;
            const auto x0 = (W - 2 * tileW - gap) * 0.5f, y0 = 330.0f;

            for (int i = 0; i < 4; ++i)
            {
                const auto p = (float) easeOut (phase (t, tFeatures + 0.2 + 0.18 * i, tFeatures + 0.7 + 0.18 * i));
                if (p <= 0.0f)
                    continue;

                auto r = Rect (x0 + (float) (i % 2) * (tileW + gap), y0 + (float) (i / 2) * (tileH + gap) + 30.0f * (1.0f - p), tileW, tileH);

                Fade tileFade (g, p);
                g.setColour (LF::panel);
                g.fillRoundedRectangle (r, 20.0f);
                g.setColour (LF::line);
                g.drawRoundedRectangle (r.reduced (0.75f), 20.0f, 1.5f);
                g.setGradientFill (accentH (r));
                g.fillRoundedRectangle (r.withHeight (4.0f).reduced (24.0f, 0.0f), 2.0f);

                auto inner = r.reduced (44.0f, 40.0f);
                g.setColour (LF::text);
                g.setFont (font (46.0f, true));
                g.drawText (tiles[i].title, inner.removeFromTop (70.0f), juce::Justification::centredLeft);
                g.setColour (LF::textDim);
                g.setFont (font (28.0f));
                g.drawFittedText (tiles[i].sub, inner.toNearestInt(), juce::Justification::topLeft, 2, 1.0f);
            }
        }

        void drawEndCard (juce::Graphics& g, double t) const
        {
            const auto a = (float) phase (t, tEnd, tEnd + 0.4);
            if (a <= 0.0f)
                return;

            Fade fade (g, a);
            const auto p = (float) easeOut (phase (t, tEnd, tEnd + 0.8));
            const auto f = font (110.0f, true, 0.14f);
            const auto wordW = textWidth (f, "LINK") + textWidth (f, "DROP");
            const auto logoH = 130.0f;
            const auto totalW = logoH * 0.75f + 30.0f + wordW;
            const auto x = (W - totalW) * 0.5f, cy = 400.0f + 20.0f * (1.0f - p);

            drawLogo (g, Rect (x - logoH * 0.12f, cy - logoH * 0.5f, logoH, logoH));
            drawWordmark (g, x + logoH * 0.75f + 30.0f, cy, 110.0f);

            g.setColour (LF::text);
            g.setFont (font (44.0f, true));
            g.drawText ("Free. Open source. Made for producers.", Rect (0, 520, W, 70), juce::Justification::centred);

            // GitHub pill
            const auto pf = font (40.0f, true);
            const juce::String link ("github.com/soorough/linkdrop");
            auto pill = Rect (0, 0, textWidth (pf, link) + 90.0f, 92.0f).withCentre ({ W * 0.5f, 680.0f });
            juce::Path pp;
            pp.addRoundedRectangle (pill, 46.0f);
            juce::DropShadow (LF::accent2.withAlpha (0.4f), 40, {}).drawForPath (g, pp);
            g.setGradientFill (accentH (pill));
            g.fillPath (pp);
            g.setColour (LF::background);
            g.setFont (pf);
            g.drawText (link, pill, juce::Justification::centred);

            g.setColour (LF::textDim);
            g.setFont (font (26.0f));
            g.drawText ("Only grab audio you have the rights to use.  yt-dlp and ffmpeg installed separately.",
                        Rect (0, 940, W, 40), juce::Justification::centred);
        }

        //======================================================================
        void render (juce::Graphics& g, double t) const
        {
            drawBackground (g, t);
            drawIntro (g, t);

            // The demo section: DAW + LinkDrop, tDaw .. tFeatures
            if (const auto demoAlpha = window (t, tDaw, tFeatures, 0.4); demoAlpha > 0.0f)
            {
                Fade fade (g, demoAlpha);
                juce::Graphics::ScopedSaveState s (g);
                const auto zoomIn = (float) easeOut (phase (t, tDaw, tDaw + 0.8));
                const auto scale = 0.94f + 0.06f * zoomIn;
                g.addTransform (juce::AffineTransform::scale (scale, scale, W * 0.5f, H * 0.5f));

                const auto playing = t >= tPlay + 0.2;
                const auto playBar = playing ? regionBar() + (t - tPlay - 0.2) * 0.5 : (double) regionBar();

                // Brand in the corner
                drawLogo (g, Rect (90, 34, 44, 44));
                drawWordmark (g, 146.0f, 56.0f, 26.0f);

                daw.draw (g, playBar, playing);
                drawNewTrack (g, t, playBar, playing);
                drawPlayhead (g, playBar, playing ? 1.0f : (t > tDrag + 3.2 ? 0.6f : 0.0f));

                // The LinkDrop window slides in, and steps aside a little for playback.
                const auto slide = (float) easeOut (phase (t, tDaw + 0.3, tDaw + 1.0));
                const auto aside = (float) easeInOut (phase (t, tPlay + 0.1, tPlay + 0.8));
                {
                    juce::Graphics::ScopedSaveState ws (g);
                    g.addTransform (juce::AffineTransform::translation (60.0f * (1.0f - slide) + 50.0f * aside, 30.0f * aside));
                    drawLinkDropWindow (g, t, slide);
                }

                drawCursorTrack (g, t);
            }

            // Captions
            struct Cap { double a, b; const char* n; const char* text; };
            const Cap caps[] = {
                { tPaste, tGrab, "1", "Paste a link" },
                { tGrab, tDrag, "2", "Hit GRAB" },
                { tDrag, tPlay, "3", "Drag it onto your track" },
                { tPlay, tFeatures - 0.2, "", "Done. It's in your session." },
            };
            for (const auto& c : caps)
            {
                const auto a = window (t, c.a, c.b, 0.25);
                drawCaption (g, c.n, c.text, a, 16.0f * (1.0f - (float) easeOut (phase (t, c.a, c.a + 0.3))));
            }

            drawFeatures (g, t);
            drawEndCard (g, t);
        }

        /** Cursor choreography: paste, grab, drag. */
        void drawCursorTrack (juce::Graphics& g, double t) const
        {
            if (t < tPaste - 0.2 || t > tPlay + 0.6)
                return;

            const auto start = toVideo (cap.pasteButton).translated (220.0f, 260.0f);
            const auto paste = toVideo (cap.pasteButton);
            const auto grab = toVideo (cap.grabButton);
            const auto row = toVideo (cap.firstRow);
            const auto drop = dropPoint();

            Pt p = start;
            bool pressed = false;
            double clickAt = -1.0;
            Pt clickPos;

            auto move = [] (Pt a, Pt b, double u) { return a + (b - a) * (float) easeInOut (clamp01 (u)); };

            if (t < tPaste + 0.9)       { p = move (start, paste, phase (t, tPaste, tPaste + 0.75)); }
            else if (t < tGrab)         { p = paste; }
            else if (t < tGrab + 0.7)   { p = move (paste, grab, phase (t, tGrab, tGrab + 0.6)); }
            else if (t < tDrag)         { p = grab; }
            else if (t < tDrag + 0.7)   { p = move (grab, row, phase (t, tDrag, tDrag + 0.6)); }
            else if (t < tDrag + 2.75)
            {
                // Drag along a gentle arc into the empty area under the tracks.
                const auto u = easeInOut (phase (t, tDrag + 0.85, tDrag + 2.7));
                const auto lift = (float) std::sin (u * juce::MathConstants<double>::pi) * -120.0f;
                p = row + (drop - row) * (float) u + Pt (0.0f, lift);
                pressed = t >= tDrag + 0.75;
            }
            else
            {
                p = drop;
            }

            const std::array<std::pair<double, Pt>, 4> clicks { { { tPaste + 0.8, paste }, { tGrab + 0.65, grab },
                                                                  { tDrag + 0.75, row }, { tDrag + 2.75, drop } } };
            for (const auto& [at, where] : clicks)
                if (t >= at && t < at + 0.5) { clickAt = at; clickPos = where; }

            if (clickAt >= 0.0)
                drawClickRing (g, clickPos, t - clickAt);

            if (pressed)
                drawDragGhost (g, p, (float) phase (t, tDrag + 0.75, tDrag + 1.0));

            drawCursor (g, p, pressed);
        }
    };

    bool runFfmpeg (const juce::StringArray& args)
    {
        juce::ChildProcess p;
        if (! p.start (args, juce::ChildProcess::wantStdErr))
            return false;

        const auto out = p.readAllProcessOutput();
        if (p.getExitCode() != 0)
        {
            std::cerr << out << "\n";
            return false;
        }

        return true;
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

    auto cap = captureEditor (juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("LinkDrop"));
    if (cap.wav == juce::File() || ! cap.wav.existsAsFile())
        return 1;

    auto audio = analyse (cap.wav);
    Renderer renderer { cap, audio, {} };

    // Encode the picture: raw BGRA frames piped into ffmpeg.
    const auto silent = work.getChildFile ("video.mp4");
    const auto cmd = juce::String ("ffmpeg -loglevel error -y -f rawvideo -pix_fmt bgra -s ") + juce::String (W) + "x" + juce::String (H)
                   + " -r " + juce::String (fps) + " -i - -c:v libx264 -preset slow -crf 17 -pix_fmt yuv420p -movflags +faststart '"
                   + silent.getFullPathName() + "'";
    auto* pipe = ::popen (cmd.toRawUTF8(), "w");
    if (pipe == nullptr)
        return 1;

    juce::Image frame (juce::Image::ARGB, W, H, true, juce::SoftwareImageType());
    const auto frames = (int) (tTotal * fps);

    for (int i = 0; i < frames; ++i)
    {
        {
            juce::Graphics g (frame);
            renderer.render (g, (double) i / fps);
        }

        const juce::Image::BitmapData data (frame, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < H; ++y)
            std::fwrite (data.getLinePointer (y), 1, (size_t) W * 4, pipe);

        if (i % 60 == 0)
            std::cout << "frame " << i << "/" << frames << "\n" << std::flush;

        if (i == (int) ((tGrab + 2.0) * fps) || i == (int) ((tDrag + 1.8) * fps) || i == (int) ((tPlay + 2.0) * fps)
            || i == (int) (1.5 * fps) || i == (int) (3.8 * fps) || i == (int) ((tFeatures + 2.0) * fps) || i == (int) ((tEnd + 2.0) * fps))
        {
            juce::FileOutputStream out (work.getChildFile ("still-" + juce::String (i).paddedLeft ('0', 4) + ".png"));
            juce::PNGImageFormat().writeImageToStream (frame, out);
        }
    }

    if (::pclose (pipe) != 0)
        return 1;

    // Soundtrack: silence, then the grabbed loop from the moment playback starts,
    // looping under the features and end card, fading out at the end.
    const auto delayMs = juce::String ((int) ((tPlay + 0.2) * 1000.0));
    const auto ok = runFfmpeg ({ "ffmpeg", "-loglevel", "error", "-y",
                                 "-i", silent.getFullPathName(),
                                 "-stream_loop", "-1", "-i", cap.wav.getFullPathName(),
                                 "-filter_complex",
                                 "[1:a]atrim=duration=" + juce::String (tTotal) + ",adelay=" + delayMs + "|" + delayMs
                                     + ",volume=0.9,afade=t=in:st=" + juce::String (tPlay + 0.2) + ":d=0.05"
                                     + ",afade=t=out:st=" + juce::String (tTotal - 2.0) + ":d=2[a]",
                                 "-map", "0:v", "-map", "[a]", "-c:v", "copy", "-c:a", "aac", "-b:a", "192k",
                                 "-t", juce::String (tTotal), "-movflags", "+faststart", output.getFullPathName() });

    std::cout << (ok ? "wrote " : "failed to write ") << output.getFullPathName() << "\n";
    return ok ? 0 : 1;
}
