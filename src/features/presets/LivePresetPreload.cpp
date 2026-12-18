#include "features/presets/LivePresetPreload.h"

#include <algorithm>
#include <exception>
#include <utility>

namespace cyfrin
{
namespace
{
// Four cabinet IRs, four NAM captures and two convolution reverbs. Their readers bound frames and input bytes.
constexpr std::size_t maximumPreparedAssets = rigAssetKeys.size();

/// Impulse responses depend on the partition mode. Neural captures and reverb can reuse the same instance across modes.
bool modeMatches(const RigAssetSource& source, CabinetConvolution prepared, CabinetConvolution requested) noexcept
{
    return assetEffect(source.slot) != Effect::cabinet || prepared == requested;
}
} // namespace

std::optional<PreparedAsset> LivePresetPreload::Claim::take(double rate, CabinetConvolution mode)
{
    if (rate != sampleRate || !modeMatches(source, cabinetMode, mode))
        return {};
    if (source.file != juce::File() && (!source.file.existsAsFile() || source.file.getSize() != bytes
                                      || source.file.getLastModificationTime() != modified))
        return {};
    return std::exchange(prepared, std::nullopt);
}

LivePresetPreload::~LivePresetPreload()
{
    request({}, {});
    worker.removeAllJobs(true, -1);
}

void LivePresetPreload::request(std::optional<Request> next, Resolve resolve)
{
    std::vector<std::shared_ptr<Claim>> retired;
    bool startWorker = false;
    {
        const std::scoped_lock lock(mutex);
        // Repeated setlist cues can use the same preset. A consumed batch needs fresh DSP instances.
        if (pending == next && std::ranges::all_of(prepared, [](const auto& entry) { return entry != nullptr; }))
            return;
        pending = std::move(next);
        ++generation;
        prepared.swap(retired);
        startWorker = pending.has_value() && !working;
        working |= startWorker;
    }
    if (startWorker)
        worker.addJob(std::function<void()>([this, resolve = std::move(resolve)] { prepareLatest(resolve); }));
}

bool LivePresetPreload::ready(const Request& next) const
{
    const std::scoped_lock lock(mutex);
    return pending == next && !prepared.empty() && std::ranges::all_of(prepared, [](const auto& entry) { return entry != nullptr; });
}

std::shared_ptr<LivePresetPreload::Claim> LivePresetPreload::claim(const RigAssetSource& source, double rate, CabinetConvolution mode)
{
    const std::scoped_lock lock(mutex);
    const auto found = std::ranges::find_if(prepared, [&](const auto& entry)
    {
        return entry != nullptr && source == entry->source && rate == entry->sampleRate && modeMatches(source, entry->cabinetMode, mode);
    });
    return found == prepared.end() ? nullptr : std::exchange(*found, nullptr);
}

bool LivePresetPreload::isCurrent(std::uint64_t revision) const
{
    const std::scoped_lock lock(mutex);
    return revision == generation;
}

std::shared_ptr<LivePresetPreload::Claim> LivePresetPreload::prepare(const RigAssetSource& source, double rate, CabinetConvolution mode)
{
    auto entry = std::make_shared<Claim>();
    entry->source = source;
    entry->sampleRate = rate;
    entry->cabinetMode = mode;
    if (source.file != juce::File())
    {
        if (!source.file.existsAsFile())
            return {};
        entry->bytes = source.file.getSize();
        entry->modified = source.file.getLastModificationTime();
    }
    entry->prepared = prepareAsset(source.slot, source.file, rate, source.cabinet, mode, source.size);
    return entry;
}

void LivePresetPreload::prepareLatest(const Resolve& resolve)
{
    for (;;)
    {
        std::optional<Request> current;
        std::uint64_t revision;
        {
            const std::scoped_lock lock(mutex);
            if (!pending)
            {
                working = false;
                return;
            }
            current = pending;
            revision = generation;
        }
        std::vector<std::shared_ptr<Claim>> batch;
        try
        {
            const auto plan = resolve(*current);
            if (plan.sources.size() <= maximumPreparedAssets)
                for (const auto& source : plan.sources)
                {
                    if (!isCurrent(revision))
                        break;
                    auto entry = prepare(source, current->rate, plan.mode);
                    if (entry == nullptr)
                        break;
                    batch.push_back(std::move(entry));
                }
            if (batch.size() != plan.sources.size())
                batch.clear();
        }
        catch (const std::exception&)
        {
            // Speculation does not report an import error or affect the active rig. Recall keeps its normal fallback.
            batch.clear();
        }
        {
            const std::scoped_lock lock(mutex);
            if (revision != generation)
                continue;
            prepared.swap(batch);
            working = false;
        }
        return;
    }
}
} // namespace cyfrin
