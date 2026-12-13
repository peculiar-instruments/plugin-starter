// REEL's own tests (Capsule.h and its blocks). Run them with ./Tests "[capsule]".

#include <Capsule.h>
#include <PluginProcessor.h>
#include <bit>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <map>
#include <vector>

namespace
{
using Catch::Approx;
namespace param = capsule::param;

bool isFinite (float value)
{
    // Inspect the exponent so the check still works with the template's Release fast-math flags.
    return (std::bit_cast<std::uint32_t> (value) & 0x7f800000u) != 0x7f800000u;
}

// Parameter values by table entry; anything not set reads its default.
struct Values
{
    std::map<const void*, float> set;

    float operator() (const params::FloatParameter& p) const { return find (&p, p.defaultValue); }
    float operator() (const params::SteppedParameter& p) const { return find (&p, static_cast<float> (p.defaultIndex)); }
    float operator() (const params::BoolParameter& p) const { return find (&p, p.defaultValue ? 1.0f : 0.0f); }

    float find (const void* p, float fallback) const
    {
        const auto it = set.find (p);
        return it == set.end() ? fallback : it->second;
    }
};

capsule::Settings defaults() { return capsule::Capsule::read (Values {}); }

// Only the tape: no grains, no dry, no age, flat filters, no wow, no feedback.
capsule::Settings cleanTape()
{
    auto s = defaults();
    s.dryWet = 100.0f;
    s.grainMix = 0.0f;
    s.ageDust = 0.0f;
    s.wowFlutter = 0.0f;
    s.feedback = 0.0f;
    s.lowCutHz = 20.0f;
    s.highCutHz = 20000.0f;
    s.tapeDriveDb = 0.0f;
    return s;
}

struct Stereo
{
    std::vector<float> left, right;

    explicit Stereo (std::size_t n = 0) : left (n, 0.0f), right (n, 0.0f) {}
    std::size_t size() const { return left.size(); }
};

Stereo noise (std::size_t n, float level, std::uint32_t seed = 7)
{
    capsule::dsp::Random random { seed };
    Stereo s (n);
    for (std::size_t i = 0; i < n; ++i)
    {
        s.left[i] = random.bipolar() * level;
        s.right[i] = random.bipolar() * level;
    }
    return s;
}

Stereo sine (std::size_t n, double rate, double hz, float level)
{
    Stereo s (n);
    for (std::size_t i = 0; i < n; ++i)
        s.left[i] = s.right[i] = level * static_cast<float> (std::sin (2.0 * std::numbers::pi * hz * static_cast<double> (i) / rate));
    return s;
}

void render (capsule::Capsule& dsp, const capsule::Settings& s, Stereo& audio, int blockSize = 64, std::size_t from = 0, std::size_t to = SIZE_MAX)
{
    to = std::min (to, audio.size());
    for (auto i = from; i < to; i += static_cast<std::size_t> (blockSize))
    {
        const auto count = static_cast<int> (std::min (static_cast<std::size_t> (blockSize), to - i));
        dsp.process (audio.left.data() + i, audio.right.data() + i, count, s);
    }
}

float rms (const std::vector<float>& x, std::size_t from = 0, std::size_t to = SIZE_MAX)
{
    to = std::min (to, x.size());
    double sum = 0.0;
    for (auto i = from; i < to; ++i)
        sum += static_cast<double> (x[i]) * static_cast<double> (x[i]);
    return to > from ? static_cast<float> (std::sqrt (sum / static_cast<double> (to - from))) : 0.0f;
}

// Energy at one frequency (Goertzel).
double energyAt (const std::vector<float>& x, std::size_t from, std::size_t to, double rate, double hz)
{
    const auto k = 2.0 * std::cos (2.0 * std::numbers::pi * hz / rate);
    double s1 = 0.0, s2 = 0.0;
    for (auto i = from; i < to; ++i)
    {
        const auto s0 = static_cast<double> (x[i]) + k * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    return s1 * s1 + s2 * s2 - k * s1 * s2;
}

void requireBounded (const Stereo& audio, float limit)
{
    for (std::size_t i = 0; i < audio.size(); ++i)
    {
        REQUIRE (isFinite (audio.left[i]));
        REQUIRE (isFinite (audio.right[i]));
        REQUIRE (std::abs (audio.left[i]) < limit);
        REQUIRE (std::abs (audio.right[i]) < limit);
    }
}

constexpr double rate = 48000.0;
constexpr auto second = static_cast<std::size_t> (rate);

juce::RangedAudioParameter& parameter (PluginProcessor& processor, const char* id)
{
    for (auto* p : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p); ranged != nullptr && ranged->getParameterID() == id)
            return *ranged;
    FAIL ("missing parameter " << id);
    throw std::logic_error ("unreachable");
}
}

