#pragma once
// Desktop-only view rendered into the game's existing mirror texture.
// Gameplay can reproject the two source views into one centered picture.
// The menu and plain mirror retain their original single-eye crop.

// Setting `mirror` (Desktop Camera): on = live, at most kLivePerSec per second. Off = only the overlay's backdrop (every 8th submit while the
// mod menu is open, the rule ovr2xr.cpp has always had). Render thread only (ovr_SubmitFrame).
#include <d3d11.h>
#include "desktop21.h"

namespace dlvr {
namespace deskmirror {

// Menu backdrop and panel must use the same eye.
constexpr int kMirrorView = 1;

// Last successfully drawn gameplay FOV in degrees. The settings menu
// suspends stabilization, so keep the value until gameplay draws again.
float EffectiveHFov();
const char* LastSource();
bool LastAimFocus();

// The existing VR replay and submit callbacks run on the D3D11 render
// thread. Observe their data without changing any bootstrap decisions.
void MotionBind();
void MotionScene(const float* vp);
void MotionComposite(void* texture);
void MotionSubmit(ID3D11Device* device, int eye, bool allowed, double seconds);

// Why a submit draws: 0 = not this submit, 1 = live (mirror on, the 60 per second clock is due), 2 = the overlay's backdrop. Also keeps
// the 30 s [DESKMIRROR] line. COST: off and the menu shut = not called; else one QueryPerformanceCounter.
int Due(bool live, bool backdropDue);

// Draws `shown` (the texture the selected image is in; nullptr = none this submit - counted, nothing drawn) region `rect` (x, y, w, h) into
// `mirror`, cropped to the desktop window's client shape and centred on game eye `eye`'s forward point. `eyeFmt` = the format the
// compositor reads the image with (the swapchain's declared format). `why` = Due()'s answer. True = the mirror now holds this frame.
// A null orientation selects the original crop for menus and unavailable poses.
bool Draw(ID3D11Device* device, ID3D11Texture2D* mirror, ID3D11Texture2D* shown, DXGI_FORMAT eyeFmt,
          const int rect[4], int eye, int why, const desktop21::Quat* orientation, bool held,
          const int* leftRect, float eyeX);

// THE MENU PANEL IN THE WINDOW (Jay 2026-11-14: "just seeing it is enough for now"; trace 20261114_1125). ovr2xr.cpp calls SetFresh
// once per submit, right before uipanel::Render: the mirror texture when Draw refreshed it THIS submit, else nullptr. uipanel's
// RenderMenu then calls DrawPanel while its panel image is acquired (after the copy, before the release): the image's right-eye half
// (the whole eye pass, premultiplied) is laid over the window with the same crop as the eye. Nothing is drawn when the
// mirror was not refreshed this submit (a translucent menu over a stale picture would darken it frame after frame). Render thread.
void SetFresh(ID3D11Texture2D* mirror);
void DrawPanel(ID3D11Device* device, ID3D11Texture2D* panelImage, int w, int h);

// Session teardown, before the mirror textures are released: drops every cached view.
void Shutdown();

}  // namespace deskmirror
}  // namespace dlvr
