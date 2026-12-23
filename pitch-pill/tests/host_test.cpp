// The plugin as it is installed, the .vst3, loaded by a host: its window, its size, the fader with the system's mouse, save and open.
// host_test "path/PITCH PILL.vst3"
#include <juce_audio_processors/juce_audio_processors.h>
#include "hand.h"

static int fails = 0, passed = 0;
static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
static void check (bool ok, const juce::String& what, const juce::String& got) { ok ? ++passed : ++fails; std::printf ("%s %s\n       %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8(), got.toRawUTF8()); std::fflush (stdout); }

struct Host
{
    std::unique_ptr<juce::AudioPluginInstance> plugin;
    std::unique_ptr<juce::AudioProcessorEditor> ed;
    struct Holder : juce::Component { void childBoundsChanged (juce::Component* c) override { setSize (c->getWidth(), c->getHeight()); } } holder;
    juce::AudioProcessorParameter* pitch = nullptr;
    Host (juce::VST3PluginFormat& f, const juce::PluginDescription& d)
    {
        juce::String err;
        plugin = f.createInstanceFromDescription (d, 48000.0, 512, err);
        if (plugin == nullptr) { std::printf ("not loaded: %s\n", err.toRawUTF8()); std::exit (3); }
        plugin->prepareToPlay (48000.0, 512);
        for (auto* q : plugin->getParameters()) if (q->getName (40).containsIgnoreCase ("pitch")) { pitch = q; break; }
        if (pitch == nullptr) { std::printf ("no pitch parameter\n"); std::exit (4); }
    }
    void open()
    {
        ed.reset (plugin->createEditorIfNeeded());
        holder.addAndMakeVisible (*ed);
        ed->setTopLeftPosition (0, 0);
        holder.setBounds (40, 30, ed->getWidth(), ed->getHeight());
        holder.addToDesktop (0); holder.setVisible (true); holder.toFront (true);
        pump (1200);
    }
    void close() { holder.removeChildComponent (ed.get()); ed.reset(); holder.setVisible (false); holder.removeFromDesktop(); pump (300); }
    ~Host() { if (ed != nullptr) close(); plugin->releaseResources(); }
    int cents() const { return juce::roundToInt ((double) pitch->getValue() * 4800.0) - 2400; }
    void set (int c) { pitch->setValueNotifyingHost ((float) (c + 2400) / 4800.0f); run(); pump (300); }
    // the host's audio, so that what it sends arrives
    void run() { juce::AudioBuffer<float> b (juce::jmax (2, plugin->getTotalNumInputChannels(), plugin->getTotalNumOutputChannels()), 512); juce::MidiBuffer m; for (int i = 0; i < 8; ++i) { b.clear(); plugin->processBlock (b, m); } }
    juce::String size() const { return juce::String (ed->getWidth()) + " x " + juce::String (ed->getHeight()); }
    // a point of the plugin's window, in its own units at 100 %
    void at (double x, double y) const { const auto g = ed->getScreenPosition(); const double z = ed->getWidth() / 820.0; hand::at (juce::roundToInt (g.x + x * z), juce::roundToInt (g.y + y * z)); pump (60); }
    void click (double x, double y) const { at (x, y); hand::button (true); pump (80); hand::button (false); pump (400); }
    double capY (int c) const { return 48 + 18 + 314.0 * (2400 - c) / 4800.0; }
};

int main (int argc, char** argv)
{
    if (argc < 2) return 1;
    juce::ScopedJuceInitialiser_GUI init;
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> found;
    format.findAllTypesForFile (found, juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[1])).getFullPathName());
    if (found.isEmpty()) { std::printf ("no plugin in %s\n", argv[1]); return 2; }
    juce::MemoryBlock saved;
    const auto screen = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;
    std::printf ("%s %s, screen %d x %d\n", found[0]->name.toRawUTF8(), found[0]->version.toRawUTF8(), screen.getWidth(), screen.getHeight());
    {
        Host h (format, *found[0]);
        h.open();
        // the menu of sizes: down to the one wanted, and Enter
        auto pick = [&] (int n) { h.click (561, 25); for (int i = 0; i < n; ++i) { hand::down(); pump (80); } hand::enter(); pump (900); };
        pick (1);
        check (h.ed->getWidth() == 820 && h.ed->getHeight() == 470, "window at 100%", h.size());
        for (int z : { 100, 150, 200 })
        {
            if (820 * z / 100 > screen.getWidth() || 470 * z / 100 > screen.getHeight()) { std::printf ("--   %d%% does not fit on this screen\n", z); continue; }
            if (z > 100) { pick (z / 50 - 1); check (h.ed->getWidth() == 820 * z / 100 && h.ed->getHeight() == 470 * z / 100 && h.holder.getWidth() == h.ed->getWidth(), juce::String (z) + "% picked in the menu: the host's window grows with it", h.size()); }
            h.set (217);
            h.at (570, h.capY (217)); hand::button (true); pump (120);
            std::vector<int> v { h.cents() };
            for (int i = 0; i < 20; ++i) { hand::by (-1); pump (40); v.push_back (h.cents()); }
            pump (100); hand::button (false); pump (500);
            const int want = juce::roundToInt (217 + 20 * 4800.0 / 314.0 * 100 / z);
            check (std::is_sorted (v.begin(), v.end()) && std::abs (v.back() - want) <= 1 && h.cents() == v.back(), juce::String (z) + "%: the fader goes with the mouse, never back, and stays", "2.17 > " + juce::String (v.back() / 100.0, 2) + " > let go " + juce::String (h.cents() / 100.0, 2));
            h.set (217); h.at (570, 100); juce::String w; bool good = true;
            for (int i = 1; i <= 5; ++i) { hand::wheel (1); pump (200); good = good && h.cents() == 217 + i; w << juce::String (h.cents() / 100.0, 2) << "  "; }
            check (good, juce::String (z) + "%: the wheel, a cent a notch", w);
            h.set (-1237); h.click (637, 418); check (h.cents() == -1137, juce::String (z) + "%: the + button", juce::String (h.cents() / 100.0, 2));
        }
        pick (2);
        h.set (-1237); h.plugin->getStateInformation (saved);
    }
    {
        Host h (format, *found[0]);
        h.plugin->setStateInformation (saved.getData(), (int) saved.getSize()); h.run(); pump (300);
        h.open();
        const bool big = 1230 <= screen.getWidth() && 705 <= screen.getHeight();
        check (h.cents() == -1237 && h.ed->getWidth() == (big ? 1230 : 820), "saved, closed and opened: the pitch and the size come back", juce::String (h.cents() / 100.0, 2) + ", " + h.size());
        for (int i = 0; i < 5; ++i) { h.close(); h.open(); }
        check (h.ed->getWidth() == (big ? 1230 : 820) && h.ed->getHeight() == (big ? 705 : 470) && h.cents() == -1237, "the window closed and opened five times: the same size", h.size());
    }
    std::printf ("\n%d passed, %d failed\n", passed, fails);
    return fails;
}
