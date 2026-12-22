#include "PluginProcessor.h"
#include "PluginEditor.h"
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    ReelXSpeedProcessor proc;
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    const float speeds[] = { 1.0f, 0.55f, 0.75f, 1.2f, 1.45f };
    for (float s : speeds)
    {
        proc.apvts.getParameter ("speed")->setValueNotifyingHost (proc.apvts.getParameter ("speed")->convertTo0to1 (s));
        juce::MessageManager::getInstance()->runDispatchLoopUntil (1500);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds());
        juce::File f ("/tmp/ui_" + juce::String (s, 2) + ".png");
        f.deleteFile();
        juce::FileOutputStream os (f);
        juce::PNGImageFormat().writeImageToStream (img, os);
    }
    // interference: a short sequence with one burst in it
    for (int i = 0; i < 24; ++i)
    {
        if (i == 6) for (auto* c : ed->getChildren()) if (auto* s = dynamic_cast<TurtleScene*> (c)) s->triggerNoise();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds());
        juce::File f ("/tmp/ui_noise_" + juce::String (i).paddedLeft ('0', 2) + ".png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    return 0;
}
