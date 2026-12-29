// Standalone unit test for src/src/ovr2xr/roomscale_logic.h - NOT part of the DLL build.
// docs/superpowers/plans/2026-10-27-roomscale-physical-crouch.md Task 5. Exit code = number of failures.
#include "roomscale_logic.h"

#include <cmath>
#include <cstdio>

using namespace dlvr::roomscale;

static int g_fail = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_fail;                                                            \
        }                                                                        \
    } while (0)

static bool Near(float a, float b, float eps = 1e-5f) { return std::fabs(a - b) <= eps; }

static void bleed_moves_toward_origin()
{
    float sx = 9.0f, sz = 9.0f;
    BleedStep(0.3f, 0.0f, 0.3f, 0.5f, sx, sz);
    CHECK(Near(sx, 0.15f) && Near(sz, 0.0f));
    BleedStep(0.0f, -0.4f, 0.2f, 1.0f, sx, sz);            // along o, whatever its direction
    CHECK(Near(sx, 0.0f) && Near(sz, -0.2f));
}
static void bleed_never_overshoots()
{
    float sx = 0.0f, sz = 0.0f;
    BleedStep(0.03f, 0.04f, 0.3f, 0.5f, sx, sz);           // |o| 0.05, rate * dt 0.15
    CHECK(Near(sx, 0.03f) && Near(sz, 0.04f));
}
static void bleed_off_at_zero_rate()
{
    float sx = 1.0f, sz = 1.0f;
    BleedStep(0.3f, 0.2f, 0.0f, 0.5f, sx, sz);
    CHECK(sx == 0.0f && sz == 0.0f);
    sx = sz = 1.0f;
    BleedStep(0.3f, 0.2f, 0.3f, 0.0f, sx, sz);             // dt 0 = nothing either
    CHECK(sx == 0.0f && sz == 0.0f);
    sx = sz = 1.0f;
    BleedStep(0.0f, 0.0f, 0.3f, 0.5f, sx, sz);             // at the origin already
    CHECK(sx == 0.0f && sz == 0.0f);
}
static void stick_deadzone()
{
    CHECK(!StickMoving(0.19f, 0.0f));
    CHECK(StickMoving(0.21f, 0.0f));
    CHECK(!StickMoving(0.13f, 0.13f));                     // |(0.13, 0.13)| = 0.184
    CHECK(StickMoving(0.0f, -0.5f));
}
static void free_walk_tracks_body()
{
    const Out o = Update(In{ 0.10f, 0.0f, 0.10f, 0.0f, false, 0.25f });
    CHECK(Near(o.shiftX, 0.10f) && Near(o.shiftZ, 0.0f));
    CHECK(o.cmdX == 0.0f && o.cmdZ == 0.0f);
    CHECK(Near(o.leanM, 0.0f) && Near(o.absorbedM, 0.0f));
}
static void step_commands_the_body()
{
    const Out o = Update(In{ 0.0f, 0.12f, 0.0f, 0.0f, false, 0.25f });   // a real step, body not moved yet
    CHECK(o.shiftX == 0.0f && o.shiftZ == 0.0f);
    CHECK(Near(o.cmdX, 0.0f) && Near(o.cmdZ, 0.12f));
    CHECK(Near(o.leanM, 0.12f) && Near(o.absorbedM, 0.0f));
}
static void wall_lean_clamps()
{
    for (int i = 1; i <= 6; ++i) {                         // the head walks on into a wall the body cannot pass
        const float off = 0.1f * static_cast<float>(i);
        const Out o = Update(In{ off, 0.0f, 0.0f, 0.0f, false, 0.25f });
        CHECK(o.leanM <= 0.25f + 1e-5f);
        const float want = off > 0.25f ? off - 0.25f : 0.0f;
        CHECK(Near(o.absorbedM, want));
        CHECK(Near(o.shiftX, want) && o.shiftZ == 0.0f);   // the absorbed part moves the origin, along the offset
        CHECK(Near(o.cmdX, off));                          // the body is still asked to go there (collision stops it)
    }
}
static void stand_down_no_command()
{
    const Out o = Update(In{ 0.0f, -0.4f, 0.0f, 0.0f, true, 0.25f });
    CHECK(o.cmdX == 0.0f && o.cmdZ == 0.0f);
    CHECK(Near(o.leanM, 0.25f) && Near(o.absorbedM, 0.15f));
    CHECK(Near(o.shiftX, 0.0f) && Near(o.shiftZ, -0.15f));
}
static void tiny_offset_no_command()
{
    const Out o = Update(In{ 0.004f, 0.0f, 0.0f, 0.0f, false, 0.25f });
    CHECK(o.cmdX == 0.0f && o.cmdZ == 0.0f);
    CHECK(Near(o.leanM, 0.004f) && o.absorbedM == 0.0f);
}
static void moved_beyond_offset_is_shifted_out()
{
    // the body overshot (stick + steps): what it moved is always shifted out; the remainder is the other way
    const Out o = Update(In{ 0.10f, 0.0f, 0.15f, 0.0f, false, 0.25f });
    CHECK(Near(o.shiftX, 0.15f));
    CHECK(Near(o.cmdX, -0.05f) && Near(o.leanM, 0.05f));
}

