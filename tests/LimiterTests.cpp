#include "TruePeakMeter.hpp"

#include "dsp/DspDefaults.h"
#include "dsp/GainEnvelope.h"
#include "dsp/Limiter.h"
#include "dsp/LookaheadBuffer.h"
#include "dsp/Oversampler.h"
#include "dsp/PeakDetector.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

namespace
{

float dbToGain(float db)
{
    return juce::Decibels::decibelsToGain(db);
}

float gainToDb(float gain)
{
    return juce::Decibels::gainToDecibels(std::max(gain, 1.0e-12f));
}

std::vector<float> sine(int sampleCount, double sampleRate, double frequency, float amplitude, double phase = 0.0)
{
    std::vector<float> samples(static_cast<std::size_t>(sampleCount));
    const double pi = 3.14159265358979323846;
    for (int index = 0; index < sampleCount; ++index)
    {
        const double angle = 2.0 * pi * frequency * static_cast<double>(index) / sampleRate + phase;
        samples[static_cast<std::size_t>(index)] = amplitude * static_cast<float>(std::sin(angle));
    }
    return samples;
}

std::vector<float> quarterNyquist(int sampleCount, float amplitude)
{
    std::vector<float> samples(static_cast<std::size_t>(sampleCount));
    constexpr float pi = 3.14159265358979323846f;
    for (int index = 0; index < sampleCount; ++index)
        samples[static_cast<std::size_t>(index)] = amplitude * std::sin(0.5f * pi * static_cast<float>(index) + 0.25f * pi);
    return samples;
}

float maxAbs(const std::vector<float>& samples, int begin, int end)
{
    float peak = 0.0f;
    const int last = std::min(end, static_cast<int>(samples.size()));
    for (int index = std::max(0, begin); index < last; ++index)
        peak = std::max(peak, std::abs(samples[static_cast<std::size_t>(index)]));
    return peak;
}

int argMaxAbs(const std::vector<float>& samples)
{
    int best = 0;
    float peak = -1.0f;
    for (int index = 0; index < static_cast<int>(samples.size()); ++index)
    {
        const float magnitude = std::abs(samples[static_cast<std::size_t>(index)]);
        if (magnitude > peak)
        {
            peak = magnitude;
            best = index;
        }
    }
    return best;
}

peakguard::Limiter makeLimiter(double sampleRate, int channels, float ceilingDb)
{
    peakguard::Limiter limiter;
    limiter.prepare(sampleRate, 512, channels);
    limiter.setCeilingDb(ceilingDb, false);
    return limiter;
}

std::vector<std::vector<float>> render(peakguard::Limiter& limiter,
                                       const std::vector<std::vector<float>>& input,
                                       int blockSize)
{
    const int channels = static_cast<int>(input.size());
    const int sampleCount = channels == 0 ? 0 : static_cast<int>(input[0].size());
    std::vector<std::vector<float>> output(static_cast<std::size_t>(channels),
                                           std::vector<float>(static_cast<std::size_t>(sampleCount), 0.0f));

    int offset = 0;
    while (offset < sampleCount)
    {
        const int count = std::min(std::max(1, blockSize), sampleCount - offset);
        juce::AudioBuffer<float> buffer(channels, count);
        for (int channel = 0; channel < channels; ++channel)
            for (int index = 0; index < count; ++index)
                buffer.setSample(channel, index, input[static_cast<std::size_t>(channel)][static_cast<std::size_t>(offset + index)]);

        limiter.process(buffer);

        for (int channel = 0; channel < channels; ++channel)
            for (int index = 0; index < count; ++index)
                output[static_cast<std::size_t>(channel)][static_cast<std::size_t>(offset + index)] =
                    buffer.getSample(channel, index);

        offset += count;
    }

    return output;
}

void requireDelayedIdentity(const std::vector<float>& output, const std::vector<float>& input, int latency)
{
    REQUIRE(output.size() == input.size());
    for (int index = 0; index < latency; ++index)
        REQUIRE(output[static_cast<std::size_t>(index)] == 0.0f);

    for (int index = 0; index < static_cast<int>(input.size()) - latency; ++index)
        REQUIRE(output[static_cast<std::size_t>(index + latency)] == input[static_cast<std::size_t>(index)]);
}

float limitedLevel()
{
    return dbToGain(peakguard::DspDefaults::ceilingDb) * dbToGain(-peakguard::DspDefaults::limitingHeadroomDb);
}

std::vector<float> renderGains(peakguard::Limiter& limiter,
                               const std::vector<float>& input,
                               int blockSize,
                               std::vector<float>& output)
{
    output.assign(input.size(), 0.0f);
    std::vector<float> gains;
    gains.reserve(input.size() / static_cast<std::size_t>(std::max(1, blockSize)) + 1);

    int offset = 0;
    const int sampleCount = static_cast<int>(input.size());
    while (offset < sampleCount)
    {
        const int count = std::min(std::max(1, blockSize), sampleCount - offset);
        juce::AudioBuffer<float> buffer(1, count);
        for (int index = 0; index < count; ++index)
            buffer.setSample(0, index, input[static_cast<std::size_t>(offset + index)]);

        limiter.process(buffer);
        for (int index = 0; index < count; ++index)
            output[static_cast<std::size_t>(offset + index)] = buffer.getSample(0, index);

        gains.push_back(limiter.getCurrentGain());
        offset += count;
    }

    return gains;
}

} // namespace

