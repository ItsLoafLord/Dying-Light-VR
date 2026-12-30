"""Package a replacement VR layer and its matching launcher preferences."""
from pathlib import Path
import hashlib
import os
import json
import shutil
import subprocess
import urllib.request

# The official launcher is retained for initial setup. First-time users fetch
# the original game data directly from the pinned upstream release.
pins = {
    "DyingLightVR_Launcher.exe": "5a1c9e9389a81404d2facc5d3e772071817e6ae9848a2b3abd4c470ba0f74cf6",
    "files.zip": "156142e398483729ccbe49e16ac9256deeb1cc67bd1a710e0a552a956305a5dd",
    "LICENSE.txt": "3972dc9744f6499f0f9b2dbf76696f2ae7ad8af9b23dde66d6af86c9dfb36986",
    "notes.txt": "f405fad32d097b84db37a2d74363d78563245bfa55b33554d8761c6f4735165e",
    "release.txt": "500754bf89f30e25c3ecff1c74bd455a2acd4be7da54fdb4091cdf54f22423d2",
    "resets.tsv": "d11ff0c2da216f2c11416b54abb499dd136223f239064cd3adaed52ef980eebe",
    "retired.txt": "188c434cde8dac62a95c4daaf5c590a8a6fecdcab5cb5b7054bb7f8cf069a934",
    "settings_schema.json": "dcab221606e3364bea832e73bf1abdfb0f83bcd2bffd3543ee8f7ceb970a72a1",
    "THIRD_PARTY_NOTICES.txt": "4a9ba85c4e48eca9c4bfa5ff88672c086e026a11d40f569d5823b0166121fe93",
    "vc_redist.x64.exe": "cc0ff0eb1dc3f5188ae6300faef32bf5beeba4bdd6e8e445a9184072096b713b"
}
def official(name, path):
    with urllib.request.urlopen('https://github.com/bymodify-ux/Dying-Light-VR/releases/download/1.2.7/' + name, timeout=90) as stream:
        data = stream.read()
    if hashlib.sha256(data).hexdigest() != pins[name]:
        raise ValueError('Release asset mismatch ' + name)
    path.write_bytes(data)

dll = Path('build/Release/LibOVRRT64_1.dll')
stock = Path('settings_schema.json')
assert hashlib.sha256(stock.read_bytes()).hexdigest() == 'dcab221606e3364bea832e73bf1abdfb0f83bcd2bffd3543ee8f7ceb970a72a1'
doc = json.loads(stock.read_text(encoding='utf-8-sig'))
original = doc['dll_md5']
assert len(original) == 32
binary = dll.read_bytes()
assert binary.startswith(b'MZ') and len(binary) > 1_000_000
for name in [b'ovr_GetTrackingState', b'ovr_SubmitFrame', b'dlvr_FilterScePad']:
    assert name in binary, name

angles = [
    ('stand', 5, 'Standing', "Look around inside this angle. Turn farther and the body catches up completely, even with the stick centered."),
    ('walk', 5, 'Walking', "How far you can look to either side before your body turns while walking."),
    ('sprint', 5, 'Sprinting', "How far you can look to either side before your body turns while sprinting."),
    ('crouch', 12, 'Crouching', "Applies to physical and button crouching, including while moving."),
]
rows = []
for key, default, label, help_text in angles:
    setting = 'comfort_deadzone_' + key + '_deg'
    assert setting.encode() in binary
    rows.append(dict(key=setting, type='int', label=label+' deadzone (degrees)',
                     help=help_text, group='VR Comfort', default=str(default),
                     tab='comfort', section='main', lo=0, hi=40, items=[],
                     restart=False, locked=False, settled=False))
