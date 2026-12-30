// Exercise the release launcher's own parser and edit path on the packaged schema.
#include "launcher_schema.h"
#include "../ovr2xr/comfort_groups.h"
#include <cstring>
#include <set>
#include <fstream>
#include <iostream>
#include <iterator>

#define CHECK(test) do { if (!(test)) { std::cerr << "Failed at line " << __LINE__ << " " << #test << '\n'; return 1; } } while (0)

int main(int argc, char** argv)
{
    using namespace dlvr::launcher;
    CHECK(argc == 2);
    std::ifstream f(argv[1], std::ios::binary);
    CHECK(f.good());
    const std::string schema((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    std::vector<SchemaRow> rows;
    std::string md5, why;
    if (!ParseSchema(schema, &rows, &md5, &why)) { std::cerr << why << '\n'; return 1; }
    // The launcher groups are parsed from source by pack.py. Walk the
    // compiled C++ table too, in the same order as the first headset open.
    std::set<std::string> seen;
    size_t rowIndex = 1; // The advanced toggle precedes the first section.
    size_t sectionIndex = 0;
    const size_t expected[] = {6, 5, 5, 10, 5, 5, 11, 8, 3, 8, 6, 2};
    for (const auto& section : dlvr::comfortui::sections) {
        CHECK(section.title && *section.title && sectionIndex < std::size(expected));
        size_t count = 0;
        for (const char* key : section.keys) {
            if (!key) break;
            CHECK(*key && rowIndex < rows.size());
            CHECK(std::strcmp(rows[rowIndex].key.c_str(), key) == 0);
            CHECK(seen.insert(key).second);
            CHECK(rows[rowIndex].tab == "comfort");
            if (section.advanced) CHECK(rows[rowIndex].showIfKey == "overlay_advanced");
            ++rowIndex;
            ++count;
        }
        CHECK(count == expected[sectionIndex]);
        ++sectionIndex;
    }
    CHECK(sectionIndex == std::size(expected) && seen.size() == 74 && seen.count("mirror") == 1);
    int framing = 0, stabilization = 0, blur = 0, focus = 0;
    for (const auto& row : rows) {
        const auto group = CameraGroup(row);
        const bool camera = row.key == "mirror" || row.key.rfind("comfort_desktop_", 0) == 0;
        CHECK((group != CameraSection::Other) == camera);
        if (camera) CHECK(seen.count(row.key) && Visible(row, "", rows) && !row.locked && !row.restart);
        if (group == CameraSection::Framing) ++framing;
        if (group == CameraSection::Stabilization) ++stabilization;
        if (group == CameraSection::Blur) ++blur;
        if (group == CameraSection::Focus) ++focus;
    }
    CHECK(framing == 5 && stabilization == 2 && blur == 3 && focus == 5);
    const auto* mode = FindRow(rows, "comfort_desktop_mode");
    const auto* fov = FindRow(rows, "comfort_desktop_fov_deg");
    const auto* radius = FindRow(rows, "comfort_desktop_focus_radius_pct");
    const auto* fade = FindRow(rows, "comfort_desktop_focus_fade_pct");
    CHECK(mode && CameraGroup(*mode) == CameraSection::Framing);
    const std::vector<std::string> names = {"Dual eye (centered)", "Right eye (wide)", "Left eye (wide)", "Single eye (centered)"};
    CHECK(mode->items == names && CurrentValue(*mode, "") == "0" && fov && CurrentValue(*fov, "") == "100");
    CHECK(radius && fade && CameraGroup(*radius) == CameraSection::Focus && CameraGroup(*fade) == CameraSection::Focus);
    CHECK(CurrentValue(*radius, "") == "7.5" && CurrentValue(*fade, "") == "34.5");
    CHECK(radius->type == "float" && radius->lo == 0 && radius->hi == 50 && radius->items.empty());
    CHECK(fade->type == "float" && fade->lo == 0 && fade->hi == 100 && fade->items.empty());
    auto cameraEdits = ApplyEdits("", rows, {{radius->key,"12.25"}, {fade->key,"0"}, {fov->key,"87"}});
    for (const char* value : {"0", "1", "2", "3", "0"}) {
        cameraEdits = ApplyEdits(cameraEdits, rows, {{mode->key,value}, {"comfort_desktop_focus_aim","0"}});
        CHECK(CurrentValue(*mode, cameraEdits) == value && CurrentValue(*fov, cameraEdits) == "87");
        CHECK(CurrentValue(*radius, cameraEdits) == "12.25" && CurrentValue(*fade, cameraEdits) == "0");
    }
    const auto* hud = FindRow(rows, "ui_hud_follow_deg");
    CHECK(hud && hud->tab == "hud" && hud->section == "hud_panel" && hud->lo == 1 && hud->hi == 120);
    CHECK(CurrentValue(*hud, "") == "1");
    for (const char* value : {"1", "15", "120"}) {
        auto edits = ApplyEdits("comfort_deadzone_stand_deg=5\r\n", rows, {{hud->key, value}});
        CHECK(CurrentValue(*hud, edits) == value && edits.find("comfort_deadzone_stand_deg=5") != std::string::npos);
    }
    CHECK(CurrentValue(*hud, ApplyEdits("", rows, {{hud->key,"0"}})) == "1");
    CHECK(CurrentValue(*hud, ApplyEdits("", rows, {{hud->key,"121"}})) == "120");
    std::cout << "Checked 74 menu keys, 15 Desktop Camera controls and HUD follow from 1 to 120 degrees.\n";
    const auto* lean = FindRow(rows, "comfort_body_lock_lean_cm");
    const auto* room = FindRow(rows, "roomscale_enable");
    CHECK(lean && room && lean->tab == "comfort" && lean->section == "main");
    CHECK(lean->type == "int" && lean->items.empty() && !lean->restart && !lean->locked);
    const auto* advanced = FindRow(rows, "overlay_advanced");
    const auto* hidden = FindRow(rows, "comfort_torso_twist_deg");
    std::string cfg = "roomscale_enable=1\r\n";
    CHECK(advanced && hidden && advanced->type == "bool" && advanced->tab == "comfort");
    CHECK(CurrentValue(*advanced, cfg) == "0" && Visible(*advanced, cfg, rows) && !Visible(*hidden, cfg, rows));
    for (const char* key : {"comfort_eye_forward_mm", "comfort_desktop_viewer", "comfort_desktop_smooth_pct",
                            "comfort_desktop_fov_deg", "comfort_desktop_blur_pct", "comfort_desktop_run_pct",
                            "comfort_desktop_object_pct", "comfort_desktop_horizon",
                            "comfort_desktop_wide", "comfort_desktop_mode", "comfort_desktop_focus_aim",
                            "comfort_desktop_focus_x_pct", "comfort_desktop_focus_y_pct",
                            "comfort_desktop_focus_radius_pct", "comfort_desktop_focus_fade_pct",
                            "comfort_free_reach_cm", "comfort_climb_reach_cm",
                            "comfort_holster_entry_pct", "comfort_holster_dwell_ms"}) {
        const auto* row = FindRow(rows, key);
        CHECK(row && Visible(*row, cfg, rows));
        auto test = ApplyEdits(cfg, rows, {{key,"999"}});
        CHECK(CurrentValue(*row,test) == std::to_string(static_cast<int>(row->hi)));
        test = ApplyEdits(test, rows, {{key,row->type == "bool" ? "0" : "-1"}});
        CHECK(CurrentValue(*row,test) == std::to_string(static_cast<int>(row->lo)));
        test = ApplyEdits(test, rows, {{advanced->key, "1"}, {hidden->key,"23"}});
        CHECK(Visible(*hidden,test,rows) && Visible(*row,test,rows) && CurrentValue(*row,test) == std::to_string(static_cast<int>(row->lo)));
        test = ApplyEdits(test, rows, {{advanced->key, "0"}});
        CHECK(!Visible(*hidden,test,rows) && CurrentValue(*hidden,test) == "23" && CurrentValue(*row,test) == std::to_string(static_cast<int>(row->lo)));
    }
    cfg = ApplyEdits(cfg, rows, {{advanced->key,"1"}});
    const auto* direction = FindRow(rows, "comfort_direction_deg");
    const auto* straight = FindRow(rows, "comfort_straight_deg");
    CHECK(direction && straight && direction->tab == "comfort" && direction->section == "main");
    CHECK(direction->type == "int" && direction->items.empty() && direction->lo == 0 && direction->hi == 30);
    CHECK(!direction->restart && !direction->locked && Visible(*direction, cfg, rows));
    CHECK(CurrentValue(*direction, cfg) == "5" && CurrentValue(*straight, cfg) == "15");
    for (const auto& setting : std::vector<std::pair<std::string, std::string>>{
        {"comfort_deadzone_walk_deg", "5"}, {"comfort_deadzone_sprint_deg", "5"},
        {"comfort_deadzone_crouch_deg", "12"}, {"comfort_walk_follow_ms", "60"},
        {"comfort_sprint_follow_ms", "60"}, {"comfort_body_lock", "1"}}) {
        const auto* row = FindRow(rows, setting.first);
        CHECK(row && CurrentValue(*row, cfg) == setting.second);
    }
    for (int i = 30; i >= 0; --i) {
        cfg = ApplyEdits(cfg, rows, {{direction->key, std::to_string(i)}});
        CHECK(CurrentValue(*direction, cfg) == std::to_string(i) && CurrentValue(*straight, cfg) == "15");
    }
    struct Control { const char* key; const char* value; int high; int low = 0; };
    const Control controls[] = {
        {"comfort_eye_forward_mm","15",40,0},
        {"comfort_desktop_viewer","1",1,0},
        {"comfort_desktop_smooth_pct","50",100,0},
        {"comfort_desktop_mode","0",3,0},
        {"comfort_desktop_fov_deg","100",120,50},
        {"comfort_desktop_focus_aim","1",1,0},
        {"comfort_desktop_focus_x_pct","50",100,0},
        {"comfort_desktop_focus_y_pct","50",100,0},
        {"comfort_desktop_blur_pct","0",100,0},
        {"comfort_desktop_run_pct","55",100,0},
        {"comfort_desktop_object_pct","35",100,0},
        {"comfort_desktop_horizon","0",1,0},
        {"comfort_desktop_wide","1",1,0},
        {"comfort_body_alignment_pct","100",100},
        {"comfort_body_alignment_return_ms","120",250},
        {"comfort_vr_torso","1",1},
        {"comfort_torso_follow_pct","100",100},
        {"comfort_torso_deadzone_deg","0",40},
        {"comfort_torso_smoothing_ms","0",250},
        {"comfort_torso_twist_deg","35",70},
        {"comfort_torso_upright","1",1},
        {"comfort_torso_grab_lock","1",1},
        {"comfort_body_position_lock","1",1},
        {"comfort_body_side_pct","100",100},
        {"comfort_body_depth_pct","100",100},
        {"comfort_body_distance_cm","18",25},
        {"comfort_body_return_ms","120",500},
        {"comfort_spine_share_pct","65",100},
        {"comfort_chest_stability_ms","80",250},
        {"comfort_jump_blend_ms","120",300},
        {"comfort_reach_assist_cm","4",10},
        {"comfort_elbow_stability","1",1},
        {"comfort_free_reach_cm","2",6},
        {"comfort_climb_reach_cm","2",6},
        {"comfort_holster_entry_pct","50",100},
        {"comfort_holster_dwell_ms","80",300},
        {"comfort_direct_pelvis","1",1},
        {"comfort_hip_center_pct","100",100},
        {"comfort_chest_clearance_cm","18",25},
        {"comfort_shared_heading","1",1}, {"comfort_armed_heading","1",1},
        {"comfort_down_deg","65",75}, {"comfort_eye_anchor","0",1}, {"comfort_ground_anchor","1",1},
        {"comfort_camera_gap_ms","80",150}, {"comfort_forward_pct","100",100},
        {"comfort_crouch_blend_ms","100",250},
        {"comfort_reuse_neutral","1",1},
        {"comfort_early_posture","1",1},
        {"comfort_parkour_ms","150",300},
        {"comfort_correction_log","1",1},
        {"comfort_motion_trace","0",1}
    };
    for (const auto& c : controls) {
        const auto* r = FindRow(rows, c.key);
        CHECK(r && r->tab=="comfort" && r->section=="main" && !r->locked && !r->restart);
        CHECK(r->type == (c.high == 1 ? "bool" : "int"));
        CHECK(Visible(*r, cfg, rows) && CurrentValue(*r,cfg)==c.value);
        if (c.high > 1) { CHECK(r->lo == c.low && r->hi == c.high); }
        cfg = ApplyEdits(cfg, rows, {{c.key,std::to_string(c.high)}});
        CHECK(CurrentValue(*r,cfg)==std::to_string(c.high));
        cfg = ApplyEdits(cfg, rows, {{c.key,std::to_string(c.low)}});
        CHECK(CurrentValue(*r,cfg)==std::to_string(c.low));
    }
    const auto* strafe = FindRow(rows, "comfort_strafe_pct");
    CHECK(strafe && strafe->tab == "comfort" && !strafe->locked && !strafe->restart);
    CHECK(strafe->lo == 0 && strafe->hi == 100 && CurrentValue(*strafe, cfg) == "100");
    cfg = ApplyEdits(cfg, rows, {{strafe->key, "0"}});
    CHECK(CurrentValue(*strafe, cfg) == "0" && CurrentValue(*straight, cfg) == "15");
    const auto* stand = FindRow(rows, "comfort_deadzone_stand_deg");
    const auto* rate = FindRow(rows, "comfort_stand_follow_ms");
    CHECK(stand && rate && rate->tab == "comfort" && rate->section == "main");
    CHECK(rate->type == "int" && !rate->locked && !rate->restart && Visible(*rate, cfg, rows));
    CHECK(CurrentValue(*rate, cfg) == "30" && CurrentValue(*stand, cfg) == "5");
    for (int i = 0; i <= 250; ++i) {
        cfg = ApplyEdits(cfg, rows, {{rate->key, std::to_string(i)}});
        CHECK(CurrentValue(*rate, cfg) == std::to_string(i) && CurrentValue(*stand, cfg) == "5");
    }
    cfg = ApplyEdits(cfg, rows, {{stand->key, "12"}, {rate->key, "0"}});
    CHECK(CurrentValue(*stand, cfg) == "12" && CurrentValue(*rate, cfg) == "0");
    const auto* anim = FindRow(rows, "comfort_animation_lock");
    CHECK(anim && anim->tab == "comfort" && anim->section == "main");
    CHECK(anim->type == "bool" && !anim->restart && !anim->locked && Visible(*anim, cfg, rows));
    CHECK(CurrentValue(*anim, cfg) == "1");
    cfg = ApplyEdits(cfg, rows, {{anim->key, "0"}});
    CHECK(CurrentValue(*anim, cfg) == "0");
    CHECK(Visible(*lean, cfg, rows) && !Visible(*room, cfg, rows));
    CHECK(CurrentValue(*lean, cfg) == "0");
    cfg = ApplyEdits(cfg, rows, {{"comfort_body_lock", "0"}});
    CHECK(!Visible(*lean, cfg, rows) && Visible(*room, cfg, rows));
    cfg = ApplyEdits(cfg, rows, {{"comfort_body_lock", "1"}});
    CHECK(Visible(*lean, cfg, rows) && !Visible(*room, cfg, rows));
    for (int i = 25; i >= 0; --i) {
        cfg = ApplyEdits(cfg, rows, {{lean->key, std::to_string(i)}});
        CHECK(CurrentValue(*lean, cfg) == std::to_string(i));
    }
    cfg = ApplyEdits(cfg, rows, {{"comfort_body_lock", "0"}});
    CHECK(!Visible(*lean, cfg, rows) && Visible(*room, cfg, rows) && CurrentValue(*room, cfg) == "1");
    cfg = ApplyEdits(cfg, rows, {{"comfort_body_lock", "1"}});
    CHECK(Visible(*lean, cfg, rows) && CurrentValue(*lean, cfg) == "0");
    CHECK(Visible(*anim, cfg, rows) && CurrentValue(*anim, cfg) == "0");
    cfg = ApplyEdits(cfg, rows, {{anim->key, "1"}});
    CHECK(CurrentValue(*anim, cfg) == "1" && CurrentValue(*lean, cfg) == "0");
    CHECK(Visible(*rate, cfg, rows) && CurrentValue(*rate, cfg) == "0" && CurrentValue(*stand, cfg) == "12");
    CHECK(CurrentValue(*direction, cfg) == "0" && CurrentValue(*straight, cfg) == "15");
    CHECK(CurrentValue(*FindRow(rows, "comfort_crouch_blend_ms"), cfg) == "0");
    const auto* alignment = FindRow(rows, "comfort_body_alignment_pct");
    CHECK(alignment && alignment->items.empty() && CurrentValue(*alignment, cfg) == "0");
    const auto* pelvis = FindRow(rows, "comfort_direct_pelvis");
    const auto* hips = FindRow(rows, "comfort_hip_center_pct");
    const auto* chest = FindRow(rows, "comfort_chest_clearance_cm");
    CHECK(pelvis && hips && chest);
    CHECK(CurrentValue(*pelvis, cfg) == "0" && CurrentValue(*hips, cfg) == "0" && CurrentValue(*chest, cfg) == "0");
    cfg = ApplyEdits(cfg, rows, {{hips->key, "42"}, {chest->key, "11"}});
    for (int i = 100; i >= 0; --i) {
        cfg = ApplyEdits(cfg, rows, {{alignment->key, std::to_string(i)}});
        CHECK(CurrentValue(*alignment, cfg) == std::to_string(i));
        CHECK(CurrentValue(*pelvis, cfg) == "0" && CurrentValue(*hips, cfg) == "42" && CurrentValue(*chest, cfg) == "11");
        CHECK(CurrentValue(*anim, cfg) == "1" && CurrentValue(*stand, cfg) == "12" && CurrentValue(*rate, cfg) == "0");
        CHECK(CurrentValue(*direction, cfg) == "0" && CurrentValue(*lean, cfg) == "0");
    }
    const auto* parkour = FindRow(rows, "comfort_parkour_ms");
    for (int i = 0; i <= 300; ++i) {
        cfg = ApplyEdits(cfg, rows, {{parkour->key, std::to_string(i)}});
        CHECK(CurrentValue(*parkour, cfg) == std::to_string(i));
        CHECK(CurrentValue(*FindRow(rows, "comfort_camera_gap_ms"), cfg) == "0");
        CHECK(CurrentValue(*FindRow(rows, "comfort_crouch_blend_ms"), cfg) == "0");
    }
    cfg = ApplyEdits(cfg, rows, {{"comfort_correction_log", "1"}, {"comfort_early_posture", "1"}});
    CHECK(CurrentValue(*FindRow(rows, "comfort_correction_log"), cfg) == "1");
    CHECK(CurrentValue(*FindRow(rows, "comfort_motion_trace"), cfg) == "0");
    CHECK(CurrentValue(*FindRow(rows, "comfort_early_posture"), cfg) == "1");
    CHECK(CurrentValue(*FindRow(rows, "comfort_reuse_neutral"), cfg) == "0");
    // Enabling the new mode must preserve saved zeros, steering and camera settings.
    cfg = ApplyEdits(cfg, rows, {{"comfort_vr_torso","1"}, {alignment->key,"100"},
                                 {"comfort_torso_follow_pct","84"}, {"comfort_torso_twist_deg","27"}});
    for (const char* active : {"0", "1"}) {
        cfg = ApplyEdits(cfg, rows, {{"comfort_vr_torso",active}});
        CHECK(CurrentValue(*FindRow(rows,"comfort_vr_torso"),cfg) == active);
        CHECK(CurrentValue(*FindRow(rows,"comfort_torso_follow_pct"),cfg) == "84");
        CHECK(CurrentValue(*FindRow(rows,"comfort_torso_twist_deg"),cfg) == "27");
        CHECK(CurrentValue(*FindRow(rows,"comfort_torso_deadzone_deg"),cfg) == "0");
        CHECK(CurrentValue(*FindRow(rows,"comfort_torso_smoothing_ms"),cfg) == "0");
        CHECK(CurrentValue(*FindRow(rows,"comfort_torso_upright"),cfg) == "0");
        CHECK(CurrentValue(*FindRow(rows,"comfort_spine_share_pct"),cfg) == "0");
        CHECK(CurrentValue(*FindRow(rows,"comfort_chest_stability_ms"),cfg) == "0");
        CHECK(CurrentValue(*FindRow(rows,"comfort_jump_blend_ms"),cfg) == "0");
        CHECK(CurrentValue(*FindRow(rows,"comfort_reach_assist_cm"),cfg) == "0");
        CHECK(CurrentValue(*FindRow(rows,"comfort_elbow_stability"),cfg) == "0");
        CHECK(CurrentValue(*FindRow(rows,"comfort_torso_grab_lock"),cfg) == "0");
        CHECK(CurrentValue(*direction,cfg) == "0" && CurrentValue(*stand,cfg) == "12");
        CHECK(CurrentValue(*anim,cfg) == "1" && CurrentValue(*lean,cfg) == "0");
    }
    // The visible body and physical roomscale locks have independent toggles.
    for (const char* active : {"1", "0", "1"}) {
        cfg = ApplyEdits(cfg, rows, {{"comfort_body_position_lock",active}});
        CHECK(CurrentValue(*FindRow(rows,"comfort_body_position_lock"),cfg) == active);
        CHECK(CurrentValue(*FindRow(rows,"comfort_body_side_pct"),cfg) == "0");
        CHECK(CurrentValue(*FindRow(rows,"comfort_body_depth_pct"),cfg) == "0");
        CHECK(CurrentValue(*FindRow(rows,"comfort_body_distance_cm"),cfg) == "0");
        CHECK(CurrentValue(*FindRow(rows,"comfort_body_return_ms"),cfg) == "0");
        CHECK(CurrentValue(*FindRow(rows,"comfort_body_lock"),cfg) == "1");
        CHECK(CurrentValue(*FindRow(rows,"comfort_vr_torso"),cfg) == "1");
        CHECK(CurrentValue(*hips,cfg) == "42" && CurrentValue(*chest,cfg) == "11");
    }
    cfg = ApplyEdits(cfg, rows, {{"comfort_body_side_pct","69"}, {"comfort_body_depth_pct","43"},
                                 {"comfort_body_distance_cm","30"}, {"comfort_body_return_ms","600"}});
    CHECK(CurrentValue(*FindRow(rows,"comfort_body_side_pct"),cfg) == "69");
    CHECK(CurrentValue(*FindRow(rows,"comfort_body_depth_pct"),cfg) == "43");
    CHECK(CurrentValue(*FindRow(rows,"comfort_body_distance_cm"),cfg) == "25");
    CHECK(CurrentValue(*FindRow(rows,"comfort_body_return_ms"),cfg) == "500");
    CHECK(CurrentValue(*FindRow(rows,"comfort_body_alignment_return_ms"),cfg) == "0");
    std::cout << "Build 24 menu, dual eye, blur focus, reach and holster settings, Body Position Lock, animation controls, independent VR torso, calibration, parkour, diagnostics, body alignment, independent movement angle, follow rates, Body Lock, camera lock, crouch transition and saved zeros passed.\n";
}