//==============================================================================
TEST_CASE ("REEL: every parameter starts at its table default", "[capsule][reel]")
{
    PluginProcessor processor;
    CHECK (processor.getParameters().size() == 32);
    for (const auto* p : param::floats)
    {
        auto& host = parameter (processor, p->id);
        CAPTURE (p->id);
        CHECK (host.convertFrom0to1 (host.getDefaultValue()) == Approx (p->defaultValue).margin (0.01f));
        CHECK (host.convertFrom0to1 (host.getValue()) == Approx (p->defaultValue).margin (0.01f));
    }
    for (const auto* p : param::stepped)
    {
        auto& host = parameter (processor, p->id);
        CAPTURE (p->id);
        CHECK (juce::roundToInt (host.convertFrom0to1 (host.getValue())) == p->defaultIndex);
    }
    for (const auto* p : param::bools)
    {
        auto& host = parameter (processor, p->id);
        CAPTURE (p->id);
        CHECK ((host.getValue() >= 0.5f) == p->defaultValue);
    }
}

TEST_CASE ("REEL: at its defaults the output is clean and bounded", "[capsule][reel]")
{
    PluginProcessor processor;
    processor.prepareToPlay (rate, 512);
    juce::MidiBuffer midi;
    capsule::dsp::Random random { 3 };
    double sum = 0.0;
    for (int block = 0; block < 200; ++block)
    {
        juce::AudioBuffer<float> audio (2, 512);
        for (int i = 0; i < 512; ++i)
        {
            audio.setSample (0, i, random.bipolar() * 0.5f);
            audio.setSample (1, i, random.bipolar() * 0.5f);
        }
        processor.processBlock (audio, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 512; ++i)
            {
                const auto x = audio.getSample (c, i);
                REQUIRE (isFinite (x));
                REQUIRE (std::abs (x) < 2.0f);
                sum += static_cast<double> (x * x);
            }
    }
    CHECK (sum > 0.0);
}

TEST_CASE ("REEL: every parameter swept min to max with impulses and noise stays finite", "[capsule][reel][sweep]")
{
    const auto run = [] (const Values& values) {
        capsule::Capsule dsp;
        const auto s = capsule::Capsule::read (values);
        dsp.prepare (rate, defaults());
        auto audio = noise (second / 2, 0.5f);
        for (std::size_t i = 0; i < audio.size(); i += 4000)
            audio.left[i] = audio.right[i] = 1.0f;
        render (dsp, s, audio, 128);
        requireBounded (audio, 32.0f);
    };

    for (const auto* p : param::floats)
        for (const auto v : { p->minimum, p->maximum })
        {
            CAPTURE (p->id, v);
            Values values;
            values.set[p] = v;
            run (values);
        }
    for (const auto* p : param::stepped)
        for (int i = 0; i < p->count; ++i)
        {
            CAPTURE (p->id, i);
            Values values;
            values.set[p] = static_cast<float> (i);
            run (values);
        }
    for (const auto* p : param::bools)
    {
        CAPTURE (p->id);
        Values values;
        values.set[p] = 1.0f;
        run (values);
    }

    SECTION ("everything at its maximum at once")
    {
        Values values;
        for (const auto* p : param::floats)
            values.set[p] = p->maximum;
        values.set[&param::speedSnap] = 2.0f;
        run (values);
    }
}

