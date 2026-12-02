// LinkDrop - AGPL-3.0 (see LICENSE)
#include "GrabCommand.h"

namespace linkdrop
{

juce::StringArray buildGrabArguments (const GrabRequest& request)
{
    jassert (request.url.startsWith ("https://"));

    const auto outputTemplate = request.destination.getChildFile ("%(title)s.%(ext)s").getFullPathName();

    return {
        request.ytDlp.getFullPathName(),
        "-x",
        "--audio-format", "wav",
        "--audio-quality", "0",
        "-o", outputTemplate,
        "--ffmpeg-location", request.ffmpeg.getFullPathName(),
        "--no-playlist",
        "--newline",
        "--progress",
        "--progress-template",
        juce::String ("download:") + markers::progress
            + " %(progress.downloaded_bytes)s %(progress.total_bytes)s %(progress.total_bytes_estimate)s",
        "--print",
        juce::String ("after_move:") + markers::file + " %(filepath)s",
        "--",
        request.url
    };
}

juce::StringArray buildUpdateArguments (const juce::File& ytDlp)
{
    return { ytDlp.getFullPathName(), "-U" };
}

juce::StringArray buildVersionArguments (const juce::File& ytDlp)
{
    return { ytDlp.getFullPathName(), "--version" };
}

} // namespace linkdrop
