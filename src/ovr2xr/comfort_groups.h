#pragma once

namespace dlvr::comfortui {

struct Section {
    const char* title;
    bool advanced;
    // Store pointers in the section itself. There is no initializer_list
    // backing array to outlive. Reserve a null slot even in the longest row.
    const char* keys[12];
};

// physical/pack.py also reads this table. Keep the same order and Basic /
// Advanced split in the stock launcher's flat list and in the headset.
inline constexpr Section sections[] = {
    { "Body fit", false, {
        "comfort_body_lock", "comfort_body_lock_lean_cm", "roomscale_enable",
        "comfort_body_position_lock", "comfort_body_distance_cm", "comfort_eye_forward_mm"
    }},
    { "Reach & holsters", false, {
        "comfort_reach_assist_cm", "comfort_free_reach_cm", "comfort_climb_reach_cm",
        "comfort_holster_entry_pct", "comfort_holster_dwell_ms"
    }},
    { "Turning", false, {
        "comfort_deadzone_stand_deg", "comfort_deadzone_walk_deg", "comfort_deadzone_sprint_deg",
        "comfort_deadzone_crouch_deg", "comfort_direction_deg"
    }},
    { "Desktop viewer", false, {
        "mirror", "comfort_desktop_viewer", "comfort_desktop_mode", "comfort_desktop_smooth_pct", "comfort_desktop_fov_deg",
        "comfort_desktop_blur_pct", "comfort_desktop_run_pct", "comfort_desktop_object_pct",
        "comfort_desktop_horizon", "comfort_desktop_wide"
    }},
    { "Blur focus", false, {
        "comfort_desktop_focus_aim", "comfort_desktop_focus_x_pct", "comfort_desktop_focus_y_pct",
        "comfort_desktop_focus_radius_pct", "comfort_desktop_focus_fade_pct"
    }},
    { "Turning & movement", true, {
        "comfort_stand_follow_ms", "comfort_walk_follow_ms", "comfort_sprint_follow_ms",
        "comfort_straight_deg", "comfort_down_deg"
    }},
    { "Body centering", true, {
        "comfort_body_alignment_pct", "comfort_body_alignment_return_ms", "comfort_body_side_pct",
        "comfort_body_depth_pct", "comfort_body_return_ms", "comfort_direct_pelvis", "comfort_hip_center_pct",
        "comfort_chest_clearance_cm", "comfort_chest_stability_ms", "comfort_early_posture", "comfort_jump_blend_ms"
    }},
    { "Torso rotation", true, {
        "comfort_vr_torso", "comfort_torso_follow_pct", "comfort_torso_deadzone_deg",
        "comfort_torso_smoothing_ms", "comfort_torso_twist_deg", "comfort_spine_share_pct",
        "comfort_torso_upright", "comfort_torso_grab_lock"
    }},
    { "Arms & holster alignment", true, {
        "comfort_elbow_stability", "comfort_shared_heading", "comfort_armed_heading"
    }},
    { "Camera stabilization", true, {
        "comfort_animation_lock", "comfort_stabilize_pct", "comfort_bob_pct", "comfort_sway_pct",
        "comfort_forced_rotation", "comfort_stairs", "comfort_forward_pct", "comfort_strafe_pct"
    }},
    { "Grounded camera & transitions", true, {
        "comfort_ground_anchor", "comfort_reuse_neutral", "comfort_eye_anchor", "comfort_camera_gap_ms",
        "comfort_parkour_ms", "comfort_crouch_blend_ms"
    }},
    { "Diagnostics", true, {
        "comfort_correction_log", "comfort_motion_trace"
    }},
};

constexpr bool WellFormed()
{
    for (const auto& section : sections) {
        if (!section.title || !section.title[0] || !section.keys[0]) { return false; }
        bool ended = false;
        for (const char* key : section.keys) {
            if (!key) { ended = true; continue; }
            if (ended || !key[0]) { return false; }
        }
        if (!ended) { return false; }
    }
    return true;
}
static_assert(WellFormed(), "VR Comfort sections require contiguous keys and a terminating null");

} // namespace dlvr::comfortui
