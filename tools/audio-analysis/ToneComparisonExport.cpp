#include "ToneComparisonExport.h"

#include "core/audio/OfflinePresetRender.h"

#include <array>
#include <stdexcept>

cyfrin::ToneComparisonLevels exportToneComparison(const std::filesystem::path& directory, const cyfrin::Wave& dry,
                                                  cyfrin::DryPassage passage, const cyfrin::Preset& before,
                                                  const cyfrin::Preset& after)
{
    using namespace cyfrin;
    const auto prepared = prepareDryPassage(dry, passage);
    const auto render = [&](const Preset& preset)
    {
        auto audio = renderOfflinePreset(prepared.audio, preset, {}, toneComparisonTailSeconds * dry.rate);
        for (auto* channel : { &audio.left, &audio.right })
            channel->erase(channel->begin(), channel->begin() + static_cast<std::ptrdiff_t>(prepared.preRollFrames));
        return audio;
    };
    auto a = render(before);
    auto b = render(after);
    const auto levels = matchToneComparisonLevel(a, b, passage.frameCount);

    const std::array outputs { directory / "A-before.wav", directory / "B-calibrated.wav" };
    const std::array temporary { directory / "A-before.partial.wav", directory / "B-calibrated.partial.wav" };
    if (!std::filesystem::create_directory(directory))
        throw std::runtime_error("Choose a new directory for the A/B comparison");
    try
    {
        writeWave(temporary[0], a);
        writeWave(temporary[1], b);
        for (std::size_t i = 0; i < outputs.size(); ++i)
            std::filesystem::rename(temporary[i], outputs[i]);
    }
    catch (...)
    {
        std::error_code ignored;
        for (const auto& files : { &temporary, &outputs })
            for (const auto& file : *files)
                std::filesystem::remove(file, ignored);
        std::filesystem::remove(directory, ignored);
        throw;
    }
    return levels;
}
