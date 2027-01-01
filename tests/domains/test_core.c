/* tests/domains/test_core.c —— core 层（tick 顺序守卫 / 可复现 RNG）
 *
 * 第 4 轮（2026-11-08）
 */
#include "../test_common.h"
#include "core_tick.h"
#include "core_rng.h"
#include "collapse.h"
#include "tactical_tools.h"

/* ---- tick 顺序守卫 ---- */

static void test_tick_order_accepts_declared_sequence(void) {
    TickFrameBegin();
    CHECK(!TickFrameComplete() && TickOrderViolations() == 0, "an empty frame is a legal prefix");
    TickMark(TICK_HATCH);
    TickMark(TICK_COLLAPSE);
    CHECK(!TickFrameComplete() && TickOrderViolations() == 0, "collapse may legally stop a frame");
    TickMark(TICK_THROWING);
    TickMark(TICK_SMOKES);
    TickMark(TICK_ECONOMY);
    TickMark(TICK_EXIT);
    CHECK(TickFrameComplete(), "complete play frame must traverse every declared stage");
    CHECK(TickLastViolation()[0] == '\0', "no violation message when order is correct");
}

static void test_tick_order_detects_invalid_sequences(void) {
    TickFrameBegin();
    TickMark(TICK_COLLAPSE);
    CHECK(TickOrderViolations() == 1, "missing first stage must be reported");
    CHECK(strstr(TickLastViolation(), "hatch") != NULL, "missing stage must be identifiable");
    TickMark(TICK_SMOKES);
    CHECK(TickOrderViolations() == 2, "skipped intermediate stage must be reported");
    TickMark(TICK_COLLAPSE);
    TickMark(TICK_THROWING);
    CHECK(TickOrderViolations() == 4, "backtracking must not lower the high-water mark");
    TickMark(TICK_ECONOMY);
    TickMark(TICK_EXIT);
    CHECK(!TickFrameComplete(), "late final stage must not mask an earlier error");

    TickFrameBegin();
    TickMark(TICK_COUNT);
    TickMark((TickId)-1);
    CHECK(TickOrderViolations() == 2, "out-of-range ids are not frame stages");
    TickMark(TICK_HATCH);
    CHECK(TickOrderViolations() == 2, "invalid id must not change the expected stage");
    TickMark(TICK_HATCH);
    CHECK(TickOrderViolations() == 3, "duplicate stage must be reported");
    TickFrameBegin();
    CHECK(TickOrderViolations() == 0 && !TickFrameComplete() && TickLastViolation()[0] == '\0',
          "new frame must reset all diagnostics");
}

/* ---- RNG ---- */

static void test_rng_same_seed_same_sequence(void) {
    unsigned int a[8], b[8];
    int i;
    rng_seed(12345u);
    for (i = 0; i < 8; i++) a[i] = rng_next();
    rng_seed(12345u);
    for (i = 0; i < 8; i++) b[i] = rng_next();
    for (i = 0; i < 8; i++) {
        CHECK(a[i] == b[i], "same seed must replay the same sequence");
    }
}

static void test_rng_different_seed_differs(void) {
    unsigned int a, b;
    rng_seed(1u);
    a = rng_next();
    rng_seed(2u);
    b = rng_next();
    CHECK(a != b, "different seeds must produce different values");
}

static void test_rng_never_stuck_at_zero(void) {
    /* seed 0 是经典陷阱：xorshift 会永远输出 0 */
    int i;
    rng_seed(0u);
    for (i = 0; i < 16; i++) {
        CHECK(rng_next() != 0u, "rng must not degenerate when seeded with 0");
    }
}

static void test_rng_range_bounds(void) {
    int i;
    rng_seed(777u);
    for (i = 0; i < 200; i++) {
        int v = rng_range(3, 7);
        CHECK(v >= 3 && v <= 7, "rng_range must stay inside [lo,hi]");
    }
    /* lo > hi 自动交换 */
    rng_seed(778u);
    for (i = 0; i < 50; i++) {
        int v = rng_range(9, 4);
        CHECK(v >= 4 && v <= 9, "rng_range must swap reversed bounds");
    }
}

static void test_rng_float_unit_interval(void) {
    int i;
    rng_seed(4242u);
    for (i = 0; i < 200; i++) {
        float f = rng_float();
        CHECK(f >= 0.0f && f < 1.0f, "rng_float must stay in [0,1)");
    }
}

/* ---- 真帧验证：顺序守卫必须在一次真实 Update() 里保持 0 违规 ---- */

extern void Update(float dt);

static void test_tick_marks_hold_in_a_real_frame(void) {
    StartFreshTestRun();
    currentState = STATE_PLAYING;
    flashTime = 0.0f;
    Update(0.016f);
    CHECK(TickFrameComplete(), "real play frame must reach every checkpoint in order");

    CHECK(TacticalInputKey(g_bindings[ACT_BACKPACK], 0) && TacticalPanelOpen(), "open the actual tactical panel");
    Update(0.016f);
    CHECK(!TickFrameComplete() && TickOrderViolations() == 0,
          "modal frame must not expose the preceding completed frame");
    TacticalInputKey(VK_ESCAPE, 0);
    Update(0.016f);
    CHECK(TickFrameComplete(), "closing the modal resumes the full sequence");
}

/* Exercise a mid-frame gate, not just a modal that returns before any tick. */
static void test_collapse_stops_after_the_hatch_stage(void) {
    const float dt = 0.016f;
    int rerolls;
    StartFreshTestRun();
    currentState = STATE_PLAYING;
    flashTime = 0.0f;
    hatchGoldMulT = 0.5f;
    smokes[0] = (SmokeCloud){ posX, posY, dt * 0.5f, 1 };
    rerolls = CollapseRerollCount();

    CollapseBegin();
    Update(dt);
    CHECK(hatchGoldMulT < 0.5f && hatchGoldMulT > 0.0f,
          "hatch effect timer must advance before the collapse gate");
    CHECK(CollapseBusy() && screenBlackout > 0.0f && CollapseRerollCount() == rerolls,
          "real frame must reach the collapse fade before it rerolls");
    CHECK(smokes[0].active && smokes[0].life == dt * 0.5f,
          "collapse must block the later smoke tick");
    CHECK(!TickFrameComplete() && TickOrderViolations() == 0 && TickLastViolation()[0] == '\0',
          "collapse must end the frame at a valid partial sequence");

    CollapseTick(2.0f);
    CHECK(!CollapseBusy(), "complete the collapse before leaving this fixture");
}

void TestSuite_core(void) {
    test_tick_order_accepts_declared_sequence();
    test_tick_order_detects_invalid_sequences();
    test_tick_marks_hold_in_a_real_frame();
    test_collapse_stops_after_the_hatch_stage();
    test_rng_same_seed_same_sequence();
    test_rng_different_seed_differs();
    test_rng_never_stuck_at_zero();
    test_rng_range_bounds();
    test_rng_float_unit_interval();
}