motion = [
    ('comfort_eye_forward_mm', 'int', 15, 0, 40, 'Eye forward (mm)',
     "Move the view horizontally ahead of your torso with Grounded camera active. Reduce near walls. Zero restores the Build 20 eye position."),
    ('comfort_desktop_viewer', 'bool', 1, 0, 1, 'Stabilized desktop viewer',
     "Smooth and frame the main game window. Requires Desktop mirror. Off restores the original mirror. Menus use the original view."),
    ('comfort_desktop_mode', 'int', 0, 0, 3, 'Desktop camera source',
     "Dual eye combines both views using depth. Missing pairs use a narrower centered view. Wide modes can shift toward the selected eye. Single eye keeps the right view centered."),
    ('comfort_desktop_smooth_pct', 'int', 50, 0, 100, 'Desktop smoothing (%)',
     "Soften quick head rotations on the monitor. Higher values follow more slowly. Zero follows your head directly."),
    ('comfort_desktop_fov_deg', 'int', 100, 50, 120, 'Desktop horizontal FOV (degrees)',
     "Set the requested viewing angle on the monitor. The viewer narrows it when needed to stay inside the rendered image."),
    ('comfort_desktop_blur_pct', 'int', 0, 0, 100, 'Desktop turn blur (%)',
     "Blur the edges of the desktop picture during turns. Blur focus controls the clear area. Zero disables turn blur."),
    ('comfort_desktop_run_pct', 'int', 55, 0, 100, 'Desktop running blur (%)',
     "Use depth and camera travel to blur passing scenery as you move. Requires recent depth and camera data. Zero disables running blur."),
    ('comfort_desktop_object_pct', 'int', 35, 0, 100, 'Desktop object blur (%)',
     "Use the motion vectors supplied to the upscaler for moving objects. Zero disables object blur. Both vector effects pause during alternate-eye rendering."),
    ('comfort_desktop_horizon', 'bool', 0, 0, 1, 'Level desktop horizon',
     "Reduce head tilt on the monitor when the eye image has enough room. Leave off to show natural head tilt."),
    ('comfort_desktop_wide', 'bool', 1, 0, 1, 'Desktop 16:9 framing',
     "Fit a widescreen picture inside the existing game window. Adds black bars as needed. Off fills the window."),
    ('comfort_desktop_focus_aim', 'bool', 1, 0, 1, 'Follow aim point',
     "Keep the active 3D gun, bow or grapple target sharp. Uses Focus X and Y when off or when the target is unavailable."),
    ('comfort_desktop_focus_x_pct', 'int', 50, 0, 100, 'Focus X (%)',
     "Horizontal focus from the left edge of the active picture. 50 is centered."),
    ('comfort_desktop_focus_y_pct', 'int', 50, 0, 100, 'Focus Y (%)',
     "Vertical focus from the top of the active picture. 50 is centered."),
    ('comfort_desktop_focus_radius_pct', 'float', 7.5, 0, 50, 'Clear radius (%)',
     "Keep this radius around the focus sharp for turn, running and object blur. Measured as a percentage of picture height."),
    ('comfort_desktop_focus_fade_pct', 'float', 34.5, 0, 100, 'Fade width (%)',
     "Distance from the clear radius to full blur as a percentage of picture height. Zero gives a hard edge."),
    ('comfort_body_lock', 'bool', 1, 0, 1, 'Body Lock',
     "Keep your character in place when you step in real life. Stick movement, turning and crouching still work. Turn off and return to center to resume your saved Roomscale setting."),
    ('comfort_body_lock_lean_cm', 'int', 0, 0, 25, 'Body Lock lean limit (cm)',
     "How far you can lean horizontally with Body Lock on. Set to 0 to cancel horizontal lean. Turning and vertical movement still work. Adjust while centered."),
    ('comfort_body_alignment_pct', 'int', 100, 0, 100, 'Body Alignment Strength',
     "Align your visible body with your turning direction on foot. Start at 100%. Set to 0% for Build 11 behavior. Camera and steering settings stay unchanged."),
    ('comfort_body_alignment_return_ms', 'int', 120, 0, 250, 'Body alignment recovery (ms)',
     "Ease the visible body back into alignment after climbing or losing ground contact. Zero restores alignment immediately. Normal turns keep their own catch-up speed."),
    ('comfort_vr_torso', 'bool', 1, 0, 1, 'Independent VR torso',
     "Turn your chest and shoulders with your headset on foot. Requires Body Alignment Strength above 0%. Switch off for Build 15 body alignment."),
    ('comfort_torso_follow_pct', 'int', 100, 0, 100, 'Torso follows headset (%)',
     "How much of the angle between your body and headset the torso follows. At 100% the chest follows your gaze up to the spine twist limit."),
    ('comfort_torso_deadzone_deg', 'int', 0, 0, 40, 'Torso deadzone (degrees)',
     "Allow small glances before the torso starts turning independently. Zero follows every turn. Movement and hip deadzones stay separate."),
    ('comfort_torso_smoothing_ms', 'int', 0, 0, 250, 'Torso smoothing (ms)',
     "Smooth the visible torso as you turn your head. Zero responds immediately. Camera and controller tracking stay direct."),
    ('comfort_torso_twist_deg', 'int', 35, 0, 70, 'Maximum spine twist (degrees)',
     "Limit how far the chest can turn to either side while your hips catch up. Zero disables independent twisting."),
    ('comfort_torso_upright', 'bool', 1, 0, 1, 'Upright torso stabilization',
     "Keep the chest upright as you look down or tilt your head. Switch off to retain the animation tilt."),
    ('comfort_torso_grab_lock', 'bool', 1, 0, 1, 'Lock torso during fixed grabs',
     "Pause torso follow during fixed grabs. Off allows visible twist on supported stationary holds. Your character stays locked and climbing keeps control."),
    ('comfort_body_position_lock', 'bool', 1, 0, 1, 'Body Position Lock',
     "Center your torso under the headset. Turn on Independent VR torso, Grounded camera and Camera animation lock. Turn off Independent eye position. Use Body Lock or disable Roomscale. Set Body Alignment Strength, Camera stabilization and at least one centering axis above zero."),
    ('comfort_body_side_pct', 'int', 100, 0, 100, 'Side-to-side centering (%)',
     "With Body Position Lock on, 100% keeps your torso centered when strafing. Zero keeps the animation's sideways movement."),
    ('comfort_body_depth_pct', 'int', 100, 0, 100, 'Forward/back centering (%)',
     "With Body Position Lock on, 100% holds the selected chest distance. Zero keeps the original forward and backward movement."),
    ('comfort_body_distance_cm', 'int', 18, 0, 25, 'Chest distance (cm)',
     "Set how far behind your eyes the chest sits with Body Position Lock. Increase this distance if the jacket fills your view. Zero targets the eye line."),
    ('comfort_body_return_ms', 'int', 120, 0, 500, 'Position lock recovery (ms)',
     "Ease back into Body Position Lock after a crouch, slide, climb or other interruption. Zero removes only this delay. Body alignment recovery and Grounded camera transitions still apply."),
    ('comfort_spine_share_pct', 'int', 65, 0, 100, 'Spine rotation sharing (%)',
     "Spread the turn across the lower and middle spine while keeping your chest heading. Zero puts the turn at the chest. Requires Independent VR torso."),
    ('comfort_chest_stability_ms', 'int', 80, 0, 250, 'Chest position stability (ms)',
     "Steady the jacket when looking down. Only the unlocked portion of each axis is smoothed. Zero turns smoothing off. Requires Independent VR torso and Chest clearance."),
    ('comfort_jump_blend_ms', 'int', 120, 0, 300, 'Jump takeoff blend (ms)',
     "Ease the visible torso out on ordinary jumps. Body alignment recovery controls landing. Zero hands off immediately. Vaults, kicks and grabs keep their own animations."),
    ('comfort_reach_assist_cm', 'int', 4, 0, 10, 'Weapon shoulder reach (cm)',
     "Let the shoulder follow a one-handed weapon at full reach with calibrated arm fit and Independent VR torso. The larger of this and Rigging shoulder follow applies. Zero keeps only your Rigging setting."),
    ('comfort_free_reach_cm', 'int', 2, 0, 6, 'Free hand reach (cm)',
     "Allow extra shoulder travel near full extension with an empty hand. Requires calibrated arm fit and Independent VR torso. Zero restores Build 19 reach."),
    ('comfort_climb_reach_cm', 'int', 2, 0, 6, 'Climbing reach (cm)',
     "Allow extra shoulder travel on native ledge holds with calibrated arm fit. Excludes physical climbing grips. Zero restores Build 19 reach."),
    ('comfort_holster_entry_pct', 'int', 50, 0, 100, 'Holster entry vibration (%)',
     "Set the entry pulse as a percentage of Build 19 strength. Zero mutes entry. Draw and store feedback stay unchanged."),
    ('comfort_holster_dwell_ms', 'int', 80, 0, 300, 'Holster entry delay (ms)',
     "Keep your hand inside a holster without gripping for this long before it vibrates. Zero is immediate. Grabbing stays immediate."),
    ('comfort_elbow_stability', 'bool', 1, 0, 1, 'Steady weapon elbow',
     "Reduce large elbow turns that barely improve clearance near full extension. Requires Independent VR torso and calibrated one-handed weapon reach."),
    ('comfort_direct_pelvis', 'bool', 1, 0, 1, 'Direct pelvis follow',
     "Skip the delayed hip step when you look down and turn your head. Fixed grabs still lock your facing. Requires Body Alignment Strength above 0%."),
    ('comfort_hip_center_pct', 'int', 100, 0, 100, 'Hip centering (%)',
     "Keep your visible hips centered as the neck pivot shifts with each turn. Zero disables it. Requires Body Alignment Strength above 0%, Grounded camera and Body Lock with 0 cm lean."),
    ('comfort_chest_clearance_cm', 'int', 18, 0, 25, 'Chest clearance (cm)',
     "When looking down, push the jacket back on the unlocked portion of forward/back motion. At 100% forward/back centering, Chest distance takes over. Zero turns clearance off."),
    ('comfort_early_posture', 'bool', 1, 0, 1, 'Body fit while calibrating',
     "Allow hip centering and chest clearance on solid ground while Grounded camera waits for calibration. Requires Body Lock with 0 cm lean and Body Alignment Strength above 0%."),
    ('comfort_stand_follow_ms', 'int', 30, 0, 250, 'Standing catch-up (ms)',
     "Time for the body to follow a turn beyond the standing deadzone. Lower values turn faster. Zero is instant. Grabbing a fixed object pauses body turning."),
    ('comfort_walk_follow_ms', 'int', 60, 0, 250, 'Walking catch-up (ms)',
     "Time for the body to catch up while walking, including crouch walking. Zero is instant."),
    ('comfort_sprint_follow_ms', 'int', 60, 0, 250, 'Sprint catch-up (ms)',
     "Time constant after crossing the sprint angle. Lower values finish the turn sooner. Zero is instant."),
    ('comfort_direction_deg', 'int', 5, 0, 30, 'Movement direction deadzone (degrees)',
     "Keep moving straight during small head turns. Look farther to steer. Zero makes movement follow your body as in Build 06."),
    ('comfort_straight_deg', 'int', 15, 0, 20, 'Four-direction stick assist (degrees)',
     "Steady forward, backward, left and right stick input on foot. Diagonals and speed are preserved. Zero disables assistance."),
    ('comfort_strafe_pct', 'int', 100, 0, 100, 'Strafe and reverse smoothing (%)',
     "Reduce small horizontal jolts during sideways and backward travel with Camera animation lock on. Zero disables it. Head tracking stays direct."),
    ('comfort_shared_heading', 'bool', 1, 0, 1, 'Unified body heading',
     "With empty hands, turn the holsters with your body. Off uses the original hand and head estimate. Manual holster placement stays available."),
    ('comfort_armed_heading', 'bool', 1, 0, 1, 'Weapon body follow',
     "With an item held, keep holsters aligned to the body even when reaching, aiming or swinging. Off uses the original holster rules. Fixed grabs still lock your facing."),
    ('comfort_down_deg', 'int', 65, 0, 75, 'Look-down stabilization (degrees)',
     "Start stabilizing body and travel heading at this downward angle. Lower values start sooner. Zero disables stabilization. Your view stays fully tracked."),
    ('comfort_ground_anchor', 'bool', 1, 0, 1, 'Grounded camera',
     "With Camera animation lock on, stand still and look level to set your eye height. Keep Body Lock on or turn Roomscale off. Independent eye position overrides this setting."),
    ('comfort_reuse_neutral', 'bool', 1, 0, 1, 'Reuse standing calibration',
     "After a compatible respawn, Grounded camera uses your last standing offset until you stand still and look level again. Off waits for a fresh measurement."),
    ('comfort_eye_anchor', 'bool', 0, 0, 1, 'Independent eye position',
     "Use the Build 09 eye position instead of Grounded camera. Requires Camera animation lock and Body Lock or Roomscale off."),
    ('comfort_camera_gap_ms', 'int', 80, 0, 150, 'Camera lock continuity (ms)',
     "Hold camera stabilization through brief changes in ground contact. Set to zero to skip the hold. Jumps and climbs keep their own motion."),
    ('comfort_parkour_ms', 'int', 150, 0, 300, 'Parkour transition (ms)',
     "Ease Grounded camera stabilization out on takeoff and back in on landing. Zero switches instantly. Fixed grabs and scripted actions always take priority."),
    ('comfort_crouch_blend_ms', 'int', 100, 0, 250, 'Crouch transition (ms)',
     "Grounded camera eases the vertical correction out when crouching and back in when standing. Zero switches immediately. Horizontal stabilization stays active."),
    ('comfort_forward_pct', 'int', 100, 0, 100, 'Forward smoothing (%)',
     "Reduce small horizontal jolts while moving forward with Camera animation lock on. Zero disables this correction. Stick speed and head tracking stay direct."),
    ('comfort_correction_log', 'bool', 1, 0, 1, 'Log correction changes',
     "Log changes to camera and body corrections, plus short summaries. Turn on Record movement diagnostics separately for frame-by-frame details."),
    ('comfort_motion_trace', 'bool', 0, 0, 1, 'Record movement diagnostics',
     "Record head, walk origin, camera, torso, held items and frame timing in the local log until switched off or you quit. Leave off for normal play."),
    ('comfort_animation_lock', 'bool', 1, 0, 1, 'Camera animation lock',
     "Hold the camera steady while standing, walking and sprinting. Use 100% stabilization with 0% bob and sway for full lock. Off uses Build 04 smoothing."),
    ('comfort_stabilize_pct', 'int', 100, 0, 100, 'Camera stabilization (%)',
     "Reduces game animation and step jolts. Zero also bypasses the forced turn filter. Headset motion stays direct."),
    ('comfort_bob_pct', 'int', 0, 0, 100, 'Head bob retained (%)',
     "Amount of vertical running animation to keep at full stabilization. Zero gives the steadiest view."),
    ('comfort_sway_pct', 'int', 0, 0, 100, 'Sway retained (%)',
     "Amount of side and forward running animation to keep at full stabilization. Your own leaning stays direct."),
    ('comfort_forced_rotation', 'bool', 0, 0, 1, 'Allow forced camera turns',
     "Off holds your view through supported traversal and impact turns. On lets the game turn the view."),
    ('comfort_stairs', 'bool', 1, 0, 1, 'Smooth stairs',
     "Ease short steps up and down during grounded walking and running. Jumps and drops keep their normal motion."),
    ('overlay_advanced', 'bool', 0, 0, 1, 'Show advanced settings',
     "Show more turning, body, camera and diagnostic controls. Also switches the headset menu to Advanced. Hidden settings keep their values."),
]
for setting, kind, default, lo, hi, label, help_text in motion:
    assert setting.encode() in binary
    rows.append(dict(key=setting, type=kind, label=label, group='VR Comfort', help=help_text,
                     default=str(default), tab='comfort', section='main', lo=lo, hi=hi,
                     items=['Off', 'On'] if kind == 'bool' else [],
                     restart=False, locked=False, settled=False))
    if setting == 'comfort_desktop_mode':
        rows[-1]['items'] = ['Dual eye (centered)', 'Right eye (wide)', 'Left eye (wide)', 'Single eye (centered)']
    if setting == 'comfort_body_lock_lean_cm':
        rows[-1]['show_if'] = {'comfort_body_lock': 1}
