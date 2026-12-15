#pragma once

#include "features/presets/PresetFiles.h"
#include "features/presets/RigAssetPreparation.h"

#include <functional>
#include <mutex>
#include <optional>
#include <vector>

namespace cyfrin
{
/// Prepares at most one upcoming preset's assets. The cache never installs or processes DSP instances.
class LivePresetPreload final
{
public:
    /// Identifies the requested preset and the playback format in which to prepare its assets.
    struct Request
    {
        PresetReference preset;
        double rate = 0.0;
        CabinetConvolution factoryMode = CabinetConvolution::standard;

        bool operator==(const Request&) const = default;
    };

    /// Validated source configuration. Saved presets specify their own cabinet convolution mode.
    struct Plan
    {
        CabinetConvolution mode = CabinetConvolution::standard;
        std::vector<RigAssetSource> sources;
    };

    /// Unused asset and its source identity at preparation time. A claim transfers exclusive use of its DSP state.
    class Claim final
    {
    public:
        /// Verify the current file and playback format on the asset worker before taking the prepared instance.
        std::optional<PreparedAsset> take(double rate, CabinetConvolution mode);

    private:
        friend class LivePresetPreload;
        RigAssetSource source;
        double sampleRate = 0.0;
        CabinetConvolution cabinetMode = CabinetConvolution::standard;
        juce::Time modified;
        juce::int64 bytes = 0;
        std::optional<PreparedAsset> prepared;
    };

    /// Return the validated plan without changing live rig state. Called on the preload worker.
    using Resolve = std::function<Plan(const Request&)>;

    /// Cancel lookahead and join the worker before releasing the cache.
    ~LivePresetPreload();
    /// Coalesce control-side lookahead updates. Clearing the request drops unclaimed assets.
    void request(std::optional<Request> next, Resolve resolve);
    /// Check whether the same request has a complete, unclaimed set of prepared assets.
    bool ready(const Request& next) const;
    /// Hand off a matching instance without disk access. Final format and file checks happen when taking it.
    std::shared_ptr<Claim> claim(const RigAssetSource& source, double rate, CabinetConvolution mode);

private:
    /// Run a single worker job until caught up with the latest control-side request.
    void prepareLatest(const Resolve& resolve);
    /// Read and prepare one bounded source, recording its file identity for the later freshness check.
    static std::shared_ptr<Claim> prepare(const RigAssetSource& source, double rate, CabinetConvolution mode);
    /// Check the request generation between expensive asset preparations.
    bool isCurrent(std::uint64_t generation) const;

    mutable std::mutex mutex;
    std::optional<Request> pending;
    std::vector<std::shared_ptr<Claim>> prepared;
    std::uint64_t generation = 0;
    bool working = false;
    juce::ThreadPool worker { 1, juce::Thread::osDefaultStackSize, juce::Thread::Priority::low };
};
} // namespace cyfrin
