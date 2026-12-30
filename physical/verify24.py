"""Check the actual install bundle, then exercise co-op with its compiled build ID."""
from pathlib import Path
import hashlib
import json
import re
import struct
import subprocess

out = Path('physical-build')
manifest = json.loads((out / 'build.json').read_text(encoding='ascii'))
binary = (out / 'LibOVRRT64_1.dll').read_bytes()
schema = (out / 'launcher_schema.json').read_bytes()
doc = json.loads(schema)
launcher = 'DyingLightVR_Launcher.exe'
assert manifest['build'] == '24'
assert manifest['build23'] == '1728912ffa8d20de61d2fd5530ca86c4afbdf3843b083036c9785b2e28d4154a'
assert manifest['build22'] == '43c366a57fa3ad956df2ec132e27cd9c07a111c70c351a32f871e424f781d278'
previous = [manifest['build23'], manifest['build22'], manifest['build21'], *manifest['other21']]
assert len(set(previous)) == len(previous) >= 6
assert all(re.fullmatch('[0-9a-f]{64}', h) for h in previous)
assert manifest['layer'] not in previous
assert manifest['build20'] == '5664b4fbb7b36371218c6cf4a23939cd916cea324c6913df213429b142f2930c'
assert manifest['build19'] == '5f7997efc9cd64d1539a6659e87896c8dee8e72c070cd9ba498e6ecb02efdf44'
assert hashlib.sha256(binary).hexdigest() == manifest['layer']
assert hashlib.sha256(schema).hexdigest() == manifest['schema']
assert hashlib.md5(binary).hexdigest() == doc['dll_md5']
assert hashlib.sha256((out / 'Launcher' / launcher).read_bytes()).hexdigest() == manifest['upstream'][launcher]
assert (out / 'Build24.exe').read_bytes() == Path('Build24.exe').read_bytes()

fork = (out / 'Launcher' / 'DyingLightVR_Physical.exe').read_bytes()
assert b'DESKTOP CAMERA' in fork and hashlib.sha256(fork).hexdigest() == manifest['physical']
assert manifest['physical'] != manifest['upstream'][launcher]
stock = json.loads(Path('settings_schema.json').read_bytes())
stock_hud, = [r for r in stock['settings'] if r['key'] == 'ui_hud_follow_deg']
for key, fixture in (('legacySchema', 'legacy-schema.json'), ('legacySchema23', 'legacy-schema23.json')):
    data = (Path('build') / fixture).read_bytes()
    assert hashlib.sha256(data).hexdigest() == manifest[key]
    legacy = {r['key']: r for r in json.loads(data)['settings']}
    assert 'comfort_desktop_mode' not in legacy and legacy['comfort_desktop_fov_deg']['default'] == '90'
    if key == 'legacySchema23':
        assert legacy['ui_hud_follow_deg']['lo'] == 1
    else:
        assert legacy['ui_hud_follow_deg'] == stock_hud
# Compare Build 20's defaults independently of the profile writer, including
# the player's crouch and stairs settings which the writer deliberately skips.
baseline = """
deadzone_stand_deg=5 deadzone_walk_deg=5 deadzone_sprint_deg=5 deadzone_crouch_deg=12
body_lock=1 body_lock_lean_cm=0 body_alignment_pct=100 body_alignment_return_ms=120
vr_torso=1 torso_follow_pct=100 torso_deadzone_deg=0 torso_smoothing_ms=0 torso_twist_deg=35
torso_upright=1 torso_grab_lock=1 body_position_lock=1 body_side_pct=100 body_depth_pct=100
body_distance_cm=18 body_return_ms=120 spine_share_pct=65 chest_stability_ms=80 jump_blend_ms=120
reach_assist_cm=4 elbow_stability=1 direct_pelvis=1 hip_center_pct=100 chest_clearance_cm=18
early_posture=1 stand_follow_ms=30 walk_follow_ms=60 sprint_follow_ms=60 direction_deg=5
straight_deg=15 strafe_pct=100 shared_heading=1 armed_heading=1 down_deg=65 ground_anchor=1
reuse_neutral=1 eye_anchor=0 camera_gap_ms=80 parkour_ms=150 crouch_blend_ms=100 forward_pct=100
correction_log=1 motion_trace=0 animation_lock=1 stabilize_pct=100 bob_pct=0 sway_pct=0
forced_rotation=0 stairs=1 free_reach_cm=2 climb_reach_cm=2 holster_entry_pct=50 holster_dwell_ms=80
"""
rows = doc['settings']
for token in baseline.split():
    key, expected = token.split('=')
    row, = [r for r in rows if r['key'] == 'comfort_' + key]
    assert str(row['default']) == expected, key