TEST_CASE ("REEL: runs at every sample rate and block size", "[capsule][reel]")
{
    for (const auto sampleRate : { 44100.0, 48000.0, 88200.0, 96000.0 })
        for (const auto blockSize : { 32, 64, 512, 2048 })
        {
            CAPTURE (sampleRate, blockSize);
            capsule::Capsule dsp;
            auto s = defaults();
            s.feedback = 90.0f;
            dsp.prepare (sampleRate, s);
            auto audio = noise (static_cast<std::size_t> (sampleRate), 0.3f);
            render (dsp, s, audio, blockSize);
            requireBounded (audio, 4.0f);
            CHECK (rms (audio.left) > 0.01f);
        }
}

//==============================================================================
TEST_CASE ("REEL tape drive: more drive, more level and harmonics; the stocks tilt differently", "[capsule][reel][tape]")
{
    const auto renderSine = [] (float driveDb, int stock, double hz, float level) {
        capsule::Capsule dsp;
        auto s = cleanTape();
        s.tapeDriveDb = driveDb;
        s.tapeStock = stock;
        dsp.prepare (rate, s);
        auto audio = sine (second, rate, hz, level);
        render (dsp, s, audio);
        return audio.left;
    };

    const auto clean = renderSine (0.0f, 0, 500.0, 0.02f);
    const auto driven = renderSine (24.0f, 0, 500.0, 0.02f);
    CHECK (rms (driven, second / 2) > rms (clean, second / 2) * 1.5f);
    const auto third = [] (const std::vector<float>& x) { return energyAt (x, second / 2, second, rate, 1500.0) / energyAt (x, second / 2, second, rate, 500.0); };
    CHECK (third (driven) > third (clean) * 10.0);

    // High (8 kHz) against low (1 kHz) level, per stock: Studio flat, Oxide shelved, Lo-Fi band-limited.
    const auto tilt = [&] (int stock) { return rms (renderSine (0.0f, stock, 9000.0, 0.3f), second / 2) / rms (renderSine (0.0f, stock, 1000.0, 0.3f), second / 2); };
    const auto studio = tilt (0), oxide = tilt (1), lofi = tilt (2);
    CHECK (studio == Approx (1.0f).margin (0.1f));
    CHECK (oxide < studio * 0.75f);
    CHECK (lofi < oxide * 0.5f);
}

TEST_CASE ("REEL tape delay: an impulse comes back after Time", "[capsule][reel][tape]")
{
    for (const auto ms : { 20.0f, 340.0f, 1000.0f, 4000.0f })
    {
        CAPTURE (ms);
        capsule::Capsule dsp;
        auto s = cleanTape();
        s.delayMs = ms;
        dsp.prepare (rate, s);
        Stereo audio (static_cast<std::size_t> (rate * (ms * 0.001 + 0.2)));
        audio.left[0] = audio.right[0] = 0.5f;
        render (dsp, s, audio);
        const auto peak = std::max_element (audio.left.begin(), audio.left.end(), [] (float a, float b) { return std::abs (a) < std::abs (b); });
        const auto at = static_cast<double> (std::distance (audio.left.begin(), peak));
        CHECK (at == Approx (ms * 0.001 * rate).margin (3.0));
        CHECK (std::abs (*peak) > 0.3f);
    }
}

