// gscpp engine — JS semantics helpers.
//
// Exact ports of the Rust lib.rs helpers, which were themselves exact ports
// of JS semantics. Everything here is pure C++17, no dependencies.
#pragma once
#include <cmath>
#include <cstdint>
#include <string>
#include <nlohmann/json.hpp>

namespace gscpp {

using json = nlohmann::ordered_json;

// ---------------------------------------------------------------------------
// JS Number(x.toFixed(d)) and `${x.toFixed(d)}` — exact decimal rounding
// ---------------------------------------------------------------------------

// Exact round_half_away(x * 10^d) as (neg, integer). Mirrors to_fixed_integer.
inline std::pair<bool, unsigned __int128> to_fixed_integer(double x, int d) {
    if (!std::isfinite(x)) return {false, 0};
    bool neg = std::signbit(x);
    double ax = std::fabs(x);
    uint64_t bits;
    std::memcpy(&bits, &ax, sizeof(bits));
    int biased = (int)((bits >> 52) & 0x7ff);
    uint64_t m = (biased == 0) ? (bits & 0x000f'ffff'ffff'ffffULL)
                               : ((bits & 0x000f'ffff'ffff'ffffULL) | 0x0010'0000'0000'0000ULL);
    int e = (biased == 0) ? -1074 : biased - 1075;

    unsigned __int128 n = (unsigned __int128)m;
    for (int i = 0; i < d; i++) n = n * 5u; // m <= 2^53, d <= 3 → fits easily
    int shift = e + d;
    unsigned __int128 rounded;
    if (shift >= 0) {
        if (shift >= 127) rounded = ~(unsigned __int128)0;
        else rounded = n << shift;
    } else {
        unsigned k = (unsigned)(-shift);
        if (k >= 128) {
            rounded = 0;
        } else {
            unsigned __int128 half = ((unsigned __int128)1) << (k - 1);
            // JS toFixed ties: away from zero for positive x, toward zero for
            // negative x (half-up on the magnitude only when positive).
            rounded = neg ? ((n + half - 1) >> k) : ((n + half) >> k);
        }
    }
    return {neg, rounded};
}

// JS Number(x.toFixed(d)).
inline double js_to_fixed_num(double x, int d) {
    auto [neg, n] = to_fixed_integer(x, d);
    double val = (double)(uint64_t)n / std::pow(10.0, d);
    return neg ? -val : val;
}

// JS `${x.toFixed(d)}` — printed straight from the rounded integer.
inline std::string js_to_fixed_str(double x, int d) {
    auto [neg, n] = to_fixed_integer(x, d);
    std::string sign = neg ? "-" : "";
    if (d == 0) {
        return sign + std::to_string((uint64_t)n);
    }
    unsigned __int128 p = 1;
    for (int i = 0; i < d; i++) p *= 10u;
    unsigned __int128 int_part = n / p;
    unsigned __int128 frac = n % p;
    std::string frac_str = std::to_string((uint64_t)frac);
    while ((int)frac_str.size() < d) frac_str = "0" + frac_str;
    return sign + std::to_string((uint64_t)int_part) + "." + frac_str;
}

// ---------------------------------------------------------------------------
// JS-faithful JSON value comparison (the DIFF step semantics)
// ---------------------------------------------------------------------------

// Numbers compare numerically (JSON 0 and 0.0 are the same number to JS);
// objects key-wise (order-free); arrays element-wise.
inline bool js_values_agree(const json &a, const json &b) {
    if (a.is_number() && b.is_number()) {
        // nlohmann keeps the literal; compare as double first, exact int64
        // fallback keeps huge-int fidelity identical to the Rust version.
        if (a.is_number_integer() && b.is_number_integer()) {
            return a.get<int64_t>() == b.get<int64_t>() ||
                   a.get<double>() == b.get<double>();
        }
        return a.get<double>() == b.get<double>();
    }
    if (a.is_array() && b.is_array()) {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); i++)
            if (!js_values_agree(a[i], b[i])) return false;
        return true;
    }
    if (a.is_object() && b.is_object()) {
        if (a.size() != b.size()) return false;
        for (auto it = a.begin(); it != a.end(); ++it) {
            auto f = b.find(it.key());
            if (f == b.end() || !js_values_agree(it.value(), f.value())) return false;
        }
        return true;
    }
    return a == b;
}

// ---------------------------------------------------------------------------
// Seeded RNG (xorshift64*) — Monte Carlo simulator
// ---------------------------------------------------------------------------

struct SeededRng {
    uint64_t s;
    SeededRng(uint64_t seed)
        : s(seed == 0 ? 0x9E3779B97F4A7C15ULL : seed) {}
    double next_f64() {
        uint64_t x = s;
        x ^= x >> 12;
        x ^= x << 25;
        x ^= x >> 27;
        s = x;
        uint64_t r = x * 0x2545F4914F6CDD1DULL;
        return (double)(r >> 11) / (double)((uint64_t)1 << 53);
    }
};

} // namespace gscpp
