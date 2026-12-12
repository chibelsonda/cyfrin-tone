#include "core/serialization/Wave.h"

#include "core/dsp/Convolver.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <numbers>
#include <stdexcept>
#include <string_view>

namespace cyfrin
{
namespace
{
using Byte = unsigned char;

std::uint32_t u32(const Byte* data)
{
    return static_cast<std::uint32_t>(data[0]) | (static_cast<std::uint32_t>(data[1]) << 8u)
         | (static_cast<std::uint32_t>(data[2]) << 16u) | (static_cast<std::uint32_t>(data[3]) << 24u);
}
unsigned u16(const Byte* data) { return data[0] | (static_cast<unsigned>(data[1]) << 8u); }

bool tag(const Byte* data, std::string_view expected)
{
    return std::equal(expected.begin(), expected.end(), data);
}

void put(std::ostream& output, std::uint32_t number, unsigned count)
{
    for (unsigned i = 0; i < count; ++i)
        output.put(static_cast<char>((number >> (8u * i)) & 255u));
}

float sample(const Byte* data, unsigned bits, unsigned format)
{
    if (format == 3)
        return std::bit_cast<float>(u32(data));
    if (bits == 16)
        return static_cast<float>(std::bit_cast<std::int16_t>(static_cast<std::uint16_t>(u16(data)))) / 32768.0f;
    if (bits == 24)
    {
        auto raw = u16(data) | (static_cast<std::uint32_t>(data[2]) << 16u);
        if ((raw & 0x800000u) != 0)
            raw |= 0xff000000u;
        return static_cast<float>(std::bit_cast<std::int32_t>(raw)) / 8388608.0f;
    }
    return static_cast<float>(std::bit_cast<std::int32_t>(u32(data))) / 2147483648.0f;
}
} // namespace

Wave readWave(const std::filesystem::path& path, std::size_t maximumFrames, std::size_t maximumBytes)
{
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    const auto length = input.tellg();
    if (length < 12 || static_cast<std::uintmax_t>(length) > maximumBytes)
        throw std::runtime_error("WAV is unreadable or exceeds the file size limit");
    std::vector<Byte> bytes(static_cast<std::size_t>(length));
    input.seekg(0);
    if (!input.read(reinterpret_cast<char*>(bytes.data()), length))
        throw std::runtime_error("Could not read WAV data");

    if (!tag(bytes.data(), "RIFF") || !tag(bytes.data() + 8, "WAVE"))
        throw std::runtime_error("Expected a little-endian RIFF/WAVE file");
    const auto end = static_cast<std::size_t>(u32(bytes.data() + 4)) + 8u;
    if (end > bytes.size() || end < 12)
        throw std::runtime_error("Invalid WAV container size");
    unsigned format = 0, channels = 0, rate = 0, bits = 0, align = 0;
    const Byte* data = nullptr;
    std::size_t dataBytes = 0;
    for (std::size_t offset = 12; offset < end;)
    {
        if (end - offset < 8)
            throw std::runtime_error("Incomplete WAV chunk header");
        const auto* chunk = bytes.data() + offset;
        const auto size = static_cast<std::size_t>(u32(chunk + 4));
        offset += 8;
        if (size + (size & 1u) > end - offset)
            throw std::runtime_error("Truncated WAV chunk");
        if (tag(chunk, "fmt "))
        {
            if (size < 16 || format != 0)
                throw std::runtime_error("Invalid WAV format chunk");
            const auto* fmt = bytes.data() + offset;
            format = u16(fmt);
            channels = u16(fmt + 2);
            rate = u32(fmt + 4);
            align = u16(fmt + 12);
            bits = u16(fmt + 14);
            if (format == 0xfffe)
            {
                constexpr std::array<Byte, 14> guidSuffix { 0, 0, 0, 0, 0x10, 0, 0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71 };
                if (size < 40 || u16(fmt + 16) < 22 || u16(fmt + 18) != bits
                    || !std::equal(guidSuffix.begin(), guidSuffix.end(), fmt + 26))
                    throw std::runtime_error("Unsupported extensible WAV encoding");
                format = u16(fmt + 24);
            }
        }
        if (tag(chunk, "data"))
        {
            if (data != nullptr)
                throw std::runtime_error("Multiple WAV data chunks");
            data = bytes.data() + offset;
            dataBytes = size;
        }
        offset += size + (size & 1u);
    }
    const auto validFormat = (format == 1 && (bits == 16 || bits == 24 || bits == 32)) || (format == 3 && bits == 32);
    if (!validFormat || channels < 1 || channels > 2 || rate < 22050 || rate > 192000
        || align != channels * (bits / 8) || data == nullptr || dataBytes % align != 0)
        throw std::runtime_error("Expected mono or stereo PCM16/24/32 or float32 WAV at 22.05–192 kHz");
    const auto frames = dataBytes / align;
    if (frames == 0 || frames > maximumFrames)
        throw std::runtime_error("WAV duration is outside the supported range");

    Wave audio { rate, std::vector<float>(frames), {} };
    if (channels == 2)
        audio.right.resize(frames);
    for (std::size_t i = 0; i < frames; ++i)
    {
        const auto left = sample(data + i * align, bits, format);
        const auto right = channels == 2 ? sample(data + i * align + bits / 8, bits, format) : left;
        if (!std::isfinite(left) || !std::isfinite(right) || std::abs(left) > 32 || std::abs(right) > 32)
            throw std::runtime_error("WAV contains invalid floating-point samples");
        audio.left[i] = left;
        if (channels == 2)
            audio.right[i] = right;
    }
    return audio;
}

void writeWave(const std::filesystem::path& path, const Wave& audio)
{
    const auto channels = audio.right.empty() ? 1u : 2u;
    if (audio.left.empty() || audio.rate < 22050 || audio.rate > 192000
        || (channels == 2 && audio.left.size() != audio.right.size())
        || audio.left.size() > (0xffffffffu - 48u) / (4u * channels))
        throw std::runtime_error("Cannot write invalid or oversized WAV data");
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output)
        throw std::runtime_error("Could not open WAV output");
    const auto bytes = static_cast<std::uint32_t>(audio.left.size() * 4u * channels);
    output.write("RIFF", 4);
    put(output, 48 + bytes, 4);
    output.write("WAVEfmt ", 8);
    put(output, 16, 4);
    put(output, 3, 2);
    put(output, channels, 2);
    put(output, audio.rate, 4);
    put(output, audio.rate * channels * 4, 4);
    put(output, channels * 4, 2);
    put(output, 32, 2);
    output.write("fact", 4);
    put(output, 4, 4);
    put(output, static_cast<std::uint32_t>(audio.left.size()), 4);
    output.write("data", 4);
    put(output, bytes, 4);
    for (std::size_t i = 0; i < audio.left.size(); ++i)
    {
        put(output, std::bit_cast<std::uint32_t>(audio.left[i]), 4);
        if (channels == 2)
            put(output, std::bit_cast<std::uint32_t>(audio.right[i]), 4);
    }
    output.close();
    if (!output)
        throw std::runtime_error("Writing the WAV failed");
}

