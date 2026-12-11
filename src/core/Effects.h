#pragma once

#include "core/Convolver.h"
#include "core/Preset.h"

#include <array>
#include <span>
#include <vector>

namespace cyfrin
{
using Stereo = std::array<float, 2>;

float dbToGain(float decibels) noexcept;
float timeCoefficient(float milliseconds, double rate) noexcept;
float lowpassCoefficient(float frequency, double rate) noexcept;
float keepNormal(float sample) noexcept;

struct Smoother
{
    void setImmediate(float value) noexcept { current = target = value; }
    float next() noexcept;
    float current = 0, target = 0, coefficient = 0.005f;
};

struct OnePole
{
    float process(float input, float coefficient) noexcept;
    float value = 0;
};

class DelayLine
{
public:
    void prepare(std::size_t capacity);
    void reset() noexcept;
    float read(float delay) const noexcept;
    void push(float input) noexcept;
private:
    std::vector<float> data;
    std::size_t position = 0;
};

class Dynamics
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values) noexcept;
    Stereo gate(Stereo samples) noexcept;
    Stereo compress(Stereo samples) noexcept;
private:
    double rate = 48000;
    float gateEnvelope = 0, gateGain = 0, gateAttack = 0, gateRelease = 0, gateThreshold = 0;
    float compressorEnvelope = 0, compressorAttack = 0, compressorRelease = 0;
    float thresholdDb = 0, ratio = 1, makeup = 1;
    Smoother compressorGain;
};

class Nonlinear
{
public:
    static constexpr std::size_t latency = 6;
    void prepare(double rate, bool amplifier) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;
private:
    static constexpr std::size_t taps = 49;
    struct Channel
    {
        std::array<float, taps> history {};
        std::size_t cursor = 0;
        OnePole dc, low, high, tone, sag;
        float previous = 0;
    };
    std::array<float, taps> kernel {};
    std::array<Channel, 2> channels {};
    Smoother gain, bass, middle, treble, presence, sag, level, tone;
    double rate = 48000;
    float dcCoeff = 0, lowCoeff = 0, highCoeff = 0, sagCoeff = 0, guitarCut = 0;
    bool amplifier = false;
};

class Cabinet
{
public:
    void prepare(double rate, std::span<const float> impulse);
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;
private:
    std::array<Convolver, 2> convolvers;
    std::array<OnePole, 2> low, high;
    Smoother lowCoefficient, highCoefficient;
    double rate = 48000;
};

class Equalizer
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;
private:
    std::array<Smoother, 5> coefficients;
    Stereo first {}, second {};
    double rate = 48000;
};

class StereoEcho
{
public:
    void prepare(double rate);
    void configure(const Values& values, double bpm, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;
private:
    std::array<DelayLine, 2> lines;
    std::array<OnePole, 2> feedbackLow, feedbackHigh;
    float lowCoefficient = 0, highCoefficient = 0;
    Smoother time, feedback, mix;
    double rate = 48000;
};

class Hall
{
public:
    void prepare(double rate);
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;
private:
    std::array<DelayLine, 8> lines;
    std::array<DelayLine, 4> diffusers;
    std::array<DelayLine, 2> predelay;
    std::array<OnePole, 8> damping, dc;
    std::array<float, 8> lengths {};
    std::array<float, 4> diffuserLengths {};
    std::array<Smoother, 8> decay;
    Smoother dampingCoefficient, mix;
    float lowCoefficient = 0;
    double rate = 48000;
};
} // namespace cyfrin
