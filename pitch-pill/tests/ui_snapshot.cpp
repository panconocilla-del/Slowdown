#include "PluginProcessor.h"
#include "PluginEditor.h"
int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    PitchPillProcessor proc;
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    struct S { int st; float c; int mode; const char* name; };
    const S shots[] = { { 0, 0, 0, "0" }, { -12, 0, 0, "m12" }, { 7, 50, 1, "p7" }, { -24, 0, 1, "m24" } };
    for (auto s : shots)
    {
        auto setp = [&] (const char* id, float v) { auto* p = proc.apvts.getParameter (id); p->setValueNotifyingHost (p->convertTo0to1 (v)); };
        setp ("semitones", (float) s.st); setp ("cents", s.c); setp ("mode", (float) s.mode); setp ("formant", s.st == -12 ? -4.5f : 0.0f); setp ("keepvoice", s.st == -12 ? 1.0f : 0.0f); setp ("mix", s.st == -12 ? 65.0f : 100.0f);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (2600);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds());
        juce::File f (juce::String ("/tmp/pill_") + s.name + ".png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    // interference: a short sequence with one burst in it
    for (int i = 0; i < 24; ++i)
    {
        if (i == 6) for (auto* c : ed->getChildren()) if (auto* s = dynamic_cast<PillScreen*> (c)) s->triggerNoise();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds());
        juce::File f ("/tmp/pill_noise_" + juce::String (i).paddedLeft ('0', 2) + ".png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    return 0;
}
