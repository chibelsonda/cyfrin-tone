#pragma once

#include <optional>
#include <span>
#include <vector>

namespace cyfrin
{
struct OvertoneLevels
{
    double evenDb, oddDb;
};

class ToneHarmonics
{
public:
    void observe(std::span<const double> power, double binWidth);
    unsigned pitchedWindows() const { return pitched; }
    unsigned analyzedWindows() const { return analyzed; }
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

struct HarmonicComparison
{
    double errorDb;
    OvertoneLevels changeDb;
    unsigned matchedWindows;

    static std::optional<HarmonicComparison> between(const ToneHarmonics& reference, const ToneHarmonics& other);
};
} // namespace cyfrin