TEST_CASE("oversampler reproduces DC and an on-grid impulse")
{
    peakguard::Oversampler oversampler;
    oversampler.prepare(1);

    for (int index = 0; index < 48; ++index)
    {
        const float frame = 0.5f;
        float upsampled[peakguard::Oversampler::factor];
        oversampler.processFrame(&frame, 1, upsampled);
        // Group delay is 16 samples; the full FIR history is longer than that.
        if (index < peakguard::Oversampler::filterTaps / peakguard::Oversampler::factor + 2)
            continue;

        for (float value : upsampled)
            REQUIRE(value == Catch::Approx(0.5f).margin(1.0e-5f));
    }

    oversampler.reset();
    float best = 0.0f;
    int bestIndex = -1;
    for (int index = 0; index < 64; ++index)
    {
        const float frame = index == 0 ? 1.0f : 0.0f;
        float upsampled[peakguard::Oversampler::factor];
        oversampler.processFrame(&frame, 1, upsampled);
        if (upsampled[0] > best)
        {
            best = upsampled[0];
            bestIndex = index;
        }
    }

    REQUIRE(bestIndex == peakguard::Oversampler::latencySamples);
    REQUIRE(best == Catch::Approx(1.0f).margin(1.0e-4f));
}

TEST_CASE("peak detector keeps a sliding maximum")
{
    peakguard::PeakDetector detector;
    detector.prepare(3);
    REQUIRE(detector.push(0.2f) == Catch::Approx(0.2f));
    REQUIRE(detector.push(0.5f) == Catch::Approx(0.5f));
    REQUIRE(detector.push(0.1f) == Catch::Approx(0.5f));
    REQUIRE(detector.push(0.1f) == Catch::Approx(0.5f));
    REQUIRE(detector.push(0.1f) == Catch::Approx(0.1f));
}

TEST_CASE("lookahead buffer delays by an integer number of samples")
{
    peakguard::LookaheadBuffer delay;
    delay.prepare(1, 4);
    delay.setDelaySamples(4);

    for (int index = 0; index < 4; ++index)
    {
        const float sample = static_cast<float>(index + 1);
        float delayed = -1.0f;
        delay.pushFrame(&sample, &delayed, 1);
        REQUIRE(delayed == 0.0f);
    }

    const float sample = 5.0f;
    float delayed = 0.0f;
    delay.pushFrame(&sample, &delayed, 1);
    REQUIRE(delayed == 1.0f);
}

