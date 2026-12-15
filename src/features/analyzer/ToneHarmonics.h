#pragma once

#include <optional>
#include <span>
#include <vector>

namespace cyfrin
{
/// Summary of measured overtone energy relative to the detected fundamental.
struct OvertoneLevels
{
    double evenDb, oddDb;
};

/// Accumulates observations for comparing dominant-note harmonics across passages.
class ToneHarmonics
{
public:
    /// Analyze a spectral power frame at the given bin width in Hz and accumulate the usable observations.
    void observe(std::span<const double> power, double binWidth);
    unsigned pitchedWindows() const { return pitched; }
    unsigned analyzedWindows() const { return analyzed; }
    /// Return usable averaged overtone information when enough observations were captured.
    std::optional<OvertoneLevels> levels() const;

private:
    struct Note
    {
        int midi;
        unsigned windows = 0;
        double even = 0, odd = 0;
    };

    std::vector<Note> notes;
    unsigned pitched = 0, analyzed = 0;

    friend struct HarmonicComparison;
};

/// Comparison of harmonic observations for notes with usable measurements in both profiles.
struct HarmonicComparison
{
    double errorDb;
    OvertoneLevels changeDb;
    unsigned matchedWindows;

    /// Compare overlapping note observations. Return no result if the profiles lack comparable notes.
    static std::optional<HarmonicComparison> between(const ToneHarmonics& reference, const ToneHarmonics& other);
};
} // namespace cyfrin
