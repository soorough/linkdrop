// LinkDrop - AGPL-3.0 (see LICENSE)
#include "Core/ProgressParser.h"

using namespace linkdrop;

class ProgressParserTests final : public juce::UnitTest
{
public:
    ProgressParserTests() : juce::UnitTest ("yt-dlp output parsing", "LinkDrop") {}

    void runTest() override
    {
        using T = OutputEvent::Type;

        beginTest ("progress with a known total");
        {
            const auto e = parseOutputLine ("LINKDROP_PROGRESS 2500 10000 NA");
            expect (e.type == T::progress);
            expectWithinAbsoluteError (e.fraction, 0.25, 1e-9);
        }

        beginTest ("progress falls back to the estimate");
        {
            const auto e = parseOutputLine ("LINKDROP_PROGRESS 500 NA 1000.5");
            expect (e.type == T::progress);
            expectWithinAbsoluteError (e.fraction, 500.0 / 1000.5, 1e-9);
        }

        beginTest ("unknown size gives an indeterminate fraction");
        {
            expectEquals (parseOutputLine ("LINKDROP_PROGRESS 500 NA NA").fraction, -1.0);
            expectEquals (parseOutputLine ("LINKDROP_PROGRESS NA NA NA").fraction, -1.0);
            expectEquals (parseOutputLine ("LINKDROP_PROGRESS 5 0 0").fraction, -1.0);
        }

        beginTest ("fraction is clamped");
        expectEquals (parseOutputLine ("LINKDROP_PROGRESS 2000 1000 NA").fraction, 1.0);

        beginTest ("final file path, including spaces, with trailing CR stripped");
        {
            const auto e = parseOutputLine ("LINKDROP_FILE /Users/me/Music/LinkDrop/My Song (Live).wav\r");
            expect (e.type == T::file);
            expectEquals (e.text, juce::String ("/Users/me/Music/LinkDrop/My Song (Live).wav"));
        }

        beginTest ("errors and warnings");
        {
            const auto err = parseOutputLine ("ERROR: [generic] Unable to download webpage: HTTP Error 404");
            expect (err.type == T::error);
            expectEquals (err.text, juce::String ("[generic] Unable to download webpage: HTTP Error 404"));

            const auto warn = parseOutputLine ("WARNING: something odd");
            expect (warn.type == T::warning);
            expectEquals (warn.text, juce::String ("something odd"));
        }

        beginTest ("other lines are passed through");
        {
            const auto e = parseOutputLine ("[youtube] abc: Downloading webpage");
            expect (e.type == T::other);
            expectEquals (e.text, juce::String ("[youtube] abc: Downloading webpage"));

            expect (parseOutputLine ("LINKDROP_PROGRESSX 1 2 3").type == T::other);
            expect (parseOutputLine ("echo LINKDROP_FILE /x").type == T::other);
        }
    }
};

static ProgressParserTests progressParserTests;