namespace
{
std::size_t impulseLength(const Wave& source, double targetRate, std::size_t maximumFrames, const char* limitMessage)
{
    if (source.rate < 22050 || source.rate > 192000 || !std::isfinite(targetRate)
        || targetRate < 22050 || targetRate > 192000 || source.left.empty()
        || (!source.right.empty() && source.left.size() != source.right.size()))
        throw std::runtime_error("Unsupported impulse response format");
    const auto requestedLength = std::ceil(static_cast<double>(source.left.size()) * (targetRate / source.rate));
    if (requestedLength > static_cast<double>(maximumFrames))
        throw std::runtime_error(limitMessage);
    return static_cast<std::size_t>(requestedLength);
}

template<class Sample>
std::vector<float> resampleImpulse(double ratio, std::size_t sourceLength, std::size_t length, Sample sampleAt)
{
    std::vector<float> output(length);
    const auto cutoff = std::min(1.0, ratio);
    constexpr int radius = 24;
    for (std::size_t i = 0; i < length; ++i)
    {
        const auto position = static_cast<double>(i) / ratio;
        const auto center = static_cast<int>(position);
        double total = 0;
        for (int j = std::max(0, center - radius); j <= center + radius && static_cast<std::size_t>(j) < sourceLength; ++j)
        {
            const auto distance = position - j;
            const auto phase = std::numbers::pi * distance * cutoff;
            const auto window = 0.5 + 0.5 * std::cos(std::numbers::pi * distance / (radius + 1));
            const auto input = sampleAt(static_cast<std::size_t>(j));
            total += input * (std::abs(phase) < 1.0e-10 ? 1.0 : std::sin(phase) / phase) * window;
        }
        output[i] = static_cast<float>(total * cutoff / ratio);
    }
    return output;
}

double absoluteSum(const std::vector<float>& response)
{
    double sum = 0;
    for (const auto sample : response)
        sum += std::abs(sample);
    return sum;
}

float impulseGain(double magnitude)
{
    if (!std::isfinite(magnitude) || magnitude < 1.0e-7)
        throw std::runtime_error("IR is silent or invalid");
    return magnitude > 6 ? static_cast<float>(6 / magnitude) : 1.0f;
}

void applyGain(std::vector<float>& response, float gain)
{
    for (auto& sample : response)
        sample *= gain;
}
std::vector<float> monoImpulse(const Wave& source, double targetRate, std::size_t length)
{
    auto output = resampleImpulse(targetRate / source.rate, source.left.size(), length, [&source](std::size_t frame)
    {
        return source.right.empty() ? source.left[frame] : 0.5f * (source.left[frame] + source.right[frame]);
    });
    applyGain(output, impulseGain(absoluteSum(output)));
    return output;
}
} // namespace

std::vector<float> prepareImpulse(const Wave& source, double targetRate)
{
    return monoImpulse(source, targetRate, impulseLength(source, targetRate, Convolver::maximumSamples,
        "IR exceeds the 8192-sample convolution limit at this sample rate"));
}

std::vector<float> prepareLimitedImpulse(const Wave& source, double targetRate, std::size_t frames, std::size_t limit)
{
    const auto length = impulseLength(source, targetRate, limit, "IR exceeds the convolution limit at this sample rate");
    return monoImpulse(source, targetRate, std::min(length, frames));
}

Wave prepareStereoImpulse(const Wave& source, double targetRate, std::size_t maximumFrames)
{
    const auto length = impulseLength(source, targetRate, maximumFrames, "Reverb IR exceeds the two-second limit");
    const auto ratio = targetRate / source.rate;
    const auto resample = [length, ratio](const std::vector<float>& channel)
    {
        return ratio == 1.0 || channel.empty() ? channel : resampleImpulse(ratio, channel.size(), length,
            [&channel](std::size_t frame) { return channel[frame]; });
    };
    Wave response { static_cast<unsigned>(std::lround(targetRate)), resample(source.left), resample(source.right) };
    const auto leftMagnitude = absoluteSum(response.left);
    const auto rightMagnitude = absoluteSum(response.right);
    if (!std::isfinite(leftMagnitude) || !std::isfinite(rightMagnitude))
        throw std::runtime_error("IR is silent or invalid");
    const auto gain = impulseGain(std::max(leftMagnitude, rightMagnitude));
    applyGain(response.left, gain);
    applyGain(response.right, gain);
    return response;
}
} // namespace cyfrin