TEST_CASE("gain envelope attacks in decibels and releases near 200 ms")
{
    peakguard::GainEnvelope envelope;
    envelope.prepare(48000.0);
    envelope.setAttackMs(peakguard::DspDefaults::attackMs);
    envelope.setReleaseMs(200.0f);

    REQUIRE(envelope.process(1.0f) == 1.0f);

    for (int index = 0; index < static_cast<int>(0.002 * 48000.0); ++index)
        envelope.process(0.1f);
    REQUIRE(envelope.getCurrentGain() < 0.2f);

    const float afterAttack = envelope.getCurrentGain();
    for (int index = 0; index < static_cast<int>(0.020 * 48000.0); ++index)
        envelope.process(1.0f);
    // A short release must not rush back toward unity.
    REQUIRE(envelope.getCurrentGain() < 0.35f);
    REQUIRE(envelope.getCurrentGain() > afterAttack);

    for (int index = 0; index < static_cast<int>(0.180 * 48000.0); ++index)
        envelope.process(1.0f);

    // About one 200 ms time constant, measured in decibels, so halfway is near -10 dB.
    const float recoveredDb = gainToDb(envelope.getCurrentGain());
    REQUIRE(recoveredDb > -12.0f);
    REQUIRE(recoveredDb < -4.0f);
}

TEST_CASE("signal below the ceiling remains unchanged")
{
    constexpr double sampleRate = 48000.0;
    auto limiter = makeLimiter(sampleRate, 2, -23.0f);
    const auto left = sine(12000, sampleRate, 440.0, dbToGain(-35.0f));
    const auto right = sine(12000, sampleRate, 1000.0, dbToGain(-30.0f), 0.3);
    const auto output = render(limiter, { left, right }, 128);

    requireDelayedIdentity(output[0], left, limiter.getLatencySamples());
    requireDelayedIdentity(output[1], right, limiter.getLatencySamples());
    REQUIRE(maxAbs(output[0], 0, 12000) == Catch::Approx(maxAbs(left, 0, 12000)).margin(0.0f));
}

TEST_CASE("signal exactly at the ceiling remains unchanged")
{
    constexpr double sampleRate = 48000.0;
    auto limiter = makeLimiter(sampleRate, 1, -23.0f);
    // A sine starts at zero, so its onset is not a step. Its crest is the ceiling.
    const auto input = sine(static_cast<int>(sampleRate), sampleRate, 1000.0, dbToGain(-23.0f));
    const auto output = render(limiter, { input }, 128);
    requireDelayedIdentity(output[0], input, limiter.getLatencySamples());
}

TEST_CASE("signal above the ceiling is attenuated")
{
    constexpr double sampleRate = 48000.0;
    auto limiter = makeLimiter(sampleRate, 1, -23.0f);
    const auto input = sine(static_cast<int>(sampleRate), sampleRate, 1000.0, dbToGain(-15.0f));
    const auto output = render(limiter, { input }, 256);
    const int settle = limiter.getLatencySamples() + static_cast<int>(0.05 * sampleRate);
    const float peak = maxAbs(output[0], 0, static_cast<int>(output[0].size()));
    const float settled = maxAbs(output[0], settle, static_cast<int>(output[0].size()));
    const float ceiling = dbToGain(-23.0f);

    INFO("entire peak " << gainToDb(peak) << " dBFS, settled peak " << gainToDb(settled) << " dBFS");
    REQUIRE(peak <= ceiling * dbToGain(0.15f));
    REQUIRE(settled <= ceiling * dbToGain(0.05f));
    REQUIRE(settled >= ceiling * dbToGain(-0.6f));
    REQUIRE(settled < maxAbs(input, 0, static_cast<int>(input.size())));
}

TEST_CASE("maximum input amplitude is held near the ceiling")
{
    constexpr double sampleRate = 48000.0;
    auto limiter = makeLimiter(sampleRate, 1, -23.0f);
    const std::vector<float> input(static_cast<std::size_t>(sampleRate * 2.0), 1.0f);
    const auto output = render(limiter, { input }, 128);
    const int settle = limiter.getLatencySamples() + static_cast<int>(1.2 * sampleRate);
    const float settled = maxAbs(output[0], settle, static_cast<int>(output[0].size()));
    float lowest = 10.0f;
    for (int index = settle; index < static_cast<int>(output[0].size()); ++index)
        lowest = std::min(lowest, std::abs(output[0][static_cast<std::size_t>(index)]));

    INFO("settled " << gainToDb(settled) << " dBFS");
    REQUIRE(settled == Catch::Approx(limitedLevel()).margin(limitedLevel() * 0.02f));
    REQUIRE(lowest == Catch::Approx(limitedLevel()).margin(limitedLevel() * 0.02f));
    REQUIRE(maxAbs(output[0], 0, static_cast<int>(output[0].size())) <= dbToGain(-23.0f) * dbToGain(0.15f));
}

