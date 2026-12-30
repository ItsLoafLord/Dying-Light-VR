#pragma once

#include <string_view>

namespace dlvr::camera_ui {

enum class CameraSection { Other, Framing, Stabilization, Blur, Focus };

inline constexpr CameraSection Group(std::string_view k)
{
    if (k == "mirror" || k == "comfort_desktop_viewer" || k == "comfort_desktop_fov_deg" ||
        k == "comfort_desktop_mode" || k == "comfort_desktop_wide") { return CameraSection::Framing; }
    if (k == "comfort_desktop_smooth_pct" || k == "comfort_desktop_horizon") { return CameraSection::Stabilization; }
    if (k == "comfort_desktop_blur_pct" || k == "comfort_desktop_run_pct" ||
        k == "comfort_desktop_object_pct") { return CameraSection::Blur; }
    if (k == "comfort_desktop_focus_aim" || k == "comfort_desktop_focus_x_pct" ||
        k == "comfort_desktop_focus_y_pct" || k == "comfort_desktop_focus_radius_pct" ||
        k == "comfort_desktop_focus_fade_pct") { return CameraSection::Focus; }
    return CameraSection::Other;
}

}  // namespace dlvr::camera_ui
