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
        setp ("semitones", (float) s.st); setp ("cents", s.c); setp ("mode", (float) s.mode);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (700);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds());
        juce::File f (juce::String ("/tmp/pill_") + s.name + ".png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    return 0;
}
