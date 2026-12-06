#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <iostream>

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::cerr << "usage: ERA1Shot output.png [program index] [part]\n";
        return 1;
    }

    juce::ScopedJuceInitialiser_GUI gui;
    EraAudioProcessor processor;
    if (argc >= 3)
        processor.setCurrentProgram (juce::jlimit (0, processor.getNumPrograms() - 1, juce::String (argv[2]).getIntValue()));

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    if (argc >= 4)
        if (auto* era = dynamic_cast<EraEditor*> (editor.get()))
            era->setVisiblePart (juce::String (argv[3]).getIntValue());
    editor->setSize (1200, 820);

    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
    juce::File out (argv[1]);
    out.deleteFile();
    juce::FileOutputStream stream (out);
    if (! stream.openedOk())
    {
        std::cerr << "could not write " << argv[1] << "\n";
        return 1;
    }
    juce::PNGImageFormat png;
    if (! png.writeImageToStream (image, stream))
    {
        std::cerr << "png encode failed\n";
        return 1;
    }
    std::cout << "wrote " << out.getFullPathName() << " (" << image.getWidth() << "x" << image.getHeight() << ")\n";
    return 0;
}
