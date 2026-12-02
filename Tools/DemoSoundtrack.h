// LinkDrop - AGPL-3.0 (see LICENSE)
//
// An original 124 BPM house groove for the demo video, synthesised from
// scratch (so it's free of any copyright). A filtered intro builds while the
// grab runs, the full groove drops on the beat the file lands on the track,
// and an outro carries the end card. UI clicks and whooshes are mixed in.

#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace demo
{

constexpr double bpm = 124.0;
constexpr double spb = 60.0 / bpm;     // seconds per beat

/** Time of a bar/beat, both 1-based: at (5, 1) is the downbeat of bar 5. */
constexpr double at (int bar, double beat = 1.0) { return ((bar - 1) * 4 + (beat - 1.0)) * spb; }

struct SoundtrackCues
{
    double dropBar = 5;             // full groove starts here
    double outroBar = 13;           // drums out
    double endBar = 15;             // silence
    std::vector<double> clicks;     // UI clicks (seconds)
    std::vector<double> whooshes;   // camera moves (seconds)
    std::vector<double> impacts;    // big hits (seconds)
};

namespace detail
{
    inline double hz (double midi) { return 440.0 * std::pow (2.0, (midi - 69.0) / 12.0); }

    inline float polyBlep (double t, double dt)
    {
        if (t < dt)        { t /= dt;             return (float) (t + t - t * t - 1.0); }
        if (t > 1.0 - dt)  { t = (t - 1.0) / dt;  return (float) (t * t + t + t + 1.0); }
        return 0.0f;
    }

    struct Saw
    {
        double phase = 0.0;
        float next (double inc)
        {
            auto v = (float) (2.0 * phase - 1.0) - polyBlep (phase, inc);
            phase += inc;
            if (phase >= 1.0) phase -= 1.0;
            return v;
        }
    };

    /** Deterministic white noise. */
    struct Noise
    {
        juce::uint32 s = 0x12345678;
        float next() { s = s * 1664525u + 1013904223u; return (float) ((double) (s >> 8) / 8388608.0 - 1.0); }
    };

    struct Bus
    {
        juce::AudioBuffer<float> buf;
        Bus (int n) : buf (2, n) { buf.clear(); }
        void addLR (int i, float l, float r) { if (i >= 0 && i < buf.getNumSamples()) { buf.addSample (0, i, l); buf.addSample (1, i, r); } }
        void add (int i, float v, float pan = 0.0f) { addLR (i, v * (1.0f - juce::jmax (0.0f, pan)), v * (1.0f + juce::jmin (0.0f, pan))); }
    };
}

inline juce::AudioBuffer<float> makeSoundtrack (double sampleRate, const SoundtrackCues& cues)
{
    using namespace detail;
    const auto sr = sampleRate;
    const auto total = (int) (at ((int) cues.endBar) * sr + sr * 1.5);
    auto S = [sr] (double seconds) { return (int) std::lround (seconds * sr); };

    Bus music (total), reverbSend (total), fx (total);
    Noise noise;

    const int dropBar = (int) cues.dropBar, outroBar = (int) cues.outroBar, endBar = (int) cues.endBar;
    const auto beats = (endBar - 1) * 4;

    // A minor: Am9 - Fmaj7 - Cmaj7 - G6, one chord per bar.
    const int bassRoots[] = { 45, 41, 48, 43 };
    const std::vector<std::vector<int>> pads { { 57, 60, 64, 67, 71 }, { 53, 57, 60, 64, 69 },
                                               { 55, 59, 60, 64, 67 }, { 55, 59, 62, 64, 69 } };

    auto barOf = [] (double beat) { return (int) (beat / 4.0) + 1; };
    auto inGroove = [&] (int bar) { return bar >= dropBar && bar < outroBar; };

    //--------------------------------------------------------------------------
    // Kick (4 on the floor). Soft in the intro, gone for the last beats before the drop.
    std::vector<double> kickTimes;
    for (int b = 0; b < beats; ++b)
    {
        const auto bar = barOf (b);
        const auto beatInBar = b % 4;
        if (bar >= outroBar) break;
        if (bar == dropBar - 1 && beatInBar >= 2) continue;   // pre-drop gap
        if (bar < 2) continue;                                // bar 1: no kick

        const auto t0 = b * spb;
        kickTimes.push_back (t0);
        const auto gain = inGroove (bar) ? 0.95f : 0.55f;

        double phase = 0.0;
        for (int i = 0; i < S (0.45); ++i)
        {
            const auto t = i / sr;
            const auto f = 46.0 + 120.0 * std::exp (-t / 0.032);
            phase += f / sr;
            auto v = (float) std::sin (juce::MathConstants<double>::twoPi * phase) * (float) std::exp (-t / 0.26);
            if (i < S (0.004)) v += noise.next() * 0.3f * (1.0f - (float) i / (float) S (0.004));
            music.add (S (t0) + i, std::tanh (v * 1.6f) * gain);
        }
    }

    // Sidechain gain from the kicks.
    std::vector<float> duck ((size_t) total, 1.0f);
    for (auto k : kickTimes)
        for (int i = 0; i < S (0.35); ++i)
            if (const auto idx = S (k) + i; idx < total)
                duck[(size_t) idx] = juce::jmin (duck[(size_t) idx], 1.0f - 0.7f * (float) std::exp (-(i / sr) / 0.11));

    //--------------------------------------------------------------------------
    // Clap on 2 and 4, a snare roll into the drop.
    auto clap = [&] (double t0, float gain)
    {
        juce::IIRFilter bp;
        bp.setCoefficients (juce::IIRCoefficients::makeBandPass (sr, 1400.0, 0.9));
        for (int i = 0; i < S (0.25); ++i)
        {
            const auto t = i / sr;
            float env = (float) std::exp (-t / 0.09);
            for (double burst : { 0.0, 0.011, 0.022 })
                if (t >= burst && t < burst + 0.008) env = juce::jmax (env, 1.0f);
            const auto v = bp.processSingleSampleRaw (noise.next()) * env * gain;
            music.add (S (t0) + i, v, 0.0f);
            reverbSend.add (S (t0) + i, v * 0.5f);
        }
    };

    for (int b = 0; b < beats; ++b)
    {
        const auto bar = barOf (b);
        if (bar >= outroBar) break;
        if ((b % 4 == 1 || b % 4 == 3) && bar >= 3 && ! (bar == dropBar - 1 && b % 4 == 3))
            clap (b * spb, inGroove (bar) ? 0.55f : 0.35f);
    }

    // Snare roll over the last two beats before the drop: 16ths, then 32nds.
    for (int i = 0; i < 4; ++i)  clap (at (dropBar - 1, 3.0 + i * 0.25), 0.18f + 0.04f * (float) i);
    for (int i = 0; i < 8; ++i)  clap (at (dropBar - 1, 4.0 + i * 0.125), 0.3f + 0.05f * (float) i);

    //--------------------------------------------------------------------------
    // Hats: closed 16ths, open hats on the off-beats in the groove.
    {
        juce::IIRFilter hp;
        hp.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, 7500.0, 0.7));

        for (int s16 = 0; s16 < beats * 4; ++s16)
        {
            const auto beat = s16 / 4.0;
            const auto bar = barOf (beat);
            if (bar < 2 || bar >= outroBar + 1) continue;

            const auto isOff = s16 % 4 == 2;
            const auto open = isOff && inGroove (bar);
            const auto len = open ? 0.16 : 0.035;
            const auto gain = (open ? 0.22f : (s16 % 2 == 0 ? 0.11f : 0.07f)) * (bar >= outroBar ? 0.5f : 1.0f);
            const auto pan = (s16 % 2 == 0) ? -0.25f : 0.25f;

            for (int i = 0; i < S (len); ++i)
                music.add (S (beat * spb) + i, hp.processSingleSampleRaw (noise.next()) * (float) std::exp (-(i / sr) / (len * 0.35)) * gain, pan);
        }
    }

    //--------------------------------------------------------------------------
    // Bass: off-beat house bass plus a sub, from bar 3 (filtered with the intro).
    {
        juce::IIRFilter lp;
        Saw saw;
        for (int e = 0; e < beats * 2; ++e)
        {
            const auto beat = e / 2.0;
            const auto bar = barOf (beat);
            if (bar < 3 || bar >= outroBar || e % 2 == 0) continue;
            if (bar == dropBar - 1 && beat >= (dropBar - 2) * 4 + 2) continue;

            const auto root = bassRoots[(bar - 1) % 4];
            const auto f = hz (root);
            const auto t0 = beat * spb;
            double sub = 0.0;

            for (int i = 0; i < S (spb * 0.48); ++i)
            {
                const auto t = i / sr;
                lp.setCoefficients (juce::IIRCoefficients::makeLowPass (sr, 180.0 + 1400.0 * std::exp (-t / 0.06), 1.2));
                const auto env = (float) (std::exp (-t / 0.22) * juce::jmin (1.0, t / 0.004));
                sub += f / sr;
                const auto v = lp.processSingleSampleRaw (saw.next (f / sr)) * 0.32f
                             + (float) std::sin (juce::MathConstants<double>::twoPi * sub) * 0.38f;
                music.add (S (t0) + i, v * env);
            }
        }
    }

    //--------------------------------------------------------------------------
    // Pads: detuned saws, one chord per bar, ducked by the kick.
    {
        for (int bar = 1; bar < endBar; ++bar)
        {
            const auto& chord = pads[(size_t) (bar - 1) % 4];
            const auto t0 = at (bar), len = 4 * spb;
            const auto barGain = bar >= outroBar ? 0.9f : 1.0f;

            for (auto note : chord)
                for (double detune : { -0.09, 0.0, 0.08 })
                {
                    Saw saw;
                    saw.phase = std::fmod (note * 0.137 + detune, 1.0);
                    const auto f = hz (note + detune);
                    const auto pan = (float) detune * 4.0f;
                    juce::IIRFilter lp;
                    lp.setCoefficients (juce::IIRCoefficients::makeLowPass (sr, 2400.0, 0.6));

                    for (int i = 0; i < S (len + 0.4); ++i)
                    {
                        const auto t = i / sr;
                        const auto env = (float) (juce::jmin (1.0, t / 0.08) * (t > len ? std::exp (-(t - len) / 0.12) : 1.0));
                        const auto idx = S (t0) + i;
                        if (idx >= total) break;
                        const auto v = lp.processSingleSampleRaw (saw.next (f / sr)) * env * 0.032f * barGain * duck[(size_t) idx];
                        music.add (idx, v, pan);
                        reverbSend.add (idx, v * 0.35f, pan);
                    }
                }
        }
    }

    //--------------------------------------------------------------------------
    // Arp: plucked 16ths on chord tones with a ping-pong delay.
    {
        const int pattern[] = { 0, 2, 4, 1, 3, 2, 4, 3 };
        juce::AudioBuffer<float> arp (2, total);
        arp.clear();

        for (int s16 = 0; s16 < (endBar - 1) * 16; ++s16)
        {
            const auto bar = s16 / 16 + 1;
            const auto& chord = pads[(size_t) (bar - 1) % 4];
            const auto note = chord[(size_t) pattern[s16 % 8]] + 12;
            const auto f = hz (note);
            const auto t0 = s16 * spb / 4.0;
            const auto gain = (s16 % 4 == 0 ? 0.11f : 0.075f);
            double ph = 0.0;

            for (int i = 0; i < S (0.22); ++i)
            {
                const auto t = i / sr;
                ph += f / sr;
                const auto tri = (float) (2.0 * std::abs (2.0 * (ph - std::floor (ph + 0.5))) - 1.0);
                const auto v = (tri * 0.6f + (float) std::sin (juce::MathConstants<double>::twoPi * ph * 2.0) * 0.4f)
                             * (float) std::exp (-t / 0.07) * gain;
                if (const auto idx = S (t0) + i; idx < total)
                {
                    arp.addSample (0, idx, v);
                    arp.addSample (1, idx, v);
                }
            }
        }

        // Dotted-eighth ping-pong delay.
        const auto d = S (spb * 0.75);
        for (int i = d; i < total; ++i)
        {
            arp.addSample (0, i, arp.getSample (1, i - d) * 0.38f);
            arp.addSample (1, i, arp.getSample (0, i - d) * 0.38f);
        }

        for (int i = 0; i < total; ++i)
        {
            music.addLR (i, arp.getSample (0, i), arp.getSample (1, i));
            reverbSend.addLR (i, arp.getSample (0, i) * 0.3f, arp.getSample (1, i) * 0.3f);
        }
    }

    //--------------------------------------------------------------------------
    // Intro filter: the whole groove opens up from bar 1 to the drop.
    {
        juce::IIRFilter l, r;
        const auto openAt = at (dropBar);
        for (int i = 0; i < total; i += 32)
        {
            const auto t = i / sr;
            const auto u = juce::jlimit (0.0, 1.0, t / openAt);
            const auto cutoff = t >= openAt ? 18000.0 : 350.0 * std::pow (16.0, u * u);
            l.setCoefficients (juce::IIRCoefficients::makeLowPass (sr, cutoff, 0.9));
            r.setCoefficients (l.getCoefficients());
            const auto n = juce::jmin (32, total - i);
            l.processSamples (music.buf.getWritePointer (0, i), n);
            r.processSamples (music.buf.getWritePointer (1, i), n);
        }
    }

    //--------------------------------------------------------------------------
    // FX: riser into the drop, impacts, UI clicks, whooshes.
    {
        juce::IIRFilter bp;
        const auto r0 = at (dropBar - 2), r1 = at (dropBar);
        for (int i = S (r0); i < S (r1); ++i)
        {
            const auto u = (i / sr - r0) / (r1 - r0);
            if (i % 64 == 0) bp.setCoefficients (juce::IIRCoefficients::makeBandPass (sr, 300.0 * std::pow (30.0, u), 2.5));
            fx.add (i, bp.processSingleSampleRaw (noise.next()) * (float) (u * u) * 0.5f);
        }

        for (auto t0 : cues.impacts)
        {
            double ph = 0.0;
            juce::IIRFilter hp;
            hp.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, 3000.0, 0.7));
            for (int i = 0; i < S (1.6); ++i)
            {
                const auto t = i / sr;
                ph += (34.0 + 30.0 * std::exp (-t / 0.15)) / sr;
                const auto boom = (float) std::sin (juce::MathConstants<double>::twoPi * ph) * (float) std::exp (-t / 0.7) * 0.6f;
                const auto crash = hp.processSingleSampleRaw (noise.next()) * (float) std::exp (-t / 0.5) * 0.22f;
                fx.addLR (S (t0) + i, boom + crash, boom + crash);
                reverbSend.add (S (t0) + i, crash * 0.8f);
            }
        }

        for (auto t0 : cues.clicks)
        {
            double ph = 0.0;
            for (int i = 0; i < S (0.03); ++i)
            {
                const auto t = i / sr;
                ph += 2600.0 / sr;
                fx.add (S (t0) + i, ((float) std::sin (juce::MathConstants<double>::twoPi * ph) * 0.18f + noise.next() * 0.08f)
                                        * (float) std::exp (-t / 0.008));
            }
        }

        for (auto t0 : cues.whooshes)
        {
            juce::IIRFilter wb;
            const auto len = 0.38;
            for (int i = 0; i < S (len); ++i)
            {
                const auto u = (i / sr) / len;
                if (i % 64 == 0) wb.setCoefficients (juce::IIRCoefficients::makeBandPass (sr, 500.0 + 3500.0 * std::sin (u * juce::MathConstants<double>::pi), 1.2));
                const auto env = (float) std::sin (u * juce::MathConstants<double>::pi);
                const auto v = wb.processSingleSampleRaw (noise.next()) * env * env * 0.35f;
                fx.addLR (S (t0 - len * 0.5) + i, v * (1.0f - (float) u), v * (float) u);
            }
        }
    }

    //--------------------------------------------------------------------------
    // Reverb on the send, then mix and master.
    {
        juce::Reverb reverb;
        juce::Reverb::Parameters p;
        p.roomSize = 0.82f; p.damping = 0.45f; p.wetLevel = 1.0f; p.dryLevel = 0.0f; p.width = 1.0f;
        reverb.setSampleRate (sr);
        reverb.setParameters (p);
        reverb.processStereo (reverbSend.buf.getWritePointer (0), reverbSend.buf.getWritePointer (1), total);
    }

    juce::AudioBuffer<float> out (2, total);
    const auto fadeStart = at (outroBar + 1), fadeEnd = at (endBar) + 0.4;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < total; ++i)
        {
            const auto t = i / sr;
            const auto fade = t < fadeStart ? 1.0f : (float) juce::jmax (0.0, 1.0 - (t - fadeStart) / (fadeEnd - fadeStart));
            const auto v = (music.buf.getSample (ch, i) + reverbSend.buf.getSample (ch, i) * 0.22f) * fade
                         + fx.buf.getSample (ch, i);
            out.setSample (ch, i, std::tanh (v * 1.1f));
        }

    if (const auto peak = out.getMagnitude (0, total); peak > 0.0f)
        out.applyGain (0.89f / peak);

    return out;
}

} // namespace demo