# The stock 1.2.7 launcher draws only known sections. Flatten the headset's
# groups into comfort/main and reuse its Basic/Advanced switch via show_if.
import re
by_key = {r['key']: r for r in rows}
room, = [r for r in doc['settings'] if r['key'] == 'roomscale_enable']
room.update(show_if={'comfort_body_lock': 0},
            help='Real steps move your character. With this off, your view eases back to center during stick movement. Body Lock also stops that pull.')
by_key['roomscale_enable'] = room
mirror, = [r for r in doc['settings'] if r['key'] == 'mirror']
mirror.update(tab='comfort', section='main', help='Show the desktop camera in the game window at up to 60 frames per second. Off keeps only the mod menu backdrop.')
by_key['mirror'] = mirror
rows = [by_key.pop('overlay_advanced')]
groups = Path('src/ovr2xr/comfort_groups.h').read_text(encoding='utf-8')
for advanced, keys in re.findall(r'\{\s*"[^"]+",\s*(true|false),\s*\{([^}]+)\}', groups):
    for key in re.findall(r'"(\w+)"', keys):
        row = by_key.pop(key)  # reject duplicate or unknown keys
        if advanced == 'true':
            assert 'show_if' not in row, key
            row['show_if'] = {'overlay_advanced': 1}
        rows.append(row)
