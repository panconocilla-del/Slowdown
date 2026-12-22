#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

// Fonts travel inside the plugin, so every computer and DAW shows the same letters
namespace Fonts
{
    inline juce::FontOptions mono (float h)
    {
        static const auto tf = juce::Typeface::createSystemTypefaceFor (BinaryData::DejaVuSansMonoBold_ttf, BinaryData::DejaVuSansMonoBold_ttfSize);
        return juce::FontOptions (tf).withHeight (h);
    }
    inline juce::FontOptions marker (float h)
    {
        static const auto tf = juce::Typeface::createSystemTypefaceFor (BinaryData::PermanentMarker_ttf, BinaryData::PermanentMarker_ttfSize);
        return juce::FontOptions (tf).withHeight (h);
    }
}
