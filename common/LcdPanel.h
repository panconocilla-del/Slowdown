#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include "LcdNoise.h"

/*
    Puts a small grid of "real" LCD pixels on screen, cheaply enough for 60 fps:
    the picture is one tiny image enlarged with hard edges, and everything that
    never changes (pixel gaps, stains, glare) is painted once and reused.
*/
class LcdPanel
{
public:
    static int scaleFor (juce::Rectangle<int> b, int W, int H) { return std::max (1, std::min (b.getWidth() / W, b.getHeight() / H)); }

    static juce::Rectangle<int> areaFor (juce::Rectangle<int> b, int W, int H)
    {
        const int s = scaleFor (b, W, H);
        return { (b.getWidth() - W * s) / 2, (b.getHeight() - H * s) / 2, W * s, H * s };
    }

    void drawPixels (juce::Graphics& g, juce::Rectangle<int> area, const uint8_t* pix, int W, int H, const juce::Colour* pal, const LcdNoise& noise, int colours = 4)
    {
        if (! small.isValid()) small = juce::Image (juce::Image::RGB, W, H, false, juce::SoftwareImageType());
        {
            juce::PixelRGB ink[8];
            for (int i = 0; i < std::min (colours, 8); ++i) ink[i] = rgb (pal[i]);
            juce::Image::BitmapData bd (small, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < H; ++y)
            {
                const int push = noise.rowShift (y);
                for (int x = 0; x < W; ++x)
                    *reinterpret_cast<juce::PixelRGB*> (bd.getPixelPointer (x, y)) = ink[pix[y * W + juce::jlimit (0, W - 1, x - push)]];
            }
        }
        juce::Graphics::ScopedSaveState st (g);
        g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
        g.drawImage (small, area.toFloat());
    }

    // `paintOnce` draws at the component's own coordinates
    void drawStatic (juce::Graphics& g, juce::Rectangle<int> bounds, const std::function<void (juce::Graphics&)>& paintOnce)
    {
        const float px = juce::jlimit (1.0f, 3.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        const int w = juce::roundToInt ((float) bounds.getWidth() * px), h = juce::roundToInt ((float) bounds.getHeight() * px);
        if (! overlay.isValid() || overlay.getWidth() != w || overlay.getHeight() != h)
        {
            overlay = juce::Image (juce::Image::ARGB, w, h, true);
            juce::Graphics og (overlay);
            og.addTransform (juce::AffineTransform::scale (px));
            paintOnce (og);
        }
        g.setOpacity (1.0f);
        g.drawImage (overlay, bounds.toFloat());
    }

private:
    static juce::PixelRGB rgb (juce::Colour c) { juce::PixelRGB p; p.setARGB (255, c.getRed(), c.getGreen(), c.getBlue()); return p; }
    juce::Image small, overlay;
};