for key in ['comfort_free_reach_cm', 'comfort_climb_reach_cm',
            'comfort_holster_entry_pct', 'comfort_holster_dwell_ms',
            'comfort_eye_forward_mm', 'comfort_desktop_viewer', 'comfort_desktop_smooth_pct',
            'comfort_desktop_fov_deg', 'comfort_desktop_blur_pct', 'comfort_desktop_run_pct',
            'comfort_desktop_object_pct', 'comfort_desktop_horizon', 'comfort_desktop_wide',
            'comfort_desktop_mode', 'comfort_desktop_focus_aim', 'comfort_desktop_focus_x_pct',
            'comfort_desktop_focus_y_pct', 'comfort_desktop_focus_radius_pct', 'comfort_desktop_focus_fade_pct']:
    row, = [r for r in rows if r['key'] == key]
    assert key.encode() in binary and row['tab'] == 'comfort' and row['section'] == 'main', key
    assert not (row['restart'] or row['locked'] or row.get('show_if')), key


# Confirm the WARP test and the installed VR layer use the same shader.
source = Path('src/ovr2xr/desktop21_gpu.inl').read_text(encoding='utf-8')
shader, = re.findall(r'R"HLSL\((.*?)\)HLSL"', source, re.S)
data = shader.encode('utf-8')
assert data in binary or data.replace(b'\n', b'\r\n') in binary, 'Desktop shader missing from DLL'

# Same source of identity as CoopNetBuildId in coopnet.cpp.
pe, = struct.unpack_from('<I', binary, 0x3C)
signature, machine, _, build_id = struct.unpack_from('<4sHHI', binary, pe)
assert signature == b'PE\0\0' and machine == 0x8664 and build_id
assert build_id not in (0x6B34C291, 0x6B357239, 0x6B3579E1, 0x6B357A4A, 0x6B3579FA, 0x6B357A12, 0x6B357CC6, 0x6B358470)
assert b'[MENU24] mapped' in binary, 'Missing VR Comfort menu fix'
assert b'[VIEWER24]' in binary and b'Desktop Camera' in binary
stamp = f'{build_id:08X}'
subprocess.run([str(Path('coopnet_logic.exe').resolve()), stamp], check=True)
(out / 'Co-op.txt').write_text(f"""Dying Light VR 1.2.7 / Build 24

Both players need the 1.2.7 mod data. Start a private online session.
For a monitor player, use the included 1.2.7 launcher and Launch Flat.
For two VR players, install the same ZIP on both PCs and use Launch in VR.
Enable Show my arms to co-op players to share tracked poses.

VR pose build ID  {stamp}
VR layer SHA-256  {manifest['layer']}

On each VR PC, find [COOPNET] INSTALLED in the current dlvr_ovr2xr.log.
Look for build {stamp} on both PCs. The launcher displays 1.2.7 even if
the custom VR builds differ. Reapply this ZIP after a stock 1.2.7 Repair.
Matching IDs check the VR layer. Test joining, hand motion and reconnecting
in game to verify the session. Flat players do not need a VR pose ID.
""", encoding='ascii')
print(f"Build 24 verified, {len(baseline.split())} existing defaults, pose ID {stamp}")