TEST_CASE("stereo channels share one gain")
{
    constexpr double sampleRate = 48000.0;
    auto limiter = makeLimiter(sampleRate, 2, -23.0f);
    const int count = 24000;
    const auto left = sine(count, sampleRate, 220.0, dbToGain(-6.0f));
    const auto right = sine(count, sampleRate, 880.0, dbToGain(-30.0f), 0.4);
    const auto output = render(limiter, { left, right }, 192);
    const int latency = limiter.getLatencySamples();
    const int settle = latency + 4000;

    for (int index = settle; index < count; index += 17)
    {
        const float inputLeft = left[static_cast<std::size_t>(index - latency)];
        const float inputRight = right[static_cast<std::size_t>(index - latency)];
        if (std::abs(inputLeft) < 1.0e-3f || std::abs(inputRight) < 1.0e-4f)
            continue;

        const float gainLeft = output[0][static_cast<std::size_t>(index)] / inputLeft;
        const float gainRight = output[1][static_cast<std::size_t>(index)] / inputRight;
        REQUIRE(gainLeft == Catch::Approx(gainRight).margin(1.0e-4f));
        REQUIRE(gainLeft <= 1.0f);
    }

    const float leftPeak = maxAbs(output[0], settle, count);
    INFO("linked left peak " << gainToDb(leftPeak) << " dBFS");
    REQUIRE(leftPeak == Catch::Approx(limitedLevel()).margin(limitedLevel() * 0.05f));
    REQUIRE(maxAbs(output[1], settle, count) < dbToGain(-30.0f));
}

TEST_CASE("mono processing matches a duplicated stereo signal")
{
    constexpr double sampleRate = 44100.0;
    const auto signal = sine(16000, sampleRate, 500.0, dbToGain(-10.0f));
    auto mono = makeLimiter(sampleRate, 1, -23.0f);
    auto stereo = makeLimiter(sampleRate, 2, -23.0f);
    const auto monoOutput = render(mono, { signal }, 100);
    const auto stereoOutput = render(stereo, { signal, signal }, 100);

    REQUIRE(monoOutput[0] == stereoOutput[0]);
    REQUIRE(stereoOutput[0] == stereoOutput[1]);
    REQUIRE(maxAbs(monoOutput[0], mono.getLatencySamples() + 2000, 16000) <= dbToGain(-23.0f) * dbToGain(0.15f));
}

TEST_CASE("limiter behaviour holds across sample rates")
{
    for (double sampleRate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        auto limiter = makeLimiter(sampleRate, 1, -23.0f);
        const int count = static_cast<int>(sampleRate * 0.25);
        const auto input = sine(count, sampleRate, 1000.0, dbToGain(-5.0f));
        const auto output = render(limiter, { input }, 256);
        const int settle = limiter.getLatencySamples() + static_cast<int>(0.05 * sampleRate);
        const float settled = maxAbs(output[0], settle, count);
        INFO("sample rate " << sampleRate << " settled " << gainToDb(settled));
        REQUIRE(settled <= dbToGain(-23.0f) * dbToGain(0.1f));
        REQUIRE(settled >= dbToGain(-23.0f) * dbToGain(-0.7f));
    }
}

