#pragma once
#include <cmath>

// Finds the tempo grid line (beat, bar...) that falls inside the current block
namespace TempoGrid
{
    // Sample offset of the line inside [0, n), or -1. All positions in quarter notes.
    inline int nextLine (double ppq, double bpm, double sampleRate, double gridQuarters, double originPpq, int n)
    {
        if (bpm <= 0.0 || gridQuarters <= 0.0) return -1;
        const double perSample = bpm / 60.0 / sampleRate;
        const double x = (ppq - originPpq) / gridQuarters;
        const double line = std::ceil (x - 1e-7) * gridQuarters + originPpq;
        const long offset = std::lround ((line - ppq) / perSample);
        return offset >= 0 && offset < n ? (int) offset : -1;
    }
}
