#include "PluginProcessor.h"
#include "PluginEditor.h"
int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    PitchPillProcessor proc;
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    struct S { int st; float c; int mode; const char* name; };
    const S shots[] = { { 0, 0, 0, "0" }, { -12, 0, 0, "m12" }, { 12, 0, 1, "p12" }, { -8, -98.0f, 0, "mix" }, { 7, 50, 1, "p7" }, { -24, 0, 1, "m24" } };
    for (auto s : shots)
    {
        auto setp = [&] (const char* id, float v) { auto* p = proc.apvts.getParameter (id); p->setValueNotifyingHost (p->convertTo0to1 (v)); };
        setp ("pitch", (float) s.st + s.c / 100); setp ("mode", (float) s.mode); setp ("formant", s.st == -12 ? -4.5f : 0.0f); setp ("keepvoice", s.st == -12 ? 1.0f : 0.0f); setp ("mix", s.st == -12 ? 65.0f : 100.0f);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (2600);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds());
        juce::File f (juce::String ("/tmp/pill_") + s.name + ".png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    { for (auto* c : ed->getChildren()) if (auto* q = dynamic_cast<PillScreen*> (c)) q->showHint (false); juce::MessageManager::getInstance()->runDispatchLoopUntil (200); auto img = ed->createComponentSnapshot (ed->getLocalBounds()); juce::File f ("/tmp/pill_hint.png"); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os); }
    // typed values: destination, ratio, interval
    auto field = [&] (const char* title) -> ValueField& { for (auto* c : ed->getChildren()) if (c->getTitle() == title) return dynamic_cast<ValueField&> (*c); std::abort(); };
    auto now = [&] { return proc.getShift(); };
    auto expect = [&] (const char* what, double got, double want, double tol) { std::printf ("%-34s %8.3f (want %8.3f) %s\n", what, got, want, std::abs (got - want) < tol ? "OK" : "FAIL"); };
    field ("Source frequency").set (440); field ("Destination frequency").set (330); expect ("440 > 330 Hz: semitones", now(), 12 * std::log2 (0.75), 0.002);
    expect ("destination reads back", field ("Destination frequency").get(), 330, 0.05);
    field ("Ratio").set (0.5); expect ("ratio 0.5", now(), -12, 0.001);
    field ("Ratio").set (9); expect ("ratio 9 stops at 4", now(), 24, 0.001);
    field ("Semitones value").set (0); field ("Cents value").set (-12.3); expect ("cents typed, to the nearest whole one", field ("Cents value").get(), -12.0, 0.01);
    auto setp0 = [&] { field ("Cents value").set (0); };
    for (auto* c : ed->getChildren()) if (auto* i = dynamic_cast<IntervalField*> (c)) { setp0(); i->set (7); expect ("interval: fifth", now(), 7, 0.001); }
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
