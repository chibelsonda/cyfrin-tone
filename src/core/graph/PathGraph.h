#pragma once

#include "core/graph/Rack.h"

#include <optional>
#include <string>
#include <string_view>

namespace cyfrin
{
/// A bounded series-parallel DAG in depth-first cable order. Paired split/merge
/// IDs and unique path ports describe the edges without pointers. Adjacent
/// effects on a lane connect stereo output 0 to stereo input 0. Empty lanes
/// connect the splitter directly to the corresponding merger port.
struct PathGraph
{
    static constexpr unsigned maxWidth = 4, maxGroups = 4, maxPaths = maxGroups * maxWidth;
    /// Advanced routes reserve a bounded processor budget, including both stages of each extra rig.
    static constexpr unsigned maxProcessors = 24;
    /// Parallel copies, channel isolation, LR4 bands, two crossfade laws or a post-stage return.
    enum class Mode : unsigned { parallel, stereo, frequency, blend, equalPower, loop };
    /// Instructions are stored in cable order. Every branch starts with its own path instruction.
    /// Extra amp and cabinet instructions name the owning port and can surround other processors.
    enum class Kind : unsigned char { effect, split, path, merge, amp, cabinet };
    /// Stable slot, split pair or mixer port identity, independent of drawing order.
    struct Node
    {
        Kind kind {};
        unsigned char id {};
        bool operator==(const Node&) const = default;
    };
    /// A lane's stored mixer state. Automatic coherent gain is separate from user trim.
    struct Strip
    {
        std::array<char, 24> name {};
        float gainDb = 0, pan = 0, sendDb = 0;
        bool auxiliary = false; // Additional post-fader send to standalone outputs 3 and 4.
        bool mute = false, solo = false, invert = false, bypass = false, collapsed = false;
        // Optional additional amp and cabinet pair owned by this lane.
        unsigned rig = 0, model = 0;
        unsigned offset = 0; // Intentional delay after alignment, in samples.
        float drive = 50, master = -7, cabLevel = 0;
        bool operator==(const Strip&) const = default;
    };
    /// Additional model and cabinet controls in the same units and ranges as the registered processors.
    /// Order is persistent from graph codec v2. Drive, master and cabinet level remain in Strip for v1 recall.
    static constexpr std::array rigParams {
        Param::ampBass, Param::ampMiddle, Param::ampTreble, Param::ampPresence, Param::ampSag, Param::ampOversampling,
        Param::ampDepth, Param::ampHeadroom, Param::ampBright, Param::ampBias, Param::ampResonance, Param::ampTight,
        Param::ampCut, Param::ampChime, Param::ampChannelMix, Param::ampBoost, Param::ampDamping, Param::ampLead,
        Param::ampFocus, Param::ampCascade, Param::ampBloom, Param::ampFat, Param::ampSustain, Param::ampSilk,
        Param::ampLowDrive, Param::ampContour, Param::ampWarmth, Param::ampPad, Param::ampNotchFrequency,
        Param::ampNotch, Param::ampDriveBlend, Param::ampDeep, Param::redvaleNormalGain, Param::redvaleNormalMaster,
        Param::redvaleOverdrive, Param::redvaleBright, Param::redvaleCrunch, Param::redvaleStandby,
        Param::namInput, Param::namOutput, Param::namCalibrateInput, Param::namInputReference,
        Param::namCalibrateOutput, Param::namOutputReference, Param::cabLowCut, Param::cabHighCut, Param::cabPan,
        Param::cabMicBlend, Param::cabMicInvert, Param::cabMicDelay, Param::cabRoom, Param::ampOn, Param::cabOn
    };
    using RigControls = std::array<float, rigParams.size()>;
    /// Restore the same calibration, voicing and mic defaults used by the pedal banks.
    static RigControls defaultRigControls() noexcept;
    std::array<RigControls, rigBankCount - bankCount> rigControls { defaultRigControls(), defaultRigControls() };
    /// Splitter and corresponding merge controls. A loop's first lane is the direct return.
    struct Group
    {
        Mode mode {};
        float trimDb = 0, frequency = 250, mix = 1;
        bool compensate = true, bypass = false;
        bool operator==(const Group&) const = default;
    };
    /// Four fixed host macros may drive any active path or its parent merger.
    enum class Target : unsigned { none, gain, pan, mute, bypass, send, trim, mix };
    /// A port addresses both its own strip and the enclosing merge controls.
    struct Mapping
    {
        Target target {};
        unsigned port = 0;
        bool operator==(const Mapping&) const = default;
    };
    std::array<Mapping, 4> mappings {};
    /// Take-start selection. Low bits select pre-fader paths, followed by post-trim merges.
    unsigned recordingMask = 0;
    /// Resolve bounded host and MIDI controls into the disposable playback copy.
    void automate(const Values& controls) noexcept;
    std::array<Node, slotCount + maxGroups * 2 + maxPaths> nodes {};
    unsigned size = 0;
    std::array<Strip, maxPaths> strips {};
    std::array<Group, maxGroups> groups {};

    bool active() const noexcept { return size != 0; }
    /// Report whether the global A/B controls affect a pair of ports.
    bool hasBlend() const noexcept;
    bool operator==(const PathGraph&) const = default;
    /// Compare connections independently of continuous controls and labels.
    bool sameTopology(const PathGraph& other) const noexcept;
    /// Check port ownership, nesting, effect permutation and simultaneous path budget.
    bool valid(const RackOrder& order, SlotMask installed) const noexcept;
    /// Return the matching node's index, or size when absent.
    unsigned find(Kind kind, unsigned id) const noexcept;
    /// Return the exclusive end of a valid lane, skipping any nested splits.
    unsigned endOfPath(unsigned pathNode) const noexcept;
    /// Remove a span of nodes and free its mixer, automation and recording assignments.
    void discard(unsigned begin, unsigned end) noexcept;
    /// Read a lane's display name with a stable alphabetical fallback.
    std::string label(unsigned id) const;
    /// Insert or erase an instruction in a control-side working copy.
    bool insert(unsigned at, Kind kind, unsigned id) noexcept;
    void erase(unsigned begin, unsigned end) noexcept;
    /// Wrap a contiguous sequence in a new split. The outer route is validated on commit.
    bool split(unsigned begin, unsigned end, unsigned count, Mode mode = Mode::parallel) noexcept;
    /// Insert a complete amp/cabinet pair at the start of a lane or remove its two stages.
    /// Existing pedals and nested returns stay in their original order.
    bool setRig(unsigned port, unsigned rig) noexcept;
    /// Insert a direct/FX pair downstream of a complete amplifier. Validate width on commit.
    bool addLoop(unsigned afterAmp) noexcept;
    /// Append a new empty port to an existing parallel splitter.
    bool addPath(unsigned group) noexcept;
    /// Control-side versioned text codec shared by rig state and take automation.
    std::string encode() const;
    /// Decode bounded data. The enclosing rack must validate the connections against membership.
    static std::optional<PathGraph> decode(std::string_view data);
};
} // namespace cyfrin
