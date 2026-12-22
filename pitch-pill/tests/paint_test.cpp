// How long the window takes to draw while the fader moves (software renderer, like Windows)
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdio>
int main()
{
    juce::ScopedJuceInitialiser_GUI init; PitchPillProcessor proc; std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    auto ms = [] (std::function<void()> f, int n) { const double t = juce::Time::getMillisecondCounterHiRes(); for (int i = 0; i < n; ++i) f(); return (juce::Time::getMillisecondCounterHiRes() - t) / n; };
    for (float scale : { 1.0f, 1.5f, 2.0f })
    {
        juce::Image img (juce::Image::RGB, (int) (820 * scale), (int) (420 * scale), true, juce::SoftwareImageType());
        auto draw = [&] (juce::Component& c) { juce::Graphics g (img); g.addTransform (juce::AffineTransform::scale (scale)); c.paintEntireComponent (g, true); };
        draw (*ed);
        std::printf ("scale %.1f: whole window %6.1f ms", scale, ms ([&] { draw (*ed); }, 10));
        for (auto* c : ed->getChildren()) if (c->isVisible() && c->getWidth() > 80 && c->getHeight() > 40) std::printf (" | %s %.1f", c->getTitle().isEmpty() ? "screen" : c->getTitle().toRawUTF8(), ms ([&] { draw (*c); }, 10));
        std::printf ("\n");
    }
    return 0;
}