if by_key:
    raise ValueError('Missing from VR Comfort groups: ' + ', '.join(by_key))
removed = {'overlay_advanced', 'roomscale_enable', 'mirror',
           'comfort_turn_mode', 'comfort_snap_angle', 'comfort_snap_repeat_ms',
           'comfort_body_follows_head', 'vr_turn', 'vr_decouple_move', 'vr_decouple_max_deg'}
for r in doc['settings']:
    if r['key'] in removed:
        continue
    if r['key'] == 'swap_sticks_buttons':
        r['help'] = 'Swap the movement stick and face buttons. Turn physically with either hand layout.'
    rows.append(r)
doc['settings'] = rows
# Local builds have unique DLL hashes. Recreate the exact launcher schema
# for Builds 21 Vectors / 22 and for 23, including historical help strings,
# so the installer can check the whole file with only dll_md5 normalized.
legacy_help = {
    'comfort_desktop_viewer':
        "Smooth and frame the right eye in the main game window. Requires Desktop mirror. Off restores the original mirror. Menus use the original view.",
    'comfort_desktop_fov_deg':
        "Set the requested viewing angle on the monitor. The viewer narrows it when needed to stay inside the rendered eye.",
    'comfort_desktop_blur_pct':
        "Blur the edges of the desktop picture during turns. The center stays clear. Zero disables turn blur.",
    'comfort_desktop_run_pct':
        "Use depth and camera travel to blur passing scenery as you move. Requires a matched stereo depth and motion frame. Zero disables running blur.",
    'mirror':
        "Show the right eye in the game window at up to 60 frames per second. Off keeps only the mod menu backdrop.",
}