TEST_CASE("block size does not change the output")
{
    constexpr double sampleRate = 48000.0;
    const auto input = sine(9000, sampleRate, 1500.0, dbToGain(-12.0f), 0.2);

    auto referenceLimiter = makeLimiter(sampleRate, 1, -23.0f);
    const auto reference = render(referenceLimiter, { input }, 64);

    for (int blockSize : { 1, 32, 127, 513, 2048 })
    {
        auto limiter = makeLimiter(sampleRate, 1, -23.0f);
        const auto output = render(limiter, { input }, blockSize);
        REQUIRE(output[0] == reference[0]);
    }
}

TEST_CASE("fast transients are caught and the release lets quiet audio return")
{
    constexpr double sampleRate = 48000.0;
    constexpr int count = 96000;
    constexpr int impulseAt = 8000;
    std::vector<float> input(static_cast<std::size_t>(count));
    const double pi = 3.14159265358979323846;
    for (int index = 0; index < count; ++index)
        input[static_cast<std::size_t>(index)] =
            dbToGain(-36.0f) * static_cast<float>(std::sin(2.0 * pi * 300.0 * index / sampleRate));
    input[static_cast<std::size_t>(impulseAt)] = 1.0f;

    auto limiter = makeLimiter(sampleRate, 1, -23.0f);
    const auto output = render(limiter, { input }, 256);
    const int latency = limiter.getLatencySamples();

    // Samples more than a lookahead before the impulse have not reached the detector yet.
    for (int index = latency; index < impulseAt; ++index)
        REQUIRE(output[0][static_cast<std::size_t>(index)] == input[static_cast<std::size_t>(index - latency)]);

    const float impulseOut = std::abs(output[0][static_cast<std::size_t>(impulseAt + latency)]);
    INFO("impulse out " << gainToDb(impulseOut) << " dBFS");
    REQUIRE(impulseOut == Catch::Approx(limitedLevel()).margin(limitedLevel() * 0.08f));
    REQUIRE(maxAbs(output[0], 0, count) <= dbToGain(-23.0f) * dbToGain(0.2f));

    const auto gainAt = [&](int outputIndex) {
        const int inputIndex = outputIndex - latency;
        const float source = input[static_cast<std::size_t>(inputIndex)];
        if (std::abs(source) < dbToGain(-36.0f) * 0.5f)
            return -1.0f;
        return output[0][static_cast<std::size_t>(outputIndex)] / source;
    };

    float earlyRelease = -1.0f;
    for (int index = impulseAt + latency + 800; index < impulseAt + latency + 1600; ++index)
    {
        earlyRelease = gainAt(index);
        if (earlyRelease > 0.0f)
            break;
    }
    REQUIRE(earlyRelease > 0.0f);
    REQUIRE(earlyRelease < 0.5f);

    float recovered = -1.0f;
    const int recoveredAt = impulseAt + latency + static_cast<int>(1.0 * sampleRate);
    for (int index = recoveredAt; index < recoveredAt + 400; ++index)
    {
        recovered = gainAt(index);
        if (recovered > 0.0f)
            break;
    }
    REQUIRE(recovered > 0.95f);
    REQUIRE(recovered <= 1.0f);
}

TEST_CASE("lookahead latency is reported and an impulse lands on that delay")
{
    constexpr double sampleRate = 48000.0;
    auto limiter = makeLimiter(sampleRate, 1, -23.0f);
    const int expected = static_cast<int>(std::lround(sampleRate * static_cast<double>(peakguard::DspDefaults::lookaheadMs) / 1000.0))
                         + peakguard::Oversampler::latencySamples;
    REQUIRE(limiter.getLatencySamples() == expected);

    std::vector<float> input(4000, 0.0f);
    input[500] = 1.0f;
    const auto output = render(limiter, { input }, 64);
    REQUIRE(argMaxAbs(output[0]) == 500 + expected);
}

TEST_CASE("true peak below the ceiling is not modified")
{
    const auto input = quarterNyquist(4096, dbToGain(-30.0f));
    const float samplePeak = maxAbs(input, 0, static_cast<int>(input.size()));
    const float truePeak = measureTruePeak(input);
    REQUIRE(gainToDb(samplePeak) < -23.0f);
    REQUIRE(truePeak == Catch::Approx(dbToGain(-30.0f)).margin(dbToGain(-30.0f) * 0.03f));
    REQUIRE(truePeak < dbToGain(-23.0f));

    auto limiter = makeLimiter(48000.0, 1, -23.0f);
    const auto output = render(limiter, { input }, 128);
    requireDelayedIdentity(output[0], input, limiter.getLatencySamples());
}

