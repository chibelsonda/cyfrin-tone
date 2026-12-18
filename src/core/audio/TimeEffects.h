#pragma once

#include "core/graph/Rack.h"
#include "features/effects/delay/BucketBrigadeDelay.h"
#include "features/effects/delay/DigitalDelay.h"
#include "features/effects/delay/DuckingDelay.h"
#include "features/effects/delay/ModulatedDelay.h"
#include "features/effects/delay/MultiTapDelay.h"
#include "features/effects/delay/PingPongDelay.h"
#include "features/effects/delay/ReverseDelay.h"
#include "features/effects/delay/ShimmerDelay.h"
#include "features/effects/delay/StereoEcho.h"
#include "features/effects/delay/TapeEcho.h"
#include "features/effects/reverb/Ambient.h"
#include "features/effects/reverb/Cathedral.h"
#include "features/effects/reverb/Chamber.h"
#include "features/effects/reverb/Hall.h"
#include "features/effects/reverb/Plate.h"
#include "features/effects/reverb/ReverseReverb.h"
#include "features/effects/reverb/Room.h"
#include "features/effects/reverb/ShimmerReverb.h"
#include "features/effects/reverb/Spring.h"

namespace cyfrin
{
/// One bank of algorithmic time effects. The processing owner can exchange a single prepared voice with a spare bank.
class TimeEffects
{
public:
    /// Allocate all delay storage and initialize rate-dependent state off the audio callback.
    void prepare(double rate);
    /// Apply engineering-unit controls and tempo in BPM, leaving detached slots in the supplied bank untouched.
    void configure(const Values& values, double bpm, bool immediate, SlotMask held, bool duplicate) noexcept;
    /// Apply controls to a single prepared voice, optionally snapping its ramps at a routing handoff.
    void configure(Effect effect, const Values& values, double bpm, bool immediate) noexcept;
    /// Render one stereo sample through a prepared algorithmic effect with its normalized input send.
    Stereo process(Effect effect, Stereo signal, float send) noexcept;
    /// Invalidate the prepared voice's history without freeing its storage.
    void reset(Effect effect) noexcept;
    /// Exchange one complete voice between prepared banks without allocating or copying its delay storage.
    void exchange(Effect effect, TimeEffects& spare) noexcept;

private:
    /// Dispatch the same registered processor for preparation, configuration, rendering and ownership transfer.
    struct Operations
    {
        void (*prepare)(TimeEffects&, double) = nullptr;
        void (*configure)(TimeEffects&, const Values&, double, bool) noexcept = nullptr;
        Stereo (*process)(TimeEffects&, Stereo, float) noexcept = nullptr;
        void (*reset)(TimeEffects&) noexcept = nullptr;
        void (*exchange)(TimeEffects&, TimeEffects&) noexcept = nullptr;
        // Instrumented callback addresses cannot always be compared in a constant expression.
        bool registered = false;
    };
    /// Return the compile-time mapping indexed by Effect.
    static const std::array<Operations, effectCount>& operations() noexcept;
    /// Bind the operation table to one processor member and verify that its storage can be exchanged on the callback.
    template<auto Member>
    static constexpr Operations forProcessor() noexcept;

    BucketBrigadeDelay bucketBrigade;
    TapeEcho tapeEcho;
    PingPongDelay pingPong;
    ReverseDelay reverseDelay;
    MultiTapDelay multiTap;
    DuckingDelay duckingDelay;
    ModulatedDelay modulatedDelay;
    ShimmerDelay shimmerDelay;
    StereoEcho delay;
    DigitalDelay digitalDelay;
    Hall hall;
    Room room;
    Plate plate;
    Spring spring;
    Chamber chamber;
    Cathedral cathedral;
    Ambient ambient;
    ShimmerReverb shimmerReverb;
    ReverseReverb reverseReverb;
};
} // namespace cyfrin