// INV-740: the command dead zone.
static void dead_zone_drops_small_commands()
{
    float x = 0.027f, z = -0.036f;                         // |cmd| 0.045, inside the zone
    DeadZoneCommand(x, z, kCmdDeadZoneM);
    CHECK(x == 0.0f && z == 0.0f);
    x = 0.0f; z = 0.049f;
    DeadZoneCommand(x, z, kCmdDeadZoneM);
    CHECK(x == 0.0f && z == 0.0f);
    x = 0.0f; z = 0.0f;
    DeadZoneCommand(x, z, kCmdDeadZoneM);                  // nothing in, nothing out (no NaN)
    CHECK(x == 0.0f && z == 0.0f);
}
static void dead_zone_shortens_along_itself()
{
    float x = 0.18f, z = 0.24f;                            // |cmd| 0.30 -> 0.25, same direction
    DeadZoneCommand(x, z, kCmdDeadZoneM);
    CHECK(Near(x, 0.15f) && Near(z, 0.20f));
    x = -0.30f; z = 0.0f;
    DeadZoneCommand(x, z, 0.0f);                           // zone 0 = unchanged (the pre-INV-740 command)
    CHECK(Near(x, -0.30f) && z == 0.0f);
    x = -0.30f; z = 0.0f;
    DeadZoneCommand(x, z, -1.0f);                          // a negative zone is taken as 0
    CHECK(Near(x, -0.30f) && z == 0.0f);
}

// FIX 1: ShareAlong must equal PreStepDetour's own arithmetic (roomscale.cpp, copied here verbatim as the reference).
static void ref_prestep_share(float dx, float dz, float gx, float gz, float dt, float ex, float ez, float& sx, float& sz)
{
    sx = 0.0f; sz = 0.0f;
    const float elen = std::sqrt(ex * ex + ez * ez);
    if (elen > 1e-4f && dt > 0.0f) {
        const float rx = dx - gx * dt;
        const float rz = dz - gz * dt;
        float along = (rx * ex + rz * ez) / elen;
        const float maxAlong = elen * dt;
        along = along < 0.0f ? 0.0f : (along > maxAlong ? maxAlong : along);
        sx = ex / elen * along;
        sz = ez / elen * along;
    }
}
static void share_along_equals_prestep()
{
    const float cases[][7] = {
        { 0.006f, 0.0f, 0.0f, 0.0f, 0.02f, 0.3f, 0.0f },     // roomscale only, the full step
        { 0.004f, 0.0f, 0.0f, 0.0f, 0.02f, 0.3f, 0.0f },     // a wall cut the step short
        { 0.020f, 0.010f, 0.5f, 0.5f, 0.02f, 0.2f, -0.1f },  // stick + roomscale
        { -0.010f, 0.0f, 0.0f, 0.0f, 0.02f, 0.3f, 0.0f },    // moved against the extra: clamped to 0
        { 0.050f, 0.0f, 0.0f, 0.0f, 0.02f, 0.3f, 0.0f },     // more than |extra| x dt: clamped to it
        { 0.006f, 0.0f, 0.0f, 0.0f, 0.02f, 0.0f, 0.0f },     // no extra: 0
        { 0.006f, 0.0f, 0.0f, 0.0f, 0.0f, 0.3f, 0.0f },      // dt 0: 0
    };
    for (const auto& c : cases) {
        float ax, az, bx, bz;
        ShareAlong(c[0], c[1], c[2], c[3], c[4], c[5], c[6], ax, az);
        ref_prestep_share(c[0], c[1], c[2], c[3], c[4], c[5], c[6], bx, bz);
        CHECK(ax == bx && az == bz);   // bit-identical to the pre-step
    }
    float sx, sz;
    ShareAlong(0.05f, 0.0f, 0.0f, 0.0f, 0.02f, 0.3f, 0.0f, sx, sz);
    CHECK(Near(sx, 0.006f) && sz == 0.0f);                 // |extra| x dt = 0.3 x 0.02
}
static void intraframe_time_recovers_t()
{
    CHECK(Near(IntraframeTime(0.003f, 0.004f, 0.3f, 0.4f), 0.01f));   // vt = v x 10 ms
    CHECK(IntraframeTime(0.003f, 0.0f, 0.0f, 0.0f) == 0.0f);           // a still body: 0
    CHECK(IntraframeTime(-0.003f, 0.0f, 0.3f, 0.0f) == 0.0f);          // backwards: not believed -> 0
    CHECK(Near(IntraframeTime(0.3f, 0.0f, 0.3f, 0.0f), kMaxIntraS));   // 1 s: clamped
}
static void reported_match_is_exact()
{
    const float ring[3][3] = { { 0.1f, 1.6f, -0.2f }, { 0.11f, 1.6f, -0.21f }, { -0.0f, 1.5f, 0.0f } };
    CHECK(MatchReported(ring, 3, -0.11f, 1.6f, 0.21f) == 1);           // the store is (-x, y, -z)
    CHECK(MatchReported(ring, 3, -0.1f, 1.6f, 0.2f) == 0);
    CHECK(MatchReported(ring, 3, 0.11f, 1.6f, -0.21f) == -1);          // NOT negated: must miss
    CHECK(MatchReported(ring, 3, -0.110001f, 1.6f, 0.21f) == -1);      // one ulp-ish off: must miss
    CHECK(MatchReported(ring, 0, -0.1f, 1.6f, 0.2f) == -1);            // empty ring
}

