// Included inside boneblend.cpp's playertail namespace. Game thread only.
// This pass runs once after the game's spine animation, before either arm.
namespace visiblebody {
namespace ba = ::dlvr::alignment;

struct Rig {
    uintptr_t model = 0;
    LONG sequence = 0;
    int id[ba::Count]{};
    ba::Edits edits{};

    bool current() const
    {
        return model && sequence == g_emSeq && ElemMapIsFor(model) &&
               model == reinterpret_cast<uintptr_t>(BoneProbeCapturedModel());
    }

    bool bind(uintptr_t m, LONG seq)
    {
        if (current() && model == m && sequence == seq) { return true; }
        if (!m || !ElemMapIsFor(m) || !g_elemParent || !rootyawhold::g_set || !g_emArmsOk) { return false; }
        // The mesh may change during a load or outfit switch. Resolve by
        // name, then validate each link used by the rigid transform.
        void* obj = reinterpret_cast<void*>(m);
        for (int i = 1; i <= 7; ++i) {
            if (E6(i) < 0 || E6(i-1) < 0 || SafeElemParent(obj,E6(i)) != E6(i-1)) { return false; }
        }
        const int children[] = {37,8,73,9,45}; // neck, eye, reference, both clavicles
        for (int p6 : children) {
            if (E6(p6) < 0 || SafeElemParent(obj,E6(p6)) != E6(7)) { return false; }
        }
        id[ba::Hips] = E6(1);
        id[ba::Spine] = E6(2);
        id[ba::Lower] = E6(3);
        id[ba::Middle] = E6(4);
        id[ba::Upper] = E6(5);
        id[ba::Chest] = E6(6);
        id[ba::Neck] = E6(37);
        id[ba::Eye] = E6(8);
        id[ba::Reference] = E6(73);
        model = m;
        sequence = seq;
        return current();
    }

