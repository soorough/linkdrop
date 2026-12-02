// LinkDrop - AGPL-3.0 (see LICENSE)
#include "UrlValidator.h"

namespace linkdrop
{

namespace
{
    constexpr int maxUrlLength = 2048;
    constexpr int maxHostLength = 253;
    constexpr int maxLabelLength = 63;

    UrlCheck fail (const juce::String& message)
    {
        UrlCheck c;
        c.error = message;
        return c;
    }

    bool isAsciiLetter (juce::juce_wchar c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
    bool isAsciiDigit (juce::juce_wchar c)  { return c >= '0' && c <= '9'; }

    bool isValidLabel (const juce::String& label)
    {
        if (label.isEmpty() || label.length() > maxLabelLength)
            return false;

        if (label.startsWithChar ('-') || label.endsWithChar ('-'))
            return false;

        for (auto c : label)
            if (! (isAsciiLetter (c) || isAsciiDigit (c) || c == '-'))
                return false;

        return true;
    }

    bool containsLetter (const juce::String& s)
    {
        for (auto c : s)
            if (isAsciiLetter (c))
                return true;

        return false;
    }
}

UrlCheck validateUrl (const juce::String& input)
{
    const auto text = input.trim();

    if (text.isEmpty())
        return fail ("Paste a link first.");

    if (text.length() > maxUrlLength)
        return fail ("That link is too long.");

    for (auto c : text)
        if (c <= 0x20 || c == 0x7f)
            return fail ("Links can't contain spaces or control characters.");

    const auto schemeEnd = text.indexOf ("://");

    if (schemeEnd <= 0)
        return fail ("Links must start with https://");

    const auto scheme = text.substring (0, schemeEnd).toLowerCase();

    if (scheme == "http")
        return fail ("Only secure https:// links are allowed.");

    if (scheme != "https")
        return fail ("Only https:// links are allowed.");

    const auto afterScheme = text.substring (schemeEnd + 3);
    const auto authorityEnd = afterScheme.indexOfAnyOf ("/?#");
    const auto authority = authorityEnd < 0 ? afterScheme : afterScheme.substring (0, authorityEnd);
    const auto rest = authorityEnd < 0 ? juce::String() : afterScheme.substring (authorityEnd);

    if (authority.isEmpty())
        return fail ("That link has no website address.");

    if (authority.containsChar ('@'))
        return fail ("Links with a user name or password aren't allowed.");

    if (authority.startsWithChar ('['))
        return fail ("Links to IP addresses aren't supported.");

    auto host = authority;
    juce::String port;

    if (const auto colon = authority.lastIndexOfChar (':'); colon >= 0)
    {
        host = authority.substring (0, colon);
        port = authority.substring (colon + 1);

        if (port.isEmpty() || port.length() > 5 || ! port.containsOnly ("0123456789"))
            return fail ("That link has an invalid port.");

        const auto portNumber = port.getIntValue();

        if (portNumber < 1 || portNumber > 65535)
            return fail ("That link has an invalid port.");
    }

    host = host.toLowerCase();

    if (host.endsWithChar ('.'))
        host = host.dropLastCharacters (1);

    if (host.isEmpty() || host.length() > maxHostLength)
        return fail ("That doesn't look like a valid web address.");

    juce::StringArray labels;
    labels.addTokens (host, ".", {});

    if (labels.size() < 2)
        return fail ("That doesn't look like a valid web address.");

    for (const auto& label : labels)
        if (! isValidLabel (label))
            return fail ("That doesn't look like a valid web address.");

    // A top-level domain always contains a letter; this also rules out IPv4 literals.
    if (! containsLetter (labels[labels.size() - 1]))
        return fail ("Links to IP addresses aren't supported.");

    UrlCheck result;
    result.ok = true;
    result.host = host;
    result.url = "https://" + host + (port.isNotEmpty() ? ":" + port : juce::String()) + rest;
    return result;
}

} // namespace linkdrop
