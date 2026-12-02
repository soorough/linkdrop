// LinkDrop - AGPL-3.0 (see LICENSE)
// Dev tool: renders the editor off-screen to PNGs for the README.
// Usage: LinkDropSnapshot <output-dir>
#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    juce::TextButton* findButton (juce::Component& root, const juce::String& text)
    {
        for (auto* c : root.getChildren())
        {
            if (auto* b = dynamic_cast<juce::TextButton*> (c); b != nullptr && b->getButtonText() == text)
                return b;

            if (auto* found = findButton (*c, text))
                return found;
        }

        return nullptr;
    }

    void save (juce::Component& c, const juce::File& file)
    {
        const auto image = c.createComponentSnapshot (c.getLocalBounds(), true, 2.0f);
        file.deleteFile();
        juce::FileOutputStream out (file);
        juce::PNGImageFormat().writeImageToStream (image, out);
        std::cout << "wrote " << file.getFullPathName() << "\n";
    }
}

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::cerr << "usage: LinkDropSnapshot <output-dir>\n";
        return 1;
    }

    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File outDir (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    outDir.createDirectory();

    // Sample grabs (empty placeholder files so the rows look "present").
    const auto samples = juce::File::createTempFile ("linkdrop-snapshot");
    samples.createDirectory();

    linkdrop::LinkDropState state;
    const std::pair<const char*, const char*> rows[] = {
        { "Field Recording - Rain on Tin Roof", "https://example.com/sounds/rain-on-tin-roof" },
        { "Creative Commons Drum Break 92bpm", "https://example.org/cc/drum-break-92" },
        { "My Band - Rehearsal Take 3", "https://example.net/my-band/rehearsal-3" },
    };

    for (const auto& [title, url] : rows)
    {
        const auto f = samples.getChildFile (juce::String (title) + ".wav");
        f.create();
        state.recent.insert (state.recent.begin(), { url, f, juce::Time::getCurrentTime() });
    }

    state.lastUrl = "https://example.com/sounds/rain-on-tin-roof";

    LinkDropProcessor processor;
    juce::MemoryBlock block;
    juce::AudioProcessor::copyXmlToBinary (*state.toXml(), block);
    processor.setStateInformation (block.getData(), (int) block.getSize());

    {
        std::unique_ptr<LinkDropEditor> editor (dynamic_cast<LinkDropEditor*> (processor.createEditorAndMakeActive()));
        editor->showMessage ("Saved Field Recording - Rain on Tin Roof.wav", false);
        save (*editor, outDir.getChildFile ("screenshot.png"));

        if (auto* settings = findButton (*editor, "Settings"))
        {
            settings->onClick();
            save (*editor, outDir.getChildFile ("settings.png"));
        }
    }

    samples.deleteRecursively();
    return 0;
}
