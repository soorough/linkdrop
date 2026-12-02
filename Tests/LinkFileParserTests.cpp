// LinkDrop - AGPL-3.0 (see LICENSE)
#include "Core/LinkFileParser.h"

using namespace linkdrop;

class LinkFileParserTests final : public juce::UnitTest
{
public:
    LinkFileParserTests() : juce::UnitTest ("Dropped links", "LinkDrop") {}

    void runTest() override
    {
        beginTest ("text drops");
        expectEquals (extractLinkFromText ("https://example.com/a"), juce::String ("https://example.com/a"));
        expectEquals (extractLinkFromText ("\n  https://example.com/a  \nTitle of page\n"), juce::String ("https://example.com/a"));
        expectEquals (extractLinkFromText ("[InternetShortcut]\r\nURL=https://example.com/b\r\n"), juce::String ("https://example.com/b"));
        expectEquals (extractLinkFromText ("   \n\n"), juce::String());

        const auto dir = juce::File::createTempFile ("linkdrop-links");
        dir.createDirectory();

        beginTest (".webloc (XML plist)");
        {
            const auto f = dir.getChildFile ("Song.webloc");
            f.replaceWithText (R"(<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>URL</key><string>https://example.com/watch?v=1&amp;t=2</string></dict></plist>)");
            expectEquals (extractLinkFromFile (f), juce::String ("https://example.com/watch?v=1&t=2"));
        }

       #if JUCE_MAC
        beginTest (".webloc (binary plist via plutil)");
        {
            const auto f = dir.getChildFile ("Binary.webloc");
            f.replaceWithText (R"(<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict><key>URL</key><string>https://example.com/binary</string></dict></plist>)");
            juce::ChildProcess p;
            expect (p.start (juce::StringArray { "/usr/bin/plutil", "-convert", "binary1", f.getFullPathName() }));
            p.waitForProcessToFinish (5000);
            expect (! f.loadFileAsString().startsWith ("<"));
            expectEquals (extractLinkFromFile (f), juce::String ("https://example.com/binary"));
        }
       #endif

        beginTest (".url (Windows shortcut)");
        {
            const auto f = dir.getChildFile ("Song.url");
            f.replaceWithText ("[InternetShortcut]\r\nURL=https://example.com/c\r\n");
            expectEquals (extractLinkFromFile (f), juce::String ("https://example.com/c"));
        }

        beginTest ("other files are ignored");
        {
            const auto f = dir.getChildFile ("notes.txt");
            f.replaceWithText ("https://example.com/d");
            expectEquals (extractLinkFromFile (f), juce::String());
            expectEquals (extractLinkFromFile (dir.getChildFile ("missing.webloc")), juce::String());
        }

        dir.deleteRecursively();
    }
};

static LinkFileParserTests linkFileParserTests;
