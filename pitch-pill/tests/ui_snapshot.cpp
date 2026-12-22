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
    // typed values: destination, ratio, interval
    auto field = [&] (const char* title) -> ValueField& { for (auto* c : ed->getChildren()) if (c->getTitle() == title) return dynamic_cast<ValueField&> (*c); std::abort(); };
    auto now = [&] { return proc.getShift(); };
    auto expect = [&] (const char* what, double got, double want, double tol) { std::printf ("%-34s %8.3f (want %8.3f) %s\n", what, got, want, std::abs (got - want) < tol ? "OK" : "FAIL"); };
    field ("Source frequency").set (440); field ("Destination frequency").set (330); expect ("440 > 330 Hz: semitones", now(), 12 * std::log2 (0.75), 0.002);
    expect ("destination reads back", field ("Destination frequency").get(), 330, 0.05);
    field ("Ratio").set (0.5); expect ("ratio 0.5", now(), -12, 0.001);
    field ("Ratio").set (9); expect ("ratio 9 stops at 4", now(), 24, 0.001);
    field ("Cents value").set (-12.3); expect ("cents typed", proc.apvts.getRawParameterValue ("cents")->load(), -12.3, 0.01);
    for (auto* c : ed->getChildren()) if (auto* i = dynamic_cast<IntervalField*> (c)) { i->set (7); expect ("interval: fifth", now(), 7, 0.001); }
    // the big knob rolls through the cents into the next semitone, both ways
    for (double from : { 7.95, -0.05, -7.95 })
    {
        Knob* k = nullptr; for (auto* c : ed->getChildren()) if (c->getTitle() == "Semitones") k = dynamic_cast<Knob*> (c);
        field ("Ratio").set (std::pow (2.0, from / 12)); double last = now(); bool even = true; juce::String trail;
        for (int i = 0; i < 10; ++i)
        {
            k->keyPressed (juce::KeyPress (juce::KeyPress::upKey));
            k->settle();
            even = even && std::abs (now() - last - 0.01) < 1e-4; last = now();
            trail << (int) proc.apvts.getRawParameterValue ("semitones")->load() << "/" << juce::String (proc.apvts.getRawParameterValue ("cents")->load(), 0) << " ";
        }
        std::printf ("1 cent steps: %s %s\n", trail.toRawUTF8(), even ? "OK" : "FAIL");
    }
    {   // the fader under a real sequence of mouse events: it must move on every one of them
        Knob* k = nullptr; for (auto* c : ed->getChildren()) if (c->getTitle() == "Semitones") k = dynamic_cast<Knob*> (c);
        field ("Ratio").set (1.0);
        auto ev = [&] (float y, int clicks) { return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), { 87.0f, y }, juce::ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, k, k, juce::Time::getCurrentTime(), { 87.0f, 83.0f }, juce::Time::getCurrentTime(), clicks, true); };
        k->mouseDown (ev (83, 1)); double last = now(), sum = 0; int still = 0;
        for (int i = 1; i <= 10; ++i) { k->mouseDrag (ev (83.0f - (float) i, 1)); juce::MessageManager::getInstance()->runDispatchLoopUntil (100); if (std::abs (now() - last - 0.01) > 0.0015) ++still; sum += now() - last; last = now(); }
        k->mouseUp (ev (73, 1)); juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        expect ("first 10 px slowly: +10 cents", now(), 0.10, 0.0005); expect ("   pixels that were not 1 cent", still, 0, 0.5);
        k->mouseDown (ev (80, 1)); for (int i = 1; i <= 25; ++i) { k->mouseDrag (ev (80.0f - (float) i * 2, 1)); juce::MessageManager::getInstance()->runDispatchLoopUntil (8); } k->mouseUp (ev (30, 1)); juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        std::printf ("quick 50 px: %+.2f st, whole cents %s\n", now(), std::abs (now() * 100 - std::round (now() * 100)) < 0.05 ? "OK" : "FAIL");
        k->mouseDown (ev (43, 2)); k->mouseDoubleClick (ev (43, 2)); k->mouseDrag (ev (42, 2)); k->mouseUp (ev (42, 2)); juce::MessageManager::getInstance()->runDispatchLoopUntil (400);
        expect ("double-click goes to 0", now(), 0, 0.0001);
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