TEST_CASE ("REEL tape speed: pitch follows Speed x Snap; Reverse plays backwards", "[capsule][reel][tape]")
{
    const auto dominant = [] (float speed, int snap, bool reverse) {
        capsule::Capsule dsp;
        auto s = cleanTape();
        s.tapeSpeed = speed;
        s.speedSnap = snap;
        s.reverse = reverse;
        s.delayMs = 500.0f;
        dsp.prepare (rate, s);
        auto audio = sine (2 * second, rate, 440.0, 0.3f);
        render (dsp, s, audio);
        const auto low = energyAt (audio.left, second, 2 * second, rate, 220.0);
        const auto mid = energyAt (audio.left, second, 2 * second, rate, 440.0);
        const auto high = energyAt (audio.left, second, 2 * second, rate, 880.0);
        return low > mid && low > high ? 220 : high > mid ? 880 : 440;
    };

    CHECK (dominant (1.0f, 0, false) == 440);
    CHECK (dominant (2.0f, 0, false) == 880);
    CHECK (dominant (0.5f, 0, false) == 220);
    // Snap multiplies Speed rather than replacing it.
    CHECK (dominant (1.0f, 2, false) == 880);
    CHECK (dominant (0.5f, 2, false) == 440);
    CHECK (dominant (1.0f, 1, false) == 220);
    // Backwards at speed 1 the read head moves 2 samples per sample against the tape.
    CHECK (dominant (1.0f, 0, true) == 440);

    // A rising ramp read backwards comes out falling.
    capsule::Capsule dsp;
    auto s = cleanTape();
    s.reverse = true;
    s.delayMs = 200.0f;
    dsp.prepare (rate, s);
    Stereo audio (second);
    for (std::size_t i = 0; i < audio.size(); ++i)
        audio.left[i] = audio.right[i] = static_cast<float> (i % 480) / 480.0f * 0.5f;
    render (dsp, s, audio);
    int falling = 0, rising = 0;
    for (auto i = second / 2; i < second - 1; ++i)
        (audio.left[i + 1] < audio.left[i] ? falling : rising)++;
    CHECK (falling > rising);
}

TEST_CASE ("REEL tape stop: ramps to silence, then back", "[capsule][reel][tape]")
{
    capsule::Capsule dsp;
    auto s = defaults();
    s.dryWet = 100.0f;
    dsp.prepare (rate, s);
    auto audio = noise (3 * second, 0.5f);
    render (dsp, s, audio, 64, 0, second);
    CHECK (dsp.tapeStopMultiplier() == Approx (1.0f).margin (0.0f));
    s.tapeStop = true;
    render (dsp, s, audio, 64, second, second + second * 7 / 10);
    CHECK (dsp.tapeStopMultiplier() == Approx (0.0f).margin (0.0f));
    CHECK (rms (audio.left, second * 16 / 10, second * 17 / 10) < 1.0e-6f);
    s.tapeStop = false;
    render (dsp, s, audio, 64, second * 17 / 10, second * 22 / 10);
    CHECK (dsp.tapeStopMultiplier() == Approx (1.0f).margin (0.0f));
    render (dsp, s, audio, 64, second * 22 / 10);
    CHECK (rms (audio.left, second * 25 / 10) > 0.01f);
}

TEST_CASE ("REEL freeze: the loop sustains with no input", "[capsule][reel][tape]")
{
    capsule::Capsule dsp;
    auto s = cleanTape();
    dsp.prepare (rate, s);
    auto audio = noise (5 * second, 0.5f);
    render (dsp, s, audio, 64, 0, second);
    s.freeze = true;
    for (auto i = second; i < audio.size(); ++i)
        audio.left[i] = audio.right[i] = 0.0f;
    render (dsp, s, audio, 64, second);
    CHECK (rms (audio.left, 4 * second) > 0.05f);
    requireBounded (audio, 2.0f);

    // Unfrozen, the same silence lets it die away.
    s.freeze = false;
    Stereo after (second);
    render (dsp, s, after);
    CHECK (rms (after.left, second / 2) < 1.0e-3f);
}

TEST_CASE ("REEL splice: the read head jumps within Time", "[capsule][reel][tape]")
{
    capsule::Capsule dsp;
    auto s = cleanTape();
    s.delayMs = 1000.0f;
    dsp.prepare (rate, s);
    auto audio = noise (second, 0.2f);
    render (dsp, s, audio, 64, 0, second / 2);
    CHECK (dsp.tapeOffsetSamples() == Approx (rate));
    s.splice = true;
    render (dsp, s, audio, 64, second / 2);
    const auto jumped = dsp.tapeOffsetSamples();
    CHECK (jumped <= rate);
    CHECK (jumped >= rate * 0.5);
    CHECK (jumped != Approx (rate).margin (1.0));
    // Held, it does not jump again.
    render (dsp, s, audio, 64, 0, second / 4);
    CHECK (dsp.tapeOffsetSamples() == Approx (jumped));
}