    bool read(int i, float* dst) const
    {
        return current() && ReadAccessorMtx(g_getLocal,model,id[i],dst) && ba::Valid(dst);
    }
    bool write(int i, const float* src) const
    {
        return current() && rootyawhold::g_set &&
               rootyawhold::SetLocalSafe(reinterpret_cast<void*>(model),id[i],src);
    }
    bool world(int e, float* dst) const
    {
        return current() && ReadAccessorMtx(g_getWorld,model,e,dst) && ba::Valid(dst);
    }
    bool matches(int e, const float* wanted) const
    {
        float actual[12];
        return world(e,actual) && ba::ClosePose(actual,wanted);
    }
};
Rig rig;
ba::Contact contact;
ba::Posture posture;
jump17::Continuity continuity;
jump17::Continuity position;
torso::Filter headingFilter;
ba::ChestFilter chestFilter;

// Never undo an intervening animation or carry a pose across character
// generations. Restore before the engine reads any locals for the next eye.
void Begin(void* ent)
{
    aim = {};
    trace = {};
    g_groundTrace = {};
    contact = {};
    posture = {};
    if (!rig.model) { return; }
    if (!rig.current() || PlgStale()) {
        rig = {}; continuity = {}; position = {}; headingFilter = {}; chestFilter = {}; return;
    }
    if (!rig.edits.pending || reinterpret_cast<uintptr_t>(rootyawhold::VisModel(ent)) != rig.model) { return; }
    if (!rig.edits.restore([](int i,float* m) { return rig.read(i,m); },
                           [](int i,const float* m) { return rig.write(i,m); })) {
        trace.reason = "restore";
    }
}

const char* Blocked(void* ent, uintptr_t& owner, bool* stationary = nullptr, bool* jump = nullptr)
{
    namespace follow = camyaw::follow;
    if (!aim.model || !aim.owner) { return "reference"; }
    if (rig.edits.pending) { return "restore"; }
    if (!ComfortBodyFollowsHead || g_emSeq != aim.sequence || PlgStale() ||
        reinterpret_cast<uintptr_t>(rootyawhold::VisModel(ent)) != aim.model) { return "ownership"; }
    if (!HtvOwner(reinterpret_cast<__int64>(ent),owner) || owner != aim.owner) { return "owner"; }
    const auto grips = follow::ReadGrips(owner);
    const auto& frame = follow::g_torsoFrame;
    const auto& cfg = physical::tuning;
    const auto ms = GetTickCount64();
    const bool fixed = follow::g_cf.holding || follow::g_constrained || grips.any();
    bool allowTwist = false;
    if (stationary && cfg.vrTorso && !cfg.torsoGrabLock && frame.interaction &&
        frame.fresh(owner,follow::g_motionTick,ms) && follow::g_cf.obj == owner && follow::g_cf.holding &&
        grips.interaction && !grips.climbMask && !grips.native) {
        float sx = 0, sy = 0;
        allowTwist = GetControllerStick(kLeftHand,sx,sy) && sx*sx+sy*sy <= .20f*.20f;
    }
    if (fixed && !allowTwist) { return "grip"; }
    if (!allowTwist && (!follow::g_htvValid || follow::g_htvObj != aim.owner ||
                        ms-follow::g_htvMs > 100)) { return "ownership"; }
    if (stationary) { *stationary = allowTwist; }
    const bool returning = follow::g_cf.catchingUp;
    const bool climbing = RigClimbStateBlocked() || ClimbOwnsArms() || ClimbActive() || itemrel::g_climbOn;
    // Only the post-animation visual pass requests a blend. DirectPelvis
    // still yields immediately on every jump, as do all fixed holds.
    const bool blend = jump17::BlendAllowed(itemrel::g_rhJumpType,cfg.jumpBlendMs,jump != nullptr,
                                            cfg.vrTorso && aim.column == 1,fixed);
    if (jump) { *jump = blend; }
    const bool special = itemrel::RhDefOn() || (itemrel::RhVaultOn() && !blend) || itemrel::g_rhReaction >= 0 ||
                         itemrel::g_repairOn || BreakoutPlayerGrabbed() || CamHookLocalInVehicle();
    const bool menu = uipin::GameMenuOpen() || CalibScreenActive() || OverlayVisible();
    if (!ba::Allowed(allowTwist || ComfortOnFoot(),fixed && !allowTwist,returning,climbing,special,menu)) {
        return fixed ? "grip" : returning ? "release" : climbing ? "climb" :
               special ? "action" : menu ? "menu" : "native";
    }
    return nullptr;
}

// Called only for the local native stand-rotation decision. Re-check
// grips and scripted actions here and again after the native update.
bool DirectPelvis(void* ent)
{
    uintptr_t owner = 0;
    if (SceneStandDownOn() || PauseFreezeOn() || Blocked(ent,owner)) { return false; }
    uintptr_t walk = 0, body = 0;
    float pivot[3]{};
    bool uncertain = false;
    const auto issue = RoomscaleGroundSample(owner,walk,body,pivot,uncertain);
    return !issue.reason && !uncertain && walk && body;
}

const char* Apply(void* ent, TrackingAnchor& anchor)
{
    namespace follow = camyaw::follow;
    // Commit the next weight only if the pose is verified or already aligned.
    auto next = continuity;
    continuity = {};
    auto nextPosition = position;
    position = {};
    auto chest = chestFilter;
    chestFilter = {};
    auto filter = headingFilter;
    headingFilter = {};
    const auto& cfg = physical::tuning;
    const int pct = cfg.alignmentPct;
    if (pct <= 0) { return "off"; }
    uintptr_t owner = 0;
    bool stationary = false, jumping = false;
    if (const auto reason = Blocked(ent,owner,&stationary,&jumping)) { return reason; }
    const auto& frame = follow::g_torsoFrame;
    const bool independent = cfg.vrTorso && aim.column == 1;
    if (independent && (!frame.fresh(owner,follow::g_motionTick,GetTickCount64()) ||
                        !HeadPoseValidNow() || frame.interaction != stationary)) { return "tracking"; }
    if (stationary && !independent) { return "grip"; }
    uintptr_t walk = 0, body = 0;
    float pivot[3]{};
    bool uncertain = false;
    const auto issue = RoomscaleGroundSample(owner,walk,body,pivot,uncertain);
    if (issue.reason || (stationary && uncertain)) { return "ground"; }
    if (!rig.bind(aim.model,aim.sequence)) { return "hierarchy"; }
    const ba::Contact now{owner,reinterpret_cast<uintptr_t>(ent),walk,body,follow::g_motionTick};
    const auto stamp = GetTickCount64();
    if (stamp-next.body.stamp > 80) { filter = {}; chest = {}; }
    trace.jumping = jumping;
    trace.gain = next.advance(now,stamp,follow::g_motionDt,
                              cfg.alignmentReturnMs,uncertain,contact,jumping,cfg.jumpBlendMs);
    if (trace.gain <= 0) { return jumping ? "jump-air" : "ground"; }
    trace.contactMatched = uncertain;

    // Read *all* current locals first. World-posed spine links can still
    // require a local rebuild from their original parent on this tick.
    ba::Locals before;
    ba::Sample sample;
    float local[12];
    if (!ReadAccessorMtx(g_getLocal,aim.model,E6(7),local) || !ba::Valid(local)) { return "spine"; }
    for (int i = 0; i < ba::Count; ++i) {
        if (!rig.read(i,before.m[i]) || !rig.world(rig.id[i],sample.world[i])) { return "read"; }
    }
    if (!rig.world(E6(0),sample.root) || !rig.world(E6(7),sample.top)) { return "read"; }
    trace.column = aim.column;
    trace.target = aim.target / ba::rad;
    ba::Result result;
    torso::Pose pose;
    bool change = false;
    if (independent) {
        const auto goal = filter.step(frame,cfg,aim.target,now,follow::g_motionDt);
        trace.headTarget = goal.head/ba::rad;
        trace.bodyTarget = goal.body/ba::rad;
        // A fresh fit is required on every tick. Release the position
        // constraint even for a stationary grip that allows a visual turn.
        // Run recovery in parallel with alignment, without double fading.
        auto fitPose = posture;
        const auto limits = torso::CrouchHandoff(sample,posture,now,cfg,stationary,jumping);
        trace.guard = limits.reason;
        trace.tiltLimit = limits.alignment;
        trace.fitLimit = limits.position;
        const bool haveFit = !stationary && cfg.lockPosition() && posture.usable(now,true);
        if (haveFit) {
            nextPosition.advance(now,stamp,follow::g_motionDt,cfg.bodyReturnMs,
                                 uncertain,contact,jumping,cfg.jumpBlendMs);
        }
        auto& recovery = nextPosition.body.last.weight;
        limits.apply(next.body.last.weight,recovery,fitPose);
        trace.gain = next.body.last.weight;
        if (trace.gain <= 0) { return "chest-tilt"; }
        const float fit = std::fmin(trace.gain,fitPose.contact.weight);
        const float fraction = haveFit && fit > 0 ? std::fmin(1.f,recovery/fit) : 0;
        change = torso::Prepare(sample,pivot,goal,cfg,trace.gain,fitPose,now,result,pose,&chest,
                                follow::g_motionDt,fraction);
        if (result.fitIssue) { trace.guard = result.fitIssue; }
        trace.target = pose.target/ba::rad;
    } else {
        change = ba::Prepare(sample,pivot,aim.column,aim.target,pct,result,trace.gain,&posture,now);
    }
    trace.before = result.before / ba::rad;
    if (!change && !result.aligned) { return result.issue ? result.issue : "pose"; }

    // Let the engine propagate the changes through its own hierarchy.
    // Reject the entire edit if a view target moves or a later pose wins.
    const bool ok = !change || rig.edits.commit(before,result.local,
        [](int i,const float* m) { return rig.write(i,m); },
        [&]() {
            for (int i = ba::Neck; i < ba::Count; ++i) {
                if (!rig.matches(rig.id[i],sample.world[i])) { return false; }
            }
            return rig.matches(rig.id[ba::Hips],result.hips) &&
                   rig.matches(E6(6),result.chest) && rig.matches(E6(7),result.top);
        },result.fitted,stationary,result.shared);
    if (!ok) { return "rollback"; }
    continuity = next;
    if (result.positionLocked) {
        position = nextPosition;
        trace.positionGain = std::fmin(nextPosition.body.last.weight,std::fmin(trace.gain,posture.contact.weight))
                             * physical::Percent(cfg.alignmentPct);
        trace.positionLimited = result.positionLimited;
    }
    // Same-tick distances after verification. Do not use the renderer's
    // previous view to measure this update, or feed metrics into the solve.
    if ((cfg.correctionLog || cfg.motionTrace) && independent && !stationary && posture.usable(now,true)) {
        const auto& m = change ? result.chest : sample.world[ba::Chest];
        const float length = std::hypot(m[1],m[9]);
        if (length > .25f && std::isfinite(posture.eye[0]) && std::isfinite(posture.eye[2])) {
            const float lx=m[1]/length, lz=m[9]/length;
            const float cx=m[3]-posture.eye[0], cz=m[11]-posture.eye[2];
            const float ex=posture.eye[0]-pivot[0], ez=posture.eye[2]-pivot[2];
            trace.chestLeft = cx*lx+cz*lz;
            trace.chestBack = cx*lz-cz*lx;
            trace.eyeLeft = ex*lx+ez*lz;
            trace.eyeForward = ez*lx-ex*lz;
            trace.measured = true;
        }
    }
    if (independent) {
        headingFilter = filter;
        chestFilter = chest;
        trace.chestDamping = chest.damping;
        trace.sharedDeg = pose.shared/ba::rad;
        trace.independent = true;
        trace.spineTwist = pose.twist/ba::rad;
        trace.hipAssist = pose.assist/ba::rad;
        trace.uprightDeg = pose.tilt/ba::rad;
        // Native elbow poles take over as the visual alignment fades.
        anchor.armYawDelta = pose.armDelta * trace.gain;
        anchor.freeTorso = stationary ? 0.f : trace.gain * physical::Percent(cfg.alignmentPct);
        trace.armDelta = anchor.armYawDelta/ba::rad;
    }
    if (!change && !independent) { return "aligned"; }
    anchor.model = aim.model;
    anchor.sequence = aim.sequence;
    std::memcpy(anchor.spine,sample.top,sizeof anchor.spine);
    trace.applied = result.turn / ba::rad;
    trace.centerX = result.centerX;
    trace.centerZ = result.centerZ;
    trace.bend = result.bend / ba::rad;
    trace.clearance = result.clearance;
    return change ? "applied" : "aligned";
}

bool Align(void* ent, TrackingAnchor& anchor)
{
    trace.reason = Apply(ent,anchor);
    static unsigned applied = 0, skipped = 0, rollback = 0, calls = 0, allowed = 0, direct = 0;
    calls += trace.pelvisCalls;
    allowed += trace.pelvisAllowed;
    direct += trace.pelvisDirect;
    static ULONGLONG next = 0;
    const auto now = GetTickCount64();
    if (anchor.model) { ++applied; }
    else if (std::strcmp(trace.reason,"rollback") == 0) { ++rollback; }
    else { ++skipped; }
    if (now >= next) {
        LOG("[BODYALIGN] strength=%d applied=%u skipped=%u rollback=%u current=%s pelvisCalls=%u allowed=%u direct=%u",
            physical::tuning.alignmentPct,applied,skipped,rollback,trace.reason,calls,allowed,direct);
        next = now + 5000;
        applied = skipped = rollback = calls = allowed = direct = 0;
    }
    return anchor.model != 0;
}
} // namespace visiblebody
