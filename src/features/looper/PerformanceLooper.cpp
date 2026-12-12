#include "features/looper/PerformanceLooper.h"

#include "core/dsp/LoopFade.h"

#include <algorithm>
#include <cmath>
#include <new>
#include <utility>

namespace cyfrin
{
namespace
{
constexpr double secondsPerBarAtOneBpm = 60.0 * 4.0;

double boundedTempo(double bpm) noexcept
{
    return std::isfinite(bpm) ? std::clamp(bpm, minimumTempo, maximumTempo) : defaultTempo;
}
} // namespace

void PerformanceLooper::prepare(double rate) noexcept
{
    if (!std::isfinite(rate) || rate < 8000.0 || rate > 192000.0)
    {
        release();
        return;
    }

    const std::scoped_lock setup(storageSetup);
    if (sampleRate != rate)
    {
        try
        {
            const auto frames = static_cast<int>(rate * maximumSeconds);
            const auto pageCount = static_cast<std::size_t>((frames + pageFrames - 1) / pageFrames);
            std::vector<Page> newPages(pageCount);
            std::vector<std::uint8_t> active(pageCount), alternate(pageCount);
            pages = std::move(newPages);
            activeBanks = std::move(active);
            alternateBanks = std::move(alternate);
            capacity = frames;
        }
        catch (const std::bad_alloc&)
        {
            release();
            return;
        }
        sampleRate = rate;
        length = 0;
        capturedBars = 0;
        recordingLimit = capacity;
        history = OverdubHistory::none;
    }

    setSpeed(loopGain, 5.0f, sampleRate);
    requested.store(Command::none);
    stop();
    storageUse.store(StorageUse::idle, std::memory_order_release);
    publish();
}

void PerformanceLooper::release() noexcept
{
    requested.store(Command::none);
    stop();
    state = State::unavailable;
    auto use = StorageUse::editing;
    storageUse.compare_exchange_strong(use, StorageUse::idle);
    publish();
}

bool PerformanceLooper::request(Command command) noexcept
{
    auto expected = Command::none;
    return command != Command::none && requested.compare_exchange_strong(expected, command);
}

bool PerformanceLooper::editing() const noexcept
{
    return state == State::recording || state == State::overdubbing;
}

PerformanceLooper::Command PerformanceLooper::advanceCommand() const noexcept
{
    switch (state)
    {
        case State::empty: return Command::record;
        case State::recording: return queuedEnd > 0 ? Command::none : Command::play;
        case State::stopped: return Command::play;
        case State::playing:
        case State::overdubbing: return Command::overdub;
        case State::unavailable: return Command::none;
    }
    return Command::none;
}

PerformanceLooper::Command PerformanceLooper::receiveCommand(bool& holdsStorage, Command timedCommand) noexcept
{
    const auto timed = timedCommand != Command::none;
    const auto pending = timed ? timedCommand : requested.load(std::memory_order_acquire);
    const auto command = pending == Command::advance ? advanceCommand() : pending;

    if (!holdsStorage && command != Command::none && command != Command::play && command != Command::stop)
    {
        auto use = StorageUse::idle;
        if (!storageUse.compare_exchange_strong(use, StorageUse::editing))
        {
            if (timed)
                request(pending);
            return Command::none;
        }
        holdsStorage = true;
    }
    if (!timed && pending != Command::none)
        requested.store(Command::none, std::memory_order_release);
    return command;
}

PerformanceLooper::Recording PerformanceLooper::copyRecording()
{
    const std::scoped_lock setup(storageSetup);
    auto use = StorageUse::idle;
    if (!storageUse.compare_exchange_strong(use, StorageUse::copying))
        return {};

    struct ReleaseStorage
    {
        std::atomic<StorageUse>& use;
        ~ReleaseStorage() { use.store(StorageUse::idle, std::memory_order_release); }
    } release { storageUse };

    Recording recording { sampleRate, std::vector<Stereo>(static_cast<std::size_t>(length)) };
    for (std::size_t offset = 0; offset < recording.frames.size(); offset += pageFrames)
    {
        const auto page = offset / pageFrames;
        const auto count = std::min<std::size_t>(pageFrames, recording.frames.size() - offset);
        std::copy_n(pages[page][activeBanks[page]].data(), count, recording.frames.data() + offset);
    }
    return recording;
}

void PerformanceLooper::setLevel(float decibels) noexcept
{
    if (std::isfinite(decibels))
        levelDb.store(std::clamp(decibels, minimumLevel, maximumLevel), std::memory_order_relaxed);
}

float PerformanceLooper::playbackGain() const noexcept
{
    const auto decibels = level();
    return decibels <= minimumLevel ? 0.0f : dbToGain(decibels);
}

void PerformanceLooper::stop() noexcept
{
    if (state == State::recording && framesPerBar > 0.0)
    {
        const auto bars = static_cast<int>(std::lround(length / framesPerBar));
        capturedBars = barEnd(bars) == length ? bars : 0;
    }
    cursor = 0.0;
    speed = 1.0;
    queuedEnd = 0;
    state = length > 0 ? State::stopped : State::empty;
}

void PerformanceLooper::play() noexcept
{
    stop();
    if (length > 0)
    {
        fade = loopFadeFrames(sampleRate, length);
        loopGain.setImmediate(playbackGain());
        state = State::playing;
    }
}

int PerformanceLooper::barEnd(int bars) const noexcept
{
    // Round the absolute boundary once so fractional bar lengths do not accumulate error.
    return static_cast<int>(std::lround(bars * framesPerBar));
}

void PerformanceLooper::record(double bpm) noexcept
{
    capturedBars = 0;
    framesPerBar = barQuantization() ? sampleRate * (secondsPerBarAtOneBpm / boundedTempo(bpm)) : 0.0;
    recordingLimit = capacity;
    if (framesPerBar > 0.0)
    {
        const auto bars = static_cast<int>(capacity / framesPerBar);
        const auto next = barEnd(bars + 1);
        recordingLimit = next <= capacity ? next : barEnd(bars);
    }
    std::fill(activeBanks.begin(), activeBanks.end(), 0);
    state = State::recording;
}

bool PerformanceLooper::apply(Command command, double bpm) noexcept
{
    switch (command)
    {
        case Command::record:
            if (state == State::empty)
                record(bpm);
            break;
        case Command::play:
            if (state == State::recording && framesPerBar > 0.0 && length > 0)
            {
                const auto bars = static_cast<int>(length / framesPerBar);
                const auto boundary = barEnd(bars);
                queuedEnd = boundary >= length ? boundary : barEnd(bars + 1);
                if (queuedEnd == length)
                    play();
            }
            else if (state == State::recording || state == State::stopped)
                play();
            break;
        case Command::overdub:
            if (state == State::playing && speedAtTempo(bpm) == 1.0)
            {
                // Overdubs write directly into the original recording's sample grid.
                cursor = static_cast<int>(std::lround(cursor)) % length;
                std::copy(activeBanks.begin(), activeBanks.end(), alternateBanks.begin());
                history = OverdubHistory::applied;
                state = State::overdubbing;
            }
            else if (state == State::overdubbing)
                state = State::playing;
            break;
        case Command::undo:
        case Command::redo:
        {
            const auto undoing = command == Command::undo;
            const auto expected = undoing ? OverdubHistory::applied : OverdubHistory::undone;
            if (history == expected)
            {
                activeBanks.swap(alternateBanks);
                history = undoing ? OverdubHistory::undone : OverdubHistory::applied;
                if (state == State::overdubbing)
                    state = State::playing;
                return true;
            }
            break;
        }
        case Command::stop:
            stop();
            break;
        case Command::clear:
            length = 0;
            capturedBars = 0;
            history = OverdubHistory::none;
            stop();
            break;
        case Command::none:
        case Command::advance:
            break;
    }
    return false;
}

double PerformanceLooper::speedAtTempo(double bpm) const noexcept
{
    if (capturedBars == 0 || state == State::overdubbing || !tempoSync())
        return 1.0;

    const auto targetFrames = sampleRate * secondsPerBarAtOneBpm * capturedBars / boundedTempo(bpm);
    return std::lround(targetFrames) == length ? 1.0 : length / targetFrames;
}

PerformanceLooper::Frame PerformanceLooper::playbackFrame(const std::vector<std::uint8_t>& banks) const noexcept
{
    const auto read = [&](int sample)
    {
        const auto page = static_cast<std::size_t>(sample / pageFrames);
        const auto offset = static_cast<std::size_t>(sample % pageFrames);
        const auto& frame = pages[page][banks[page]][offset];
        const auto gain = loopEdgeGain(sample, length, fade);
        return Frame { gain * frame[0], gain * frame[1] };
    };
    const auto index = static_cast<int>(cursor);
    const auto frame = read(index);
    const auto fraction = static_cast<float>(cursor - index);
    if (fraction == 0.0f)
        return frame;

    const auto next = read(index + 1 == length ? 0 : index + 1);
    return { std::lerp(frame[0], next[0], fraction), std::lerp(frame[1], next[1], fraction) };
}

PerformanceLooper::Frame& PerformanceLooper::editFrame(int sample) noexcept
{
    const auto page = static_cast<std::size_t>(sample / pageFrames);
    const auto offset = static_cast<std::size_t>(sample % pageFrames);
    auto& bank = activeBanks[page];
    if (bank == alternateBanks[page])
    {
        const auto next = static_cast<std::uint8_t>(1 - bank);
        pages[page][next] = pages[page][bank];
        bank = next;
    }
    return pages[page][bank][offset];
}

void PerformanceLooper::publish() noexcept
{
    displayed.publish({ state, sampleRate, length, static_cast<int>(cursor), capacity,
                         history == OverdubHistory::applied, history == OverdubHistory::undone,
                         recordingLimit, queuedEnd, capturedBars, speed });
}

bool PerformanceLooper::process(float* left, float* right, int frames, bool monitor, double bpm, Command timedCommand) noexcept
{
    if (state == State::unavailable || left == nullptr || frames <= 0)
        return false;

    const auto previous = state;
    const auto previousSpeed = speed;
    auto holdsStorage = editing();
    const auto command = receiveCommand(holdsStorage, timedCommand);
    const auto completeBlock = [&](bool changed)
    {
        if (holdsStorage && !editing())
            storageUse.store(StorageUse::idle, std::memory_order_release);
        if (changed || state != previous || command != Command::none || speed != previousSpeed)
            publish();
    };
    if (!monitor)
    {
        // A saved-take audition owns the monitor. Keep any captured loop stopped.
        stop();
        if (command == Command::clear || command == Command::undo || command == Command::redo)
            apply(command, bpm);
        speed = speedAtTempo(bpm);
        completeBlock(false);
        return false;
    }

    const auto historyChanged = apply(command, bpm);
    int offset = 0;
    if (state == State::recording)
    {
        const auto end = queuedEnd > 0 ? queuedEnd : recordingLimit;
        offset = std::min(frames, end - length);
        for (int i = 0; i < offset; ++i)
        {
            const auto sample = length + i;
            pages[static_cast<std::size_t>(sample / pageFrames)][0][static_cast<std::size_t>(sample % pageFrames)] =
                { left[i], right != nullptr ? right[i] : left[i] };
        }
        length += offset;
        if (length == end)
            play();
    }

    speed = speedAtTempo(bpm);
    const auto overdubbing = state == State::overdubbing;
    const auto renderingLoop = (state == State::playing || overdubbing) && offset < frames;
    bool mixed = false;
    if (renderingLoop)
    {
        loopGain.target = playbackGain();
        mixed = loopGain.current > 0.0f || loopGain.target > 0.0f;
        const auto transitionFrames = historyChanged ? std::min(fade, frames) : 0;
        for (int i = offset; i < frames; ++i)
        {
            auto frame = mixed ? playbackFrame(activeBanks) : Frame {};
            if (overdubbing)
            {
                // Monitor the old loop plus the live input exactly once, then store their sum.
                auto& stored = editFrame(static_cast<int>(cursor));
                stored[0] += left[i];
                stored[1] += right != nullptr ? right[i] : left[i];
            }
            if (mixed)
            {
                if (i < transitionFrames)
                {
                    const auto previousFrame = playbackFrame(alternateBanks);
                    const auto mix = static_cast<float>(i + 1) / static_cast<float>(transitionFrames);
                    frame = { std::lerp(previousFrame[0], frame[0], mix), std::lerp(previousFrame[1], frame[1], mix) };
                }
                const auto gain = loopGain.next();
                const auto loopLeft = right != nullptr ? frame[0] : 0.5f * (frame[0] + frame[1]);
                left[i] = std::clamp(left[i] + gain * loopLeft, -1.0f, 1.0f);
                if (right != nullptr)
                    right[i] = std::clamp(right[i] + gain * frame[1], -1.0f, 1.0f);
            }
            cursor += speed;
            if (cursor >= length)
                cursor -= length;
        }
    }
    completeBlock(offset > 0 || renderingLoop);
    return mixed;
}
} // namespace cyfrin