TEST_CASE ("REEL clear: the buffer empties", "[capsule][reel][tape]")
{
    capsule::Capsule dsp;
    auto s = cleanTape();
    s.feedback = 90.0f;
    s.grainMix = 50.0f;
    dsp.prepare (rate, s);
    auto audio = noise (second, 0.5f);
    render (dsp, s, audio);
    s.clearBuffer = true;
    Stereo silent (second);
    render (dsp, s, silent);
    CHECK (rms (silent.left, second / 10) < 1.0e-4f);
}

//==============================================================================
TEST_CASE ("REEL feedback path: the cuts cut, and 110 % feedback stays bounded", "[capsule][reel][feedback]")
{
    const auto level = [] (float hz, float lowCut, float highCut) {
        capsule::Capsule dsp;
        auto s = cleanTape();
        s.lowCutHz = lowCut;
        s.highCutHz = highCut;
        dsp.prepare (rate, s);
        auto audio = sine (second, rate, hz, 0.3f);
        render (dsp, s, audio);
        return rms (audio.left, second / 2);
    };
    CHECK (level (60.0f, 1000.0f, 20000.0f) < level (60.0f, 20.0f, 20000.0f) * 0.1f);
    CHECK (level (10000.0f, 20.0f, 1000.0f) < level (10000.0f, 20.0f, 20000.0f) * 0.1f);

    capsule::Capsule dsp;
    auto s = defaults();
    s.feedback = 110.0f;
    s.tapeDriveDb = 24.0f;
    s.dryWet = 100.0f;
    s.grainMix = 0.0f;
    s.delayMs = 50.0f;
    dsp.prepare (rate, s);
    Stereo audio (10 * second);
    audio.left[0] = audio.right[0] = 1.0f;
    render (dsp, s, audio);
    requireBounded (audio, 2.0f);
    CHECK (rms (audio.left, 9 * second) > 0.01f);
}

TEST_CASE ("REEL diffuse: an echo spreads out when Diffuse is up", "[capsule][reel][diffuse]")
{
    const auto spread = [] (float diffuse) {
        capsule::Capsule dsp;
        auto s = cleanTape();
        s.diffuse = diffuse;
        s.delayMs = 100.0f;
        dsp.prepare (rate, s);
        Stereo audio (second / 2);
        audio.left[0] = audio.right[0] = 0.5f;
        render (dsp, s, audio);
        // How many samples carry the echo's energy (energy / peak energy).
        double energy = 0.0;
        float peak = 0.0f;
        for (const auto x : audio.left)
        {
            energy += static_cast<double> (x * x);
            peak = std::max (peak, std::abs (x));
        }
        return energy / static_cast<double> (peak * peak);
    };
    CHECK (spread (100.0f) > spread (0.0f) * 4.0);
    CHECK (spread (50.0f) > spread (0.0f));
}

TEST_CASE ("REEL age: wear darkens and thins, keeps the mids, and adds no clicks", "[capsule][reel][age]")
{
    const auto level = [] (float hz, float age) {
        capsule::Capsule dsp;
        auto s = cleanTape();
        s.ageDust = age;
        dsp.prepare (rate, s);
        auto audio = sine (2 * second, rate, hz, 0.3f);
        render (dsp, s, audio);
        return rms (audio.left, second / 2);
    };
    CHECK (level (10000.0f, 100.0f) < level (10000.0f, 0.0f) * 0.25f);
    CHECK (level (10000.0f, 20.0f) < level (10000.0f, 0.0f));
    CHECK (level (1000.0f, 100.0f) > level (1000.0f, 0.0f) * 0.6f);
    CHECK (level (60.0f, 100.0f) < level (60.0f, 0.0f) * 0.5f);

    capsule::Capsule dsp;
    auto s = cleanTape();
    s.ageDust = 100.0f;
    dsp.prepare (rate, s);
    Stereo audio (4 * second);
    render (dsp, s, audio);
    float peak = 0.0f;
    for (const auto x : audio.left)
        peak = std::max (peak, std::abs (x));
    CHECK (peak < 0.01f);
}