TEST_CASE("true peak above the ceiling is attenuated when samples stay under it")
{
    // fs/4 at 45 degrees: sample peak is 3.01 dB under the true peak.
    // True peak -20 dBFS, sample peak about -23.01 dBFS, ceiling -23 dBFS.
    const float amplitude = dbToGain(-20.0f);
    const auto input = quarterNyquist(8192, amplitude);
    const float samplePeak = maxAbs(input, 0, static_cast<int>(input.size()));
    const float truePeak = measureTruePeak(input);

    INFO("sample " << gainToDb(samplePeak) << " dBFS, true " << gainToDb(truePeak) << " dBFS");
    REQUIRE(samplePeak < dbToGain(-23.0f));
    REQUIRE(truePeak > dbToGain(-23.0f));
    REQUIRE(truePeak == Catch::Approx(amplitude).margin(amplitude * 0.03f));

    auto limiter = makeLimiter(48000.0, 1, -23.0f);
    const auto output = render(limiter, { input }, 256);
    const float outputTruePeak = measureTruePeak(output[0]);
    INFO("output true peak " << gainToDb(outputTruePeak) << " dBFS");
    REQUIRE(outputTruePeak < truePeak * dbToGain(-1.0f));
    REQUIRE(outputTruePeak <= dbToGain(-23.0f) * dbToGain(0.4f));
    REQUIRE(outputTruePeak >= dbToGain(-23.0f) * dbToGain(-1.0f));
}

TEST_CASE("the limiter never amplifies and rejects non-finite input")
{
    constexpr double sampleRate = 48000.0;
    auto quiet = makeLimiter(sampleRate, 1, -23.0f);
    const auto quietInput = sine(4000, sampleRate, 200.0, dbToGain(-40.0f));
    const auto quietOutput = render(quiet, { quietInput }, 32);
    requireDelayedIdentity(quietOutput[0], quietInput, quiet.getLatencySamples());

    auto hot = makeLimiter(sampleRate, 1, -23.0f);
    std::vector<float> input(2000, 0.0f);
    input[100] = std::numeric_limits<float>::quiet_NaN();
    input[101] = std::numeric_limits<float>::infinity();
    const auto output = render(hot, { input }, 16);
    for (float sample : output[0])
    {
        REQUIRE(std::isfinite(sample));
        REQUIRE(std::abs(sample) <= 1.0f);
    }
}

TEST_CASE("a sustained loud signal does not modulate the gain")
{
    constexpr double sampleRate = 48000.0;
    auto limiter = makeLimiter(sampleRate, 1, -23.0f);
    const auto input = sine(static_cast<int>(sampleRate), sampleRate, 1000.0, dbToGain(-6.0f));
    std::vector<float> output;
    const auto gains = renderGains(limiter, input, 64, output);
    const int settle = limiter.getLatencySamples() + static_cast<int>(0.2 * sampleRate);
    const int firstGain = settle / 64;

    float minimum = 2.0f;
    float maximum = 0.0f;
    for (int index = firstGain; index < static_cast<int>(gains.size()); ++index)
    {
        minimum = std::min(minimum, gains[static_cast<std::size_t>(index)]);
        maximum = std::max(maximum, gains[static_cast<std::size_t>(index)]);
        REQUIRE(gains[static_cast<std::size_t>(index)] <= 1.0f);
    }

    INFO("gain span " << gainToDb(maximum) - gainToDb(minimum) << " dB");
    REQUIRE(gainToDb(maximum) - gainToDb(minimum) < 0.2f);
    REQUIRE(maxAbs(output, settle, static_cast<int>(output.size())) <= dbToGain(-23.0f) * dbToGain(0.1f));
}