def legacy_template(path):
    old = []
    for row in rows:
        key = row['key']
        if key == 'comfort_desktop_mode' or key.startswith('comfort_desktop_focus_'):
            continue
        row = row.copy()
        if key in legacy_help:
            row['help'] = legacy_help[key]
        if key == 'comfort_desktop_fov_deg':
            row['default'] = '90'
        old.append(row)
    template = dict(doc, settings=old, dll_md5='0' * 32)
    data = json.dumps(template, ensure_ascii=False).encode('utf-8')
    Path(path).write_bytes(data)  # regression fixture only
    return hashlib.sha256(data).hexdigest()


legacy_schema = legacy_template('build/legacy-schema.json')
hud, = [r for r in rows if r['key'] == 'ui_hud_follow_deg']
hud.update(lo=1, hi=120, default='1', tab='hud', section='hud_panel',
           help='Turn 1 to 120 degrees to start HUD follow. The glide time still applies. Body turning is separate.')
mirror['label'] = 'Desktop mirror'
legacy_schema23 = legacy_template('build/legacy-schema23.json')
doc['dll_md5'] = hashlib.md5(binary).hexdigest()  # launcher file identity
out = Path('physical-build')
out.mkdir(exist_ok=True)
shutil.copy2('Build24.exe', out)
launcher = out / 'Launcher'
launcher.mkdir(exist_ok=True)
fork = launcher / 'DyingLightVR_Physical.exe'
shutil.copy2('build/Release/DyingLightVR_Launcher.exe', fork)
for name in ['DyingLightVR_Launcher.exe', 'LICENSE.txt', 'THIRD_PARTY_NOTICES.txt']:
    official(name, launcher / name)