TEST_CASE ("REEL granular: grains play, shift pitch and burst on transients", "[capsule][reel][granular]")
{
    SECTION ("continuous grains at Grain Mix 100 %")
    {
        capsule::Capsule dsp;
        auto s = cleanTape();
        s.grainMix = 100.0f;
        dsp.prepare (rate, s);
        auto audio = noise (2 * second, 0.4f);
        render (dsp, s, audio);
        CHECK (dsp.activeGrains() > 0);
        CHECK (rms (audio.left, second) > 0.02f);
    }

    SECTION ("an octave up")
    {
        const auto ratio = [] (float pitch) {
            capsule::Capsule dsp;
            auto s = cleanTape();
            s.grainMix = 100.0f;
            s.grainPitch = pitch;
            s.grainSprayMs = 0.0f;
            s.grainSizeMs = 200.0f;
            s.grainDensity = 20.0f;
            dsp.prepare (rate, s);
            auto audio = sine (3 * second, rate, 440.0, 0.3f);
            render (dsp, s, audio);
            return energyAt (audio.left, second, 3 * second, rate, 880.0) / energyAt (audio.left, second, 3 * second, rate, 440.0);
        };
        CHECK (ratio (12.0f) > 10.0);
        CHECK (ratio (0.0f) < 0.1);
    }

    SECTION ("Transient-Spawn: four grains per transient, none otherwise")
    {
        capsule::Capsule dsp;
        auto s = cleanTape();
        s.grainMix = 100.0f;
        s.grainTrigger = 1;
        s.grainSizeMs = 400.0f;
        dsp.prepare (rate, s);
        Stereo audio (second);
        render (dsp, s, audio, 64, 0, second / 2);
        CHECK (dsp.activeGrains() == 0);
        for (auto i = second / 2; i < second / 2 + 480; ++i)
            audio.left[i] = audio.right[i] = 0.5f;
        render (dsp, s, audio, 64, second / 2, second / 2 + 960);
        CHECK (dsp.transientBursts() == 1);
        CHECK (dsp.activeGrains() == 4);
    }
}

TEST_CASE ("REEL pitch quantize", "[capsule][reel][granular]")
{
    CHECK (capsule::quantizePitch (5.3f, 0) == Approx (5.3f).margin (0.0f));
    CHECK (capsule::quantizePitch (7.0f, 1) == Approx (12.0f).margin (0.0f));
    CHECK (capsule::quantizePitch (-5.0f, 1) == Approx (0.0f).margin (0.0f));
    CHECK (capsule::quantizePitch (8.0f, 2) == Approx (7.0f).margin (0.0f));
    CHECK (capsule::quantizePitch (-6.0f, 2) == Approx (-5.0f).margin (0.0f));
    CHECK (capsule::quantizePitch (16.0f, 2) == Approx (19.0f).margin (0.0f));
    CHECK (capsule::quantizePitch (5.4f, 3) == Approx (5.0f).margin (0.0f));
}

TEST_CASE ("REEL stereo width: mono at 0 %, wider at 200 %", "[capsule][reel][width]")
{
    const auto renderWidth = [] (int width) {
        capsule::Capsule dsp;
        auto s = cleanTape();
        s.stereoWidth = width;
        dsp.prepare (rate, s);
        auto audio = noise (second, 0.3f);
        render (dsp, s, audio);
        return audio;
    };
    const auto mono = renderWidth (0);
    for (std::size_t i = 0; i < mono.size(); ++i)
        REQUIRE (std::bit_cast<std::uint32_t> (mono.left[i]) == std::bit_cast<std::uint32_t> (mono.right[i]));

    const auto sideEnergy = [] (const Stereo& a) {
        std::vector<float> side (a.size());
        for (std::size_t i = 0; i < a.size(); ++i)
            side[i] = a.left[i] - a.right[i];
        return rms (side, second / 2);
    };
    CHECK (sideEnergy (renderWidth (2)) > sideEnergy (renderWidth (1)) * 1.8f);
}