TEST_CASE("repeated transients release monotonically between peaks")
{
    constexpr double sampleRate = 48000.0;
    constexpr int count = 72000;
    const int impulses[] = { 9600, 24000, 38400, 52800 };
    std::vector<float> input(static_cast<std::size_t>(count));
    const double pi = 3.14159265358979323846;
    for (int index = 0; index < count; ++index)
        input[static_cast<std::size_t>(index)] =
            dbToGain(-40.0f) * static_cast<float>(std::sin(2.0 * pi * 220.0 * index / sampleRate));
    for (int impulse : impulses)
        input[static_cast<std::size_t>(impulse)] = 1.0f;

    auto limiter = makeLimiter(sampleRate, 1, -23.0f);
    std::vector<float> output;
    const auto gains = renderGains(limiter, input, 64, output);
    const int latency = limiter.getLatencySamples();

    REQUIRE(maxAbs(output, 0, count) <= dbToGain(-23.0f) * dbToGain(0.2f));

    for (int impulse = 0; impulse < 3; ++impulse)
    {
        const int releaseStart = (impulses[impulse] + latency + 1500) / 64;
        const int releaseEnd = impulses[impulse + 1] / 64;
        REQUIRE(releaseEnd > releaseStart + 2);
        for (int index = releaseStart + 1; index < releaseEnd; ++index)
        {
            REQUIRE(gains[static_cast<std::size_t>(index)] + 0.002f
                    >= gains[static_cast<std::size_t>(index - 1)]);
            REQUIRE(gains[static_cast<std::size_t>(index)] <= 1.0f);
        }
    }
}

TEST_CASE("loud to quiet audio releases without a second dip")
{
    constexpr double sampleRate = 48000.0;
    constexpr int count = 96000;
    constexpr int split = 24000;
    std::vector<float> input = sine(count, sampleRate, 440.0, dbToGain(-40.0f));
    for (int index = 0; index < split; ++index)
        input[static_cast<std::size_t>(index)] = dbToGain(-6.0f) * std::sin(2.0f * 3.14159265f * 440.0f * static_cast<float>(index) / 48000.0f);

    auto limiter = makeLimiter(sampleRate, 1, -23.0f);
    std::vector<float> output;
    const auto gains = renderGains(limiter, input, 128, output);
    const int releaseStart = (split + limiter.getLatencySamples() + 2000) / 128;
    const int releaseEnd = static_cast<int>(gains.size()) - 1;

    for (int index = releaseStart + 1; index < releaseEnd; ++index)
        REQUIRE(gains[static_cast<std::size_t>(index)] + 0.003f >= gains[static_cast<std::size_t>(index - 1)]);

    REQUIRE(gains.back() > 0.9f);
    REQUIRE(maxAbs(output, 0, count) <= dbToGain(-23.0f) * dbToGain(0.15f));
}

TEST_CASE("quiet to loud audio stays transparent until the peak and then holds the ceiling")
{
    constexpr double sampleRate = 48000.0;
    constexpr int count = 48000;
    constexpr int split = 16000;
    std::vector<float> input = sine(count, sampleRate, 1000.0, dbToGain(-36.0f));
    for (int index = split; index < count; ++index)
        input[static_cast<std::size_t>(index)] = dbToGain(-8.0f) * std::sin(2.0f * 3.14159265f * 1000.0f * static_cast<float>(index) / 48000.0f);

    auto limiter = makeLimiter(sampleRate, 1, -23.0f);
    const auto output = render(limiter, { input }, 128);
    const int latency = limiter.getLatencySamples();

    for (int index = latency; index < split; ++index)
        REQUIRE(output[0][static_cast<std::size_t>(index)] == input[static_cast<std::size_t>(index - latency)]);

    const int settle = split + latency + static_cast<int>(0.05 * sampleRate);
    const float settled = maxAbs(output[0], settle, count);
    REQUIRE(settled <= dbToGain(-23.0f) * dbToGain(0.1f));
    REQUIRE(settled >= dbToGain(-23.0f) * dbToGain(-0.7f));
    REQUIRE(maxAbs(output[0], 0, count) <= dbToGain(-23.0f) * dbToGain(0.15f));
}