static void body_lock_holds_lean_and_never_drives()
{
    const int rates[] = { 60, 72, 90, 120, 144 };
    for (int rate : rates) {
        StepMode m;
        CHECK(m.Drive() && !m.Bleed());
        StepMode inFlight = m;
        CHECK(m.Set(true, true, kBodyLockMaxCm));
        CHECK(!m.Accept(inFlight));
        CHECK(!m.Set(true, true, kBodyLockMaxCm));
        CHECK(!m.Drive() && !m.Bleed());
        float origin = 0;
        for (int i = 0; i <= rate; ++i) {
            auto frame = m;
            float offset = static_cast<float>(i) / rate - origin;
            bool allow = frame.AllowStep(true, offset, 0);
            auto o = Update(In{offset, 0, 0, 0, !allow, frame.LeanLimitM(0.25f)});
            origin += o.shiftX;
            CHECK(!allow && !m.Accept(frame));
            CHECK(o.cmdX == 0 && o.cmdZ == 0 && o.leanM <= 0.25001f);
            if (i * 4 <= rate) { CHECK(Near(origin, 0) && Near(offset, o.leanM)); }
        }
        CHECK(Near(origin, 0.75f));
        // An already measured step still adjusts the view once.
        auto finalShare = Update(In{0.14f, -0.08f, 0.03f, -0.01f, !m.Drive(), 0.25f});
        CHECK(Near(finalShare.shiftX, 0.03f) && Near(finalShare.shiftZ, -0.01f));
        CHECK(!finalShare.cmdX && !finalShare.cmdZ);
        CHECK(m.Set(false, true, kBodyLockMaxCm));
        CHECK(!m.Drive() && !m.Bleed());
        CHECK(m.Set(false, false, kBodyLockMaxCm));
        CHECK(!m.Drive() && m.Bleed());
    }
}

static void body_lock_release_waits_for_a_neutral_head()
{
    StepMode m;
    const StepMode old = m;
    m.Set(true, true, kBodyLockMaxCm);
    m.Set(true, false, kBodyLockMaxCm);
    CHECK(!m.Accept(old) && !m.Drive());
    StepMode frame = m;
    CHECK(!frame.AllowStep(true, 0.25f, 0));
    CHECK(!frame.AllowStep(true, 0.04f, -0.04f));
    CHECK(!frame.AllowStep(false, 0, 0)); // paused, in a menu or on a ladder
    CHECK(!frame.AllowStep(true, NAN, 0));
    CHECK(!m.Accept(frame));
    CHECK(frame.AllowStep(true, 0.02f, -0.01f));
    CHECK(m.Accept(frame));
    auto o = Update(In{0.02f, -0.01f, 0, 0, !m.Drive(), 0.25f});
    DeadZoneCommand(o.cmdX, o.cmdZ, kCmdDeadZoneM);
    CHECK(o.cmdX == 0 && o.cmdZ == 0);
    auto next = Update(In{0, -0.18f, 0, 0, !m.AllowStep(true, 0, -0.18f), 0.25f});
    DeadZoneCommand(next.cmdX, next.cmdZ, kCmdDeadZoneM);
    CHECK(Near(next.cmdZ, -0.13f));
    m.Set(true, true, kBodyLockMaxCm);
    CHECK(!m.Accept(frame) && !m.Drive());
}

