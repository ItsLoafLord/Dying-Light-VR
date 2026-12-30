#pragma once

#include <string_view>

namespace dlvr::camera_ui {

enum class CameraSection { Other, Framing, Stabilization, Blur };

inline constexpr CameraSection Group(std::string_view k)
{
    if (k == "mirror" || k == "comfort_desktop_viewer" || k == "comfort_desktop_fov_deg" ||
        k == "comfort_desktop_wide") { return CameraSection::Framing; }
    if (k == "comfort_desktop_smooth_pct" || k == "comfort_desktop_horizon") { return CameraSection::Stabilization; }
    if (k == "comfort_desktop_blur_pct" || k == "comfort_desktop_run_pct" ||
        k == "comfort_desktop_object_pct") { return CameraSection::Blur; }
    return CameraSection::Other;
}

}  // namespace dlvr::camera_ui
