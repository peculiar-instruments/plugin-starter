#pragma once

#include "Params.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace params
{
// The readout a knob shows, and a value typed into it ("2.5 s", "40 ms", "800 Hz", "1.2k",
// "+6 dB", a step's name) turned back into a knob position. From Time Looper.
//
// readout() is every parameter's default text, from its table entry: its value in its unit,
// with ms over a second shown in s and Hz over 1000 in kHz. A capsule can describe a knob
// itself (Capsule::describe), as Time Looper does where a knob's meaning follows another.
//
// typed::positionFor needs no per-knob maths: the knob is swept from end to end, each
// position is described as its readout would show it, and the position whose readout is
// nearest the typed value wins. So it works for every knob, and can't disagree with the
// readout.
//
// - Units are optional and convert: "2.5 s" = "2500 ms", "1.2 kHz" = "1200 Hz" = "1.2k".
//   A bare number finds the readout that shows that number, in either scale of the unit
//   shown now (ms or s, Hz or kHz): on a Time knob showing "55 ms", "300" is 300 ms and
//   "1" is 1.00 s, since no readout says "1 ms".
// - Words must match the readout's. A name alone ("Lo-Fi", "Octave") picks that step.
// - Out of range goes to the nearest end.
// - A value the readout shows over a span of the knob lands in the middle of that span,
//   unless the knob is already in it (Enter on the text as it was moves nothing).
//
// Message thread only (builds strings).

// `value` with `decimals` places, the same whatever the C locale (a host may have set one
// that writes a comma).
inline std::string fixed (double value, int decimals)
{
    auto scale = 1.0;
    for (int i = 0; i < decimals; ++i)
        scale *= 10.0;
    const auto scaled = std::llround (std::abs (value) * scale);
    const auto whole = static_cast<long long> (scaled / static_cast<long long> (scale));
    auto text = std::string (value < 0.0 && scaled != 0 ? "-" : "") + std::to_string (whole);
    if (decimals > 0)
    {
        auto fraction = std::to_string (scaled % static_cast<long long> (scale));
        fraction.insert (0, static_cast<std::size_t> (decimals) - fraction.size(), '0');
        text += "." + fraction;
    }
    return text;
}

// `value` rounded to `decimals` places.
inline double rounded (double value, int decimals)
{
    auto scale = 1.0;
    for (int i = 0; i < decimals; ++i)
        scale *= 10.0;
    return static_cast<double> (std::llround (value * scale)) / scale;
}

// A float parameter's readout at `value`: "340 ms", "1.20 s", "12.0 kHz", "+6.0 dB", "45 %".
// Decimal places follow the range: 2 - floor(log10(span)), 0 to 2, so a step of a hundredth
// to a thousandth of it (0-100 % shows "45 %", 0-24 dB "6.0 dB", 0.25-2 x "1.00 x"). From
// 1000 ms the readout is in s, from 1000 Hz in kHz, deciding on the value as it would be
// shown, so one value never has two readouts ("1000 ms" and "1.00 s").
inline std::string readout (const FloatParameter& p, float value)
{
    const std::string_view unit = p.unit;
    const double v = value;
    const auto span = std::abs (static_cast<double> (p.maximum) - static_cast<double> (p.minimum));
    const auto places = span > 0.0 ? std::clamp (2 - static_cast<int> (std::floor (std::log10 (span))), 0, 2) : 2;
    if (unit == "ms" && std::abs (rounded (v, places)) >= 1000.0)
        return fixed (v / 1000.0, 2) + " s";
    if (unit == "Hz" && std::abs (rounded (v, places)) >= 1000.0)
    {
        const auto k = v / 1000.0;
        return fixed (k, std::abs (rounded (k, 2)) >= 10.0 ? 1 : 2) + " kHz";
    }
    // dB and semitones are signed: "+6.0 dB", "-12.0 st", "0.0 dB".
    const auto number = fixed (v, places);
    const auto signedUnit = unit == "dB" || unit == "st";
    auto text = (signedUnit && v > 0.0 && number.find_first_not_of ("0.") != std::string::npos ? "+" : "") + number;
    if (!unit.empty())
        text += " " + std::string (unit);
    return text;
}

// A stepped parameter's readout: the name of the step.
inline std::string readout (const SteppedParameter& p, float value)
{
    const auto index = std::clamp (static_cast<int> (std::lround (value)), 0, p.count - 1);
    return p.labels[static_cast<std::size_t> (index)];
}

namespace typed
{
struct Reading
{
    std::vector<std::string> words;
    bool hasNumber = false;
    double number = 0.0;      // as written
    std::string unit;         // as written, lower case ("ms", "khz", "%", "")
};

// A plain decimal number at the start of `t`: sign, digits, '.' or ',' and digits. No
// exponents or hex, and the same whatever the C locale (a host may have set one that
// expects a comma). A comma is a decimal point ("3,5 dB", "0,500 x"), except one after a
// whole part other than 0 and before exactly three more digits, which separates thousands
// ("1,200 Hz" is 1200). So "-3,500 dB" is -3500, not -3.5: type "-3,5" or "-3.5" for that.
// Returns the characters used, 0 if there is no number.
inline std::size_t readNumber (const std::string& t, double& number)
{
    std::size_t i = 0;
    double sign = 1.0;
    if (i < t.size() && (t[i] == '+' || t[i] == '-'))
        sign = t[i++] == '-' ? -1.0 : 1.0;
    double whole = 0.0, fraction = 0.0, scale = 1.0;
    bool digits = false;
    const auto digit = [&t] (std::size_t at) { return at < t.size() && std::isdigit (static_cast<unsigned char> (t[at])); };
    for (;;)
    {
        for (; digit (i); ++i, digits = true)
            whole = whole * 10.0 + (t[i] - '0');
        // Thousands: "1,200" (a comma, three digits, then no digit).
        if (digits && whole > 0.0 && i < t.size() && t[i] == ',' && digit (i + 1) && digit (i + 2) && digit (i + 3) && !digit (i + 4))
        {
            ++i;
            continue;
        }
        break;
    }
    if (i < t.size() && (t[i] == '.' || t[i] == ','))
    {
        const auto point = i++;
        bool after = false;
        for (; i < t.size() && std::isdigit (static_cast<unsigned char> (t[i])); ++i, after = true)
            fraction += (t[i] - '0') * (scale *= 0.1);
        if (!after && !digits)
            i = point;
        digits = digits || after;
    }
    if (!digits)
        return 0;
    number = sign * (whole + fraction);
    return i;
}

inline std::string lower (std::string_view text)
{
    std::string out (text);
    for (auto& c : out)
        c = static_cast<char> (std::tolower (static_cast<unsigned char> (c)));
    return out;
}

inline bool isUnit (const std::string& word)
{
    for (const auto* unit : { "ms", "s", "sec", "hz", "khz", "k", "db", "%", "st", "x" })
        if (word == unit)
            return true;
    return false;
}

// Splits "Slice 200 ms", "FB 40%", "~2.50 s", "Fwd +7 st", "Rev 0.5x" into words,
// the first number and its unit.
inline Reading read (std::string_view text)
{
    Reading reading;
    std::vector<std::string> tokens;
    std::string token;
    for (const auto c : lower (text))
    {
        if (std::isspace (static_cast<unsigned char> (c)) || c == '~')
        {
            if (!token.empty())
                tokens.push_back (std::move (token));
            token.clear();
        }
        else
            token += c;
    }
    if (!token.empty())
        tokens.push_back (std::move (token));

    for (std::size_t i = 0; i < tokens.size(); ++i)
    {
        const auto& t = tokens[i];
        double number = 0.0;
        const auto used = reading.hasNumber ? 0 : readNumber (t, number);
        if (used == 0)
        {
            reading.words.push_back (t);
            continue;
        }
        reading.hasNumber = true;
        reading.number = number;
        reading.unit = t.substr (used);
        if (reading.unit.empty() && i + 1 < tokens.size() && isUnit (tokens[i + 1]))
            reading.unit = tokens[++i];
    }
    return reading;
}

// A unit and the factor to its base: ms -> s, kHz -> Hz.
struct Base
{
    std::string unit;
    double scale = 1.0;
};

inline Base base (const std::string& unit)
{
    if (unit == "ms")
        return { "s", 0.001 };
    if (unit == "sec")
        return { "s", 1.0 };
    if (unit == "khz" || unit == "k")
        return { "hz", 1000.0 };
    return { unit, 1.0 };
}

// Readouts that name a value instead of showing it, as the number they stand for, so
// "0 ms" finds a "None" and "0 dB" a "Unity".
inline Reading asNumber (Reading reading)
{
    if (reading.hasNumber)
        return reading;
    std::string name;
    for (const auto& w : reading.words)
        name += (name.empty() ? "" : " ") + w;
    const struct { const char* name; double number; const char* unit; } named[] {
        { "none", 0.0, "ms" }, { "unity", 0.0, "db" },
    };
    for (const auto& n : named)
        if (name == n.name)
        {
            reading.hasNumber = true;
            reading.number = n.number;
            reading.unit = n.unit;
        }
    return reading;
}

inline bool hasWords (const Reading& readout, const Reading& typed)
{
    return std::all_of (typed.words.begin(), typed.words.end(), [&] (const auto& w) {
        return std::find (readout.words.begin(), readout.words.end(), w) != readout.words.end();
    });
}

// The knob position (0..1) for `text`, or nothing if no readout matches it.
// `describeAt (position)` gives the readout at that position; `current` is where the knob
// is now. The nearest readout wins; ties go to the reading in the unit shown now, then to
// the nearest position.
//
// A sweep of `points` positions finds it roughly, then narrower sweeps round the best one
// find readouts too narrow for the first sweep to land on (a skewed knob shows more
// readouts at one end than the sweep has points), and bisection finds the edges of the
// span the readout covers. The knob goes to the middle of that span.
template <typename Describe>
std::optional<float> positionFor (std::string_view text, Describe&& describeAt, float current, int points = 2001)
{
    const auto want = read (text);
    if (!want.hasNumber && want.words.empty())
        return std::nullopt;
    const auto wantBase = base (want.unit);
    const auto currentText = describeAt (current);
    const auto shownUnit = base (asNumber (read (currentText)).unit).unit;

    struct Score
    {
        double error;
        int shownAsNumber;   // a tie between a name and "-0 dB" goes to the name
        std::size_t extraWords;
        int otherUnit;
        double distance;
        bool operator< (const Score& o) const
        {
            if (error < o.error || o.error < error)
                return error < o.error;
            if (shownAsNumber != o.shownAsNumber)
                return shownAsNumber < o.shownAsNumber;
            if (extraWords != o.extraWords)
                return extraWords < o.extraWords;
            if (otherUnit != o.otherUnit)
                return otherUnit < o.otherUnit;
            return distance < o.distance;
        }
    };

    // How well the readout `shown` at `position` matches; nothing if it can't.
    const auto score = [&] (float position, const std::string& shown) -> std::optional<Score> {
        const auto written = read (shown);
        // A number typed can also find a named value ("0 ms" -> "None").
        const auto got = want.hasNumber ? asNumber (written) : written;
        if (got.hasNumber != want.hasNumber || !hasWords (got, want))
            return std::nullopt;
        const auto gotBase = base (got.unit);
        double error = 0.0;
        if (want.hasNumber)
        {
            if (!want.unit.empty())
            {
                if (gotBase.unit != wantBase.unit)
                    return std::nullopt;
                error = std::abs (want.number * wantBase.scale - got.number * gotBase.scale);
            }
            else
            {
                // A bare number matches the readout showing that number, in whichever of
                // the shown unit's scales (ms or s, Hz or kHz) has it; a named value only
                // in the shown unit.
                if (!written.hasNumber && gotBase.unit != shownUnit)
                    return std::nullopt;
                error = std::abs (want.number - got.number);
            }
        }
        const auto extraWords = got.words.size() > want.words.size() ? got.words.size() - want.words.size() : 0;
        return Score { error, written.hasNumber ? 1 : 0, extraWords, gotBase.unit == shownUnit ? 0 : 1,
                       std::abs (static_cast<double> (position - current)) };
    };

    std::optional<Score> best;
    float at = 0.0f;
    std::string atText;
    const auto consider = [&] (float position) {
        auto shown = describeAt (position);
        if (const auto s = score (position, shown); s && (!best || *s < *best))
        {
            best = s;
            at = position;
            atText = std::move (shown);
        }
    };

    for (int i = 0; i < points; ++i)
        consider (static_cast<float> (i) / static_cast<float> (points - 1));
    if (!best)
        return std::nullopt;

    // Narrower sweeps round the best position, 64 points across two steps of the last.
    auto step = 1.0f / static_cast<float> (points - 1);
    for (int level = 0; level < 4 && best->error > 0.0; ++level)
    {
        const auto centre = at;
        for (int i = 0; i <= 64; ++i)
            consider (std::clamp (centre - step + 2.0f * step * static_cast<float> (i) / 64.0f, 0.0f, 1.0f));
        step /= 32.0f;
    }

    // Already showing it (Enter on the text as it was): stay put.
    if (atText == currentText)
        return current;

    // The edges of the span showing that readout: step out until the readout changes, then
    // bisect. Ends stay ends, so a readout at an end of the knob sits fully at that end.
    const auto edge = [&] (float direction) {
        auto inside = at;
        auto gap = 1.0f / static_cast<float> (points - 1);
        auto outside = at;
        for (;;)
        {
            outside = std::clamp (inside + direction * gap, 0.0f, 1.0f);
            if (describeAt (outside) != atText)
                break;
            inside = outside;
            if (outside <= 0.0f || outside >= 1.0f)
                return outside;
            gap *= 2.0f;
        }
        for (int i = 0; i < 40 && std::abs (outside - inside) > 1.0e-7f; ++i)
        {
            const auto middle = 0.5f * (inside + outside);
            (describeAt (middle) == atText ? inside : outside) = middle;
        }
        return inside;
    };
    const auto first = edge (-1.0f);
    const auto last = edge (1.0f);
    if (first <= 0.0f)
        return 0.0f;
    if (last >= 1.0f)
        return 1.0f;
    return 0.5f * (first + last);
}
}
}