TEST_CASE ("REEL ducking: a loud dry input pulls the wet down", "[capsule][reel][ducking]")
{
    const auto level = [] (float ducking) {
        capsule::Capsule dsp;
        auto s = cleanTape();
        s.duckingDb = ducking;
        dsp.prepare (rate, s);
        auto audio = noise (second, 0.7f);
        render (dsp, s, audio);
        return rms (audio.left, second / 2);
    };
    CHECK (level (24.0f) < level (0.0f) * 0.1f);
    CHECK (level (12.0f) < level (0.0f) * 0.4f);
}

TEST_CASE ("REEL wet lock and bypass", "[capsule][reel]")
{
    SECTION ("Wet Lock holds Dry / Wet where it was")
    {
        capsule::Capsule dsp;
        auto s = cleanTape();
        dsp.prepare (rate, s);
        s.wetLock = true;
        auto audio = noise (second, 0.3f);
        render (dsp, s, audio, 64, 0, second / 2);
        s.dryWet = 0.0f;
        const auto input = noise (second, 0.3f);
        render (dsp, s, audio, 64, second / 2);
        // Still all wet, so not the dry input.
        double difference = 0.0;
        for (auto i = second * 3 / 4; i < second; ++i)
            difference += std::abs (static_cast<double> (audio.left[i] - input.left[i]));
        CHECK (difference > 10.0);
    }

    SECTION ("Bypass crossfades to the dry input")
    {
        capsule::Capsule dsp;
        auto s = defaults();
        dsp.prepare (rate, s);
        s.bypass = true;
        const auto input = noise (second, 0.3f);
        auto audio = input;
        render (dsp, s, audio);
        for (auto i = second / 10; i < second; ++i)
            REQUIRE (audio.left[i] == Approx (input.left[i]).margin (1.0e-4f));
    }
}

//==============================================================================
TEST_CASE ("REEL MIDI: UC4 setup 17 presses step choices of any size, and B6 / B7 toggle", "[capsule][reel][midi]")
{
    PluginProcessor processor;
    processor.prepareToPlay (rate, 64);
    juce::AudioBuffer<float> audio (2, 64);
    const auto press = [&] (int cc) {
        for (const auto value : { 127, 0 })
        {
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::controllerEvent (16, cc, value), 0);
            audio.clear();
            processor.processBlock (audio, midi);
        }
    };
    const auto index = [&] (const char* id) {
        auto& p = parameter (processor, id);
        return juce::roundToInt (p.convertFrom0to1 (p.getValue()));
    };

    for (const auto expected : { 1, 2, 3, 0, 1 })
    {
        press (23);
        CHECK (index ("pitch_quantize") == expected);
    }
    for (const auto expected : { 1, 0, 1 })
    {
        press (38);
        CHECK (index ("grain_trigger") == expected);
    }
    for (const auto expected : { 1, 2, 0 })
    {
        press (22);
        CHECK (index ("speed_snap") == expected);
    }

    press (75);
    CHECK (parameter (processor, "wet_lock").getValue() == Approx (1.0f).margin (0.0f));
    press (33);
    CHECK (parameter (processor, "focus_view").getValue() == Approx (1.0f).margin (0.0f));
    press (75);
    CHECK (parameter (processor, "wet_lock").getValue() == Approx (0.0f).margin (0.0f));

    // Tape Stop is on only while held.
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::controllerEvent (16, 105, 127), 0);
    processor.processBlock (audio, midi);
    CHECK (parameter (processor, "tape_stop").getValue() == Approx (1.0f).margin (0.0f));
    midi.clear();
    midi.addEvent (juce::MidiMessage::controllerEvent (16, 105, 0), 0);
    processor.processBlock (audio, midi);
    CHECK (parameter (processor, "tape_stop").getValue() == Approx (0.0f).margin (0.0f));
}