static void body_lock_adjustable_lean()
{
    StepMode mode;
    CHECK(mode.lockLeanCm == 25);
    // A saved zero must never change normal roomscale's limit or drop a command.
    auto previous = mode;
    CHECK(!mode.Set(true, false, 0));
    CHECK(mode.Accept(previous) && Near(mode.LeanLimitM(0.23f), 0.23f));
    CHECK(mode.Set(true, true, 0));
    CHECK(!mode.Accept(previous));
    for (int enabled = 0; enabled <= 1; ++enabled) {
        // Every stop on the slider, including a diagonal with a previous step outstanding.
        for (int limit = 0; limit <= 25; ++limit) {
            mode.Set(enabled != 0, true, limit);
            const float metres = mode.LeanLimitM(0.25f);
            CHECK(Near(metres, limit * 0.01f));
            const bool allow = mode.AllowStep(true, 0.24f, -0.32f);
            const auto o = Update(In{0.26f, -0.33f, 0.02f, -0.01f, !allow, metres});
            CHECK(!allow && !mode.Bleed() && o.cmdX == 0 && o.cmdZ == 0);
            CHECK(Near(o.leanM, metres));
            CHECK(Near(0.26f - o.shiftX, 0.6f * metres));
            CHECK(Near(-0.33f - o.shiftZ, -0.8f * metres));
        }
    }
    // Live reduction absorbs the current lean. Increasing the limit cannot replay it.
    mode.Set(true, true, 10);
    previous = mode;
    const auto a = Update(In{0.08f, 0, 0, 0, true, mode.LeanLimitM(0.25f)});
    CHECK(Near(a.leanM, 0.08f) && a.shiftX == 0);
    CHECK(mode.Set(true, true, 0));
    CHECK(mode.revision != previous.revision && !mode.Accept(previous));
    const auto b = Update(In{0.08f, 0, 0, 0, true, mode.LeanLimitM(0.25f)});
    CHECK(Near(b.shiftX, 0.08f) && b.leanM == 0 && b.cmdX == 0);
    mode.Set(true, true, 25);
    const auto c = Update(In{0.08f - b.shiftX, 0, 0, 0, true, mode.LeanLimitM(0.25f)});
    CHECK(Near(c.shiftX, 0) && Near(c.leanM, 0) && !mode.Drive());
    mode.Set(true, true, -1);
    CHECK(mode.LeanLimitM(0.25f) == 0);
    mode.Set(true, true, 200);
    CHECK(Near(mode.LeanLimitM(0.25f), 0.25f));
    mode.Set(true, false, 0);
    CHECK(Near(mode.LeanLimitM(0.25f), 0.25f));
    CHECK(!mode.AllowStep(true, 0.08f, 0) && mode.AllowStep(true, 0, 0));
    CHECK(mode.AllowStep(true, 0.08f, 0));
}

static void zero_lean_final_pose()
{
    // Slight prediction differences on either side of the 1 mm origin shift.
    for (int i = -20; i <= 20; ++i) {
        const float neck = i * 0.0001f;
        float x = 0.063f + neck, z = -0.042f - neck;
        FinishZeroLean(neck, -neck, x, z);
        CHECK(Near(x, 0.063f) && Near(z, -0.042f));
    }
    float x = 0.4f, z = 0;
    FinishZeroLean(0.4f, 0, x, z);
    FinishZeroLean(NAN, 0, x, z);
    CHECK(x == 0.4f && z == 0);
}

int main()
{
    zero_lean_final_pose();
    body_lock_adjustable_lean();
    body_lock_holds_lean_and_never_drives();
    body_lock_release_waits_for_a_neutral_head();
    share_along_equals_prestep();
    intraframe_time_recovers_t();
    reported_match_is_exact();
    dead_zone_drops_small_commands();
    dead_zone_shortens_along_itself();
    bleed_moves_toward_origin();
    bleed_never_overshoots();
    bleed_off_at_zero_rate();
    stick_deadzone();
    free_walk_tracks_body();
    step_commands_the_body();
    wall_lean_clamps();
    stand_down_no_command();
    tiny_offset_no_command();
    moved_beyond_offset_is_shifted_out();
    std::printf("%s: %d failure(s)\n", g_fail ? "FAILED" : "PASSED", g_fail);
    return g_fail;
}
