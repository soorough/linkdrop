// LinkDrop - AGPL-3.0 (see LICENSE)
#include "Core/UrlValidator.h"

using namespace linkdrop;

class UrlValidatorTests final : public juce::UnitTest
{
public:
    UrlValidatorTests() : juce::UnitTest ("URL validation", "LinkDrop") {}

    void expectValid (const juce::String& input, const juce::String& expectedUrl, const juce::String& expectedHost)
    {
        const auto c = validateUrl (input);
        expect (c.ok, "should accept: " + input + " (" + c.error + ")");
        expectEquals (c.url, expectedUrl);
        expectEquals (c.host, expectedHost);
        expect (c.error.isEmpty());
    }

    void expectInvalid (const juce::String& input)
    {
        const auto c = validateUrl (input);
        expect (! c.ok, "should reject: " + input);
        expect (c.error.isNotEmpty(), "rejection needs a message: " + input);
        expect (c.url.isEmpty());
    }

    void runTest() override
    {
        beginTest ("accepts ordinary https links");
        expectValid ("https://www.youtube.com/watch?v=abc123&t=42", "https://www.youtube.com/watch?v=abc123&t=42", "www.youtube.com");
        expectValid ("https://soundcloud.com/artist/track", "https://soundcloud.com/artist/track", "soundcloud.com");
        expectValid ("https://artist.bandcamp.com/track/name", "https://artist.bandcamp.com/track/name", "artist.bandcamp.com");
        expectValid ("https://example.com", "https://example.com", "example.com");
        expectValid ("https://example.com#frag", "https://example.com#frag", "example.com");
        expectValid ("https://example.com?q=1", "https://example.com?q=1", "example.com");
        expectValid ("https://xn--bcher-kva.example/path", "https://xn--bcher-kva.example/path", "xn--bcher-kva.example");

        beginTest ("normalises scheme, host case and whitespace");
        expectValid ("  HTTPS://WWW.Example.COM/Path/Keeps/Case  \n", "https://www.example.com/Path/Keeps/Case", "www.example.com");
        expectValid ("https://example.com./x", "https://example.com/x", "example.com");

        beginTest ("ports");
        expectValid ("https://example.com:8443/a", "https://example.com:8443/a", "example.com");
        expectInvalid ("https://example.com:0/a");
        expectInvalid ("https://example.com:65536/a");
        expectInvalid ("https://example.com:/a");
        expectInvalid ("https://example.com:12ab/a");

        beginTest ("shell metacharacters stay inside the URL");
        expectValid ("https://example.com/a;b|c&d$(e)`f`'g'\"h\"",
                     "https://example.com/a;b|c&d$(e)`f`'g'\"h\"", "example.com");

        beginTest ("rejects other schemes");
        expectInvalid ("http://example.com/track");
        expectInvalid ("ftp://example.com/file");
        expectInvalid ("file:///etc/passwd");
        expectInvalid ("javascript:alert(1)");
        expectInvalid ("data:text/plain,hi");
        expectInvalid ("httpsx://example.com");
        expectInvalid ("ytsearch:some song");

        beginTest ("rejects missing scheme and option-like input");
        expectInvalid ("");
        expectInvalid ("   ");
        expectInvalid ("example.com/track");
        expectInvalid ("www.youtube.com/watch?v=abc");
        expectInvalid ("--exec=rm -rf ~");
        expectInvalid ("-o/tmp/x");
        expectInvalid ("://example.com");

        beginTest ("rejects bad hosts");
        expectInvalid ("https://");
        expectInvalid ("https:///path");
        expectInvalid ("https://?q=1");
        expectInvalid ("https://localhost/x");
        expectInvalid ("https://com");
        expectInvalid ("https://-bad.example.com");
        expectInvalid ("https://bad-.example.com");
        expectInvalid ("https://exa_mple.com");
        expectInvalid ("https://exa..mple.com");
        expectInvalid ("https://.example.com");
        expectInvalid ("https://example.123");
        expectInvalid ("https://" + juce::String::repeatedString ("a", 64) + ".com");
        expectInvalid (juce::String (juce::CharPointer_UTF8 ("https://b\xc3\xbc" "cher.example"))); // raw unicode host

        beginTest ("rejects IP literals and credentials");
        expectInvalid ("https://127.0.0.1/x");
        expectInvalid ("https://192.168.1.10:8080/x");
        expectInvalid ("https://[::1]/x");
        expectInvalid ("https://user:pass@example.com/x");
        expectInvalid ("https://user@example.com/x");
        expectInvalid ("https://evil.com@good.com/x");

        beginTest ("rejects whitespace and control characters inside");
        expectInvalid ("https://example.com/a b");
        expectInvalid ("https://example.com/a\tb");
        expectInvalid ("https://example.com/a\nb");
        expectInvalid ("https://exa mple.com");
        expectInvalid (juce::String ("https://example.com/") + juce::String::charToString (0x7f));

        beginTest ("length limit");
        const auto base = juce::String ("https://example.com/");
        expect (validateUrl (base + juce::String::repeatedString ("a", 2048 - base.length())).ok);
        expectInvalid (base + juce::String::repeatedString ("a", 2049 - base.length()));
    }
};

static UrlValidatorTests urlValidatorTests;