for item in [dll, 'LICENSE', 'THIRD_PARTY_NOTICES.txt', 'physical/README.md']:
    shutil.copy2(item, out)
if any(p.suffix.lower() in {'.ps1', '.cmd', '.bat'} for p in out.rglob('*')):
    raise ValueError('Stale scripts in output folder. Clean physical-build and try again.')
shutil.copy2('sdk-ovr/LICENSE.txt', out / 'OCULUS_SDK_LICENSE.txt')
(out / 'launcher_schema.json').write_text(json.dumps(doc, ensure_ascii=False), encoding='utf-8')
revision = os.environ.get('DLVR_SOURCE_REVISION') or subprocess.check_output(['git', 'rev-parse', 'HEAD'], text=True).strip()
manifest = dict(build='24', upstream=pins, physical=hashlib.sha256(fork.read_bytes()).hexdigest(),
                legacySchema=legacy_schema, legacySchema23=legacy_schema23,
                build23='1728912ffa8d20de61d2fd5530ca86c4afbdf3843b083036c9785b2e28d4154a',
                build22='43c366a57fa3ad956df2ec132e27cd9c07a111c70c351a32f871e424f781d278',
                build01='d76a6b0131107d25b9d3811d7af6d88ac6ab4d7c5870615116077ce9f663af09',
                original02='db059bbb27093fe9c503252a569619db12c733a727d9a8520cf65496a52cb7c1',
                installer02='4f792f914201c24c5867153a2e02d85ec0654d62ba368d6b17a18bd45f7dc087',
                build03='7a29fc541e731f30dab59644d4edb0532b24e36673ebb0d5a63f7cbce6948595',
                build04='e6a99fdc0b4d910a1cfdedcb0b33f15be7e3653a8e057a9c4419180af20ccda5',
                build05='5669535f07f21ed74e412359c7fa21dbaab7027a33d58df51094c0e2c7eda2c9',
                build06='60e75fdb068c8f0ea82841a6ed725cb02786c42d457c939c1f6f3cab6fdcaa0c',
                build07='e619be1ee1751e132326c6a1841e658df45301cece1759600b9ea61c02958294',
                build08='d085c88e6dd7c68d1bce8e60c65df1c2f9d995504afd38601b749dcc48fe6644',
                preview09='1b7ff4dfa66213c2560a3bd1899cfdc80fca77d14f26118f390dd5f9e5b5fa80',
                build09='8d4a70b3d21994491b771e2b9780ce5ce83169bc265fa1c1fb8dc82d0196d936',
                build10='8f095eed5ce414a4ab05babe34b02465b32a534dcca367923adc18513e8a79d8',
                build11='62c7144bc1bbadfe5a42ddbc9d812e48b6256b7f0ebcf7a3b96400718cfed90a',
                build12='f55f8a90fbc98f8c281eb29452c3c5904d0d4c6cc135ad4fe1b64d5939e645d9',
                build13='2d56bee169a7a3916cb9a4d43fa404ad027b08be5a4580a5876dc4e56906d3fe',
                build14='3fd4f89ee581a4372f59d9c445382e83da62e39d83c4bde83d4e69fcaf0a093d',
                build15='e2a851fd34ebc9c75f2977e10bb7eaa7e6b6a62e3470b159a7ad66461e1b3557',
                build16='7527f8eef85718d75a73d5344fe1dcc680ceab0d9bd566ebb8185822952f79ac',
                build17='4adc4b9afc6704a93d95ae95f5fb0b4cebcdb482364719f3afa25bc67e2068e5',
                build18='e9dd828b473346dd87ba7b66a615048457a2a4662dc3be8f8695b66d42ed7604',
                build19='5f7997efc9cd64d1539a6659e87896c8dee8e72c070cd9ba498e6ecb02efdf44',
                build20='5664b4fbb7b36371218c6cf4a23939cd916cea324c6913df213429b142f2930c',
                build21='a5e3b223f6145815b0d49097fba44452d1f436be123f6e211de7fae5cb3e9c96',
                other21=[
                    '0aa1b7ad5c61dbb563f78d0f1e7a486ee596d099187bba111cd4f27ebecf0415',
                    'ca872fe7cb393ccb94a038d40510904df61a6cc6a0d487f74269fc5cd5f21773',
                    'e3d1ce5502b2120a34f062b6a179578edc9331ae2838f2967cad1a19c3d783b8',
                ],
                stock=original, layer=hashlib.sha256(binary).hexdigest(),
                schema=hashlib.sha256((out / 'launcher_schema.json').read_bytes()).hexdigest(),
                source='https://github.com/ItsLoafLord/Dying-Light-VR/tree/' + ('loaf/1.2.7-physical-turning' if revision == 'source-archive' else revision))
(out / 'build.json').write_text(json.dumps(manifest, indent=2), encoding='ascii')
print('Physical turning for 1.2.7', revision, 'DLL bytes', len(binary), 'SHA256', manifest['layer'])
