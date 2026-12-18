// gscpp engine unit tests — the same tests the Rust engine carries
// (js_to_fixed exact rounding, JSON number agreement, seeded RNG).
#include "js_helpers.h"
#include "scoring.h"
#include <cstdio>

using namespace gscpp;

static int failures = 0;
#define CHECK(cond, msg)                                  \
    do {                                                  \
        if (!(cond)) {                                    \
            fprintf(stderr, "FAIL: %s\n", msg);           \
            failures++;                                   \
        }                                                 \
    } while (0)

int main() {
    // toFixed rounds ties away from zero like JS
    CHECK(js_to_fixed_str(43.25, 1) == "43.3", "43.25 -> 43.3");
    CHECK(js_to_fixed_str(81.25, 1) == "81.3", "81.25 -> 81.3");
    CHECK(js_to_fixed_str(12.0, 1) == "12.0", "trailing zero kept");
    CHECK(js_to_fixed_num(43.25, 1) == 43.3, "num variant");
    // toFixed uses the double, not the decimal literal
    CHECK(2.675 * 100.0 == 267.5, "the trap the exact algorithm avoids");
    CHECK(js_to_fixed_str(2.675, 2) == "2.67", "2.675 -> 2.67");
    CHECK(js_to_fixed_num(2.675, 2) == 2.67, "2.675 num");
    CHECK(js_to_fixed_str(2.6875, 3) == "2.688", "true exact tie -> away");
    CHECK(js_to_fixed_str(0.0, 1) == "0.0", "zero fixed");
    CHECK(js_to_fixed_str(56.0, 0) == "56", "no decimals");

    // JSON int and float are the same number to JS
    CHECK(js_values_agree(json::parse("0"), json(0.0)), "0 === 0.0");
    CHECK(!js_values_agree(json::parse("0"), json(1.0)), "0 !== 1");
    CHECK(js_values_agree(json::parse("0.16666666666666666"),
                          json(balls_to_overs_fraction(1))),
          "ballsToOversFraction(1)");

    // seeded RNG is deterministic and in range
    SeededRng a(42), b(42);
    bool ok = true;
    for (int i = 0; i < 100; i++) {
        double x = a.next_f64(), y = b.next_f64();
        if (x != y || !(x >= 0.0 && x < 1.0)) { ok = false; break; }
    }
    CHECK(ok, "seeded rng deterministic in [0,1)");

    // formatOvers JS semantics
    CHECK(format_overs(0) == "0.0", "format 0");
    CHECK(format_overs(13) == "2.1", "format 13");

    if (failures == 0) {
        printf("engine unit tests: all pass\n");
        return 0;
    }
    printf("engine unit tests: %d FAILURES\n", failures);
    return 1;
}
