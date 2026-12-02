// LinkDrop - AGPL-3.0 (see LICENSE)
#include "Core/LinkDropState.h"
#include "TestPaths.h"

using namespace linkdrop;

class LinkDropStateTests final : public juce::UnitTest
{
public:
    LinkDropStateTests() : juce::UnitTest ("Plugin state", "LinkDrop") {}

    void runTest() override
    {
        beginTest ("default destination is ~/Music/LinkDrop");
        {
            LinkDropState s;
            expectEquals (s.destination.getFileName(), juce::String ("LinkDrop"));
            expect (s.destination.getParentDirectory() == juce::File::getSpecialLocation (juce::File::userMusicDirectory));
        }

        beginTest ("round trip through XML");
        {
            LinkDropState s;
            s.destination = testFile ("/Volumes/Samples/Grabs & Things");
            s.lastUrl = "https://example.com/?a=1&b=\"2\"";
            s.addRecord ({ "https://example.com/1", testFile ("/tmp/one.wav"), juce::Time (1000) });
            s.addRecord ({ "https://example.com/2", testFile ("/tmp/two <2>.wav"), juce::Time (2000) });

            const auto xml = s.toXml();
            const auto text = xml->toString();
            const auto parsed = juce::parseXML (text);
            expect (parsed != nullptr);

            const auto back = LinkDropState::fromXml (*parsed);
            expect (back.destination == s.destination);
            expectEquals (back.lastUrl, s.lastUrl);
            expect (back.recent == s.recent);
            expectEquals (back.recent[0].url, juce::String ("https://example.com/2"));
        }

        beginTest ("newest first, re-grabbing a file moves it to the top, list is capped");
        {
            LinkDropState s;
            for (int i = 0; i < LinkDropState::maxRecent + 10; ++i)
                s.addRecord ({ "https://example.com/" + juce::String (i), testFile ("/tmp/" + juce::String (i) + ".wav"), juce::Time (i) });

            expectEquals ((int) s.recent.size(), LinkDropState::maxRecent);
            expectEquals (s.recent.front().url, juce::String ("https://example.com/34"));

            s.addRecord ({ "https://example.com/again", testFile ("/tmp/20.wav"), juce::Time (99) });
            expectEquals ((int) s.recent.size(), LinkDropState::maxRecent);
            expectEquals (s.recent.front().url, juce::String ("https://example.com/again"));

            int count = 0;
            for (const auto& r : s.recent)
                count += r.file == testFile ("/tmp/20.wav") ? 1 : 0;
            expectEquals (count, 1);
        }

        beginTest ("bad or foreign XML falls back to defaults");
        {
            const auto foreign = juce::parseXML ("<SomethingElse destination=\"/x\"/>");
            expect (LinkDropState::fromXml (*foreign).destination == LinkDropState::defaultDestination());

            const auto relative = juce::parseXML ("<LinkDropState destination=\"relative/path\">"
                                                  "<Grab url=\"https://a.com\" file=\"rel.wav\" time=\"1\"/>"
                                                  "<Grab url=\"https://b.com\" file=\"/abs/ok.wav\" time=\"2\"/>"
                                                  "</LinkDropState>");
            const auto s = LinkDropState::fromXml (*relative);
            expect (s.destination == LinkDropState::defaultDestination());
            expectEquals ((int) s.recent.size(), 1);
            expectEquals (s.recent[0].url, juce::String ("https://b.com"));
        }
    }
};

static LinkDropStateTests linkDropStateTests;