TEST_CASE("a shorter release recovers sooner without lifting the ceiling")
{
    constexpr double sampleRate = 48000.0;
    constexpr int count = 24000;
    constexpr int impulseAt = 4000;
    std::vector<float> input(static_cast<std::size_t>(count), 0.0f);
    for (int index = 0; index < count; ++index)
        input[static_cast<std::size_t>(index)] = dbToGain(-36.0f);
    input[static_cast<std::size_t>(impulseAt)] = 1.0f;

    auto slow = makeLimiter(sampleRate, 1, -23.0f);
    slow.setReleaseMs(400.0f);
    auto fast = makeLimiter(sampleRate, 1, -23.0f);
    fast.setReleaseMs(40.0f);

    std::vector<float> slowOutput;
    std::vector<float> fastOutput;
    const auto slowGains = renderGains(slow, input, 64, slowOutput);
    const auto fastGains = renderGains(fast, input, 64, fastOutput);
    const int probe = (impulseAt + slow.getLatencySamples() + static_cast<int>(0.08 * sampleRate)) / 64;

    REQUIRE(fastGains[static_cast<std::size_t>(probe)] > slowGains[static_cast<std::size_t>(probe)] + 0.1f);
    REQUIRE(maxAbs(slowOutput, 0, count) <= dbToGain(-23.0f) * dbToGain(0.2f));
    REQUIRE(maxAbs(fastOutput, 0, count) <= dbToGain(-23.0f) * dbToGain(0.2f));
    REQUIRE(std::abs(slowOutput[static_cast<std::size_t>(impulseAt + slow.getLatencySamples())])
            == Catch::Approx(limitedLevel()).margin(limitedLevel() * 0.1f));
}

TEST_CASE("each preset keeps a quiet signal identical and reports its own latency")
{
    constexpr double sampleRate = 48000.0;
    const auto input = sine(8000, sampleRate, 440.0, dbToGain(-30.0f));

    for (int index = 0; index < peakguard::limiterPresetCount; ++index)
    {
        auto limiter = makeLimiter(sampleRate, 1, -23.0f);
        limiter.setPresetIndex(index);
        const int expected = static_cast<int>(std::lround(sampleRate * static_cast<double>(peakguard::limiterPresets[index].lookaheadMs) / 1000.0))
                             + peakguard::Oversampler::latencySamples;
        REQUIRE(limiter.getLatencySamples() == expected);

        const auto output = render(limiter, { input }, 64);
        requireDelayedIdentity(output[0], input, expected);
    }
}

TEST_CASE("fast and smooth presets hold a hot signal and recover at different speeds")
{
    constexpr double sampleRate = 48000.0;
    constexpr int count = 24000;
    constexpr int impulseAt = 4000;
    std::vector<float> input(static_cast<std::size_t>(count), dbToGain(-36.0f));
    input[static_cast<std::size_t>(impulseAt)] = 1.0f;

    auto smooth = makeLimiter(sampleRate, 1, -23.0f);
    smooth.setPresetIndex(1);
    auto fast = makeLimiter(sampleRate, 1, -23.0f);
    fast.setPresetIndex(3);

    std::vector<float> smoothOutput;
    std::vector<float> fastOutput;
    const auto smoothGains = renderGains(smooth, input, 64, smoothOutput);
    const auto fastGains = renderGains(fast, input, 64, fastOutput);
    const int smoothProbe = (impulseAt + smooth.getLatencySamples() + static_cast<int>(0.08 * sampleRate)) / 64;
    const int fastProbe = (impulseAt + fast.getLatencySamples() + static_cast<int>(0.08 * sampleRate)) / 64;

    REQUIRE(fastGains[static_cast<std::size_t>(fastProbe)] > smoothGains[static_cast<std::size_t>(smoothProbe)] + 0.1f);
    REQUIRE(maxAbs(smoothOutput, 0, count) <= dbToGain(-23.0f) * dbToGain(0.2f));
    REQUIRE(maxAbs(fastOutput, 0, count) <= dbToGain(-23.0f) * dbToGain(0.2f));
}
