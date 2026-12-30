"""Windows checks of the exact shipped application, in disposable folders."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def digest(path, algo='sha256'):
    return hashlib.new(algo, path.read_bytes()).hexdigest()


def read(path):
    return path.read_text(encoding='utf-8-sig')


def write(path, data):
    path.write_text(data, encoding='utf-8')


def run(*args, refused=False):
    print('Running', *args, flush=True)
    p = subprocess.run(args, timeout=160, capture_output=True)
    print((p.stdout + p.stderr).decode('utf-8', 'replace'), flush=True)
    if p.returncode != (1 if refused else 0):
        for log in work.rglob('launcher.log'):
            print(log.read_text(encoding='utf-8-sig', errors='replace')[-1500:], flush=True)
        raise AssertionError(p.returncode)


# Each entry is the key, type, default and upper bound in VR Comfort.
torso = (
    ('comfort_vr_torso', 'bool', '1', 1),
    ('comfort_torso_follow_pct', 'int', '100', 100),
    ('comfort_torso_deadzone_deg', 'int', '0', 40),
    ('comfort_torso_smoothing_ms', 'int', '0', 250),
    ('comfort_torso_twist_deg', 'int', '35', 70),
    ('comfort_torso_upright', 'bool', '1', 1),
    ('comfort_torso_grab_lock', 'bool', '1', 1),
)
animation = (
    ('comfort_spine_share_pct', 'int', '65', 100),
    ('comfort_chest_stability_ms', 'int', '80', 250),
    ('comfort_jump_blend_ms', 'int', '120', 300),
    ('comfort_reach_assist_cm', 'int', '4', 10),
    ('comfort_elbow_stability', 'bool', '1', 1),
)
hands = (
    ('comfort_free_reach_cm', 'int', '2', 6),
    ('comfort_climb_reach_cm', 'int', '2', 6),
    ('comfort_holster_entry_pct', 'int', '50', 100),
    ('comfort_holster_dwell_ms', 'int', '80', 300),
)
hand_edits = ''.join(f'{key}=0\n' for key, *_ in hands)
viewer = (
    ('comfort_eye_forward_mm', 'int', '15', 0, 40),
    ('comfort_desktop_viewer', 'bool', '1', 0, 1),
    ('comfort_desktop_mode', 'int', '0', 0, 3),
    ('comfort_desktop_smooth_pct', 'int', '50', 0, 100),
    ('comfort_desktop_fov_deg', 'int', '100', 50, 120),
    ('comfort_desktop_blur_pct', 'int', '0', 0, 100),
    ('comfort_desktop_run_pct', 'int', '55', 0, 100),
    ('comfort_desktop_object_pct', 'int', '35', 0, 100),
    ('comfort_desktop_horizon', 'bool', '0', 0, 1),
    ('comfort_desktop_wide', 'bool', '1', 0, 1),
    ('comfort_desktop_focus_aim', 'bool', '1', 0, 1),
    ('comfort_desktop_focus_x_pct', 'int', '50', 0, 100),
    ('comfort_desktop_focus_y_pct', 'int', '50', 0, 100),
    ('comfort_desktop_focus_radius_pct', 'float', '7.5', 0, 50),
    ('comfort_desktop_focus_fade_pct', 'float', '34.5', 0, 100),
)
viewer_edits = ('comfort_eye_forward_mm=0\ncomfort_desktop_viewer=0\ncomfort_desktop_smooth_pct=0\n'
                'comfort_desktop_fov_deg=103\ncomfort_desktop_blur_pct=27\ncomfort_desktop_run_pct=0\ncomfort_desktop_object_pct=73\ncomfort_desktop_horizon=1\ncomfort_desktop_wide=0\n')
focus_edits = ('comfort_desktop_mode=2\ncomfort_desktop_focus_aim=0\n'
               'comfort_desktop_focus_x_pct=0\ncomfort_desktop_focus_y_pct=77\n'
               'comfort_desktop_focus_radius_pct=10.5\ncomfort_desktop_focus_fade_pct=0\n')
position = (
    ('comfort_body_position_lock', 'bool', '1', 1),
    ('comfort_body_side_pct', 'int', '100', 100),
    ('comfort_body_depth_pct', 'int', '100', 100),
    ('comfort_body_distance_cm', 'int', '18', 25),
    ('comfort_body_return_ms', 'int', '120', 500),
)
position_edits = ('comfort_body_position_lock=0\ncomfort_body_side_pct=0\ncomfort_body_depth_pct=47\n'
                  'comfort_body_distance_cm=0\ncomfort_body_return_ms=0\n')
animation_edits = ('comfort_spine_share_pct=44\ncomfort_chest_stability_ms=0\ncomfort_jump_blend_ms=65\n'
                   'comfort_reach_assist_cm=0\ncomfort_elbow_stability=0\n')
torso_edits = ('comfort_vr_torso=0\ncomfort_torso_follow_pct=61\ncomfort_torso_deadzone_deg=6\n'
               'comfort_torso_smoothing_ms=45\ncomfort_torso_twist_deg=0\ncomfort_torso_upright=0\n'
               'comfort_torso_grab_lock=0\n')


def profile():
    config.mkdir()
    assert not any(p.suffix.lower() in ('.cmd', '.ps1', '.bat') for p in bundle.rglob('*'))
    run(exe, '--check-ui')
    print('Compiled installer window opened and closed without scripts.')
    record = config / 'launcher_installed.txt'
    cfg, binds = config / 'ovr2xr.txt', config / 'binds.txt'
    backup = config / 'PhysicalTurning-127-backup'
    ready = backup / 'ready'
    write(dll, 'inert stock layer')
    write(record, 'release=1.2.7\nmode=vr\n')
    write(cfg, 'comfort_body_follows_head=0\nmirror=1\ncomfort_turn_mode=1\n')
    write(binds, '_ACTION_ROTATE_LEFT a b\n_ACTION_ROTATE_RIGHT a b\n_ACTION_USE - -\n')
    original = {path: digest(path) for path in (dll, cfg, binds, record)}
    meta['stock'] = digest(dll, 'md5').upper()
    write(manifest, json.dumps(meta))
    run(exe, '--install', game)
    assert 'comfort_body_follows_head=1' in read(cfg) and 'mirror=1' in read(cfg)
    assert 'comfort_turn_mode' not in read(cfg)
    assert '_ACTION_USE - -' in read(binds) and read(binds).count('ROTATE') == 2
    assert all('_ACTION_ROTATE_' + x + ' - -' in read(binds) for x in ('LEFT', 'RIGHT'))
    settings = json.loads(read(schema))['settings']
    assert meta['build'] == '24'
    hud, = [r for r in settings if r['key'] == 'ui_hud_follow_deg']
    assert (hud['lo'], hud['hi'], hud['default'], hud['type'], hud['tab'], hud['section']) == (1, 120, '1', 'float', 'hud', 'hud_panel')
    assert not hud['restart'] and not hud['locked']
    recommended = {
        'comfort_body_alignment_pct': '100',
        'comfort_body_alignment_return_ms': '120',
        'comfort_direct_pelvis': '1',
        'comfort_hip_center_pct': '100',
        'comfort_chest_clearance_cm': '18',
        'comfort_shared_heading': '1',
        'comfort_armed_heading': '1',
        'comfort_down_deg': '65',
        'comfort_eye_anchor': '0',
        'comfort_ground_anchor': '1',
        'comfort_camera_gap_ms': '80',
        'comfort_crouch_blend_ms': '100',
        'comfort_forward_pct': '100',
        'comfort_reuse_neutral': '1',
        'comfort_early_posture': '1',
        'comfort_parkour_ms': '150',
        'comfort_correction_log': '1',
        'comfort_motion_trace': '0',
        'comfort_animation_lock': '1', 'comfort_stabilize_pct': '100', 'comfort_bob_pct': '0', 'comfort_sway_pct': '0',
        'comfort_deadzone_stand_deg': '5', 'comfort_deadzone_walk_deg': '5', 'comfort_deadzone_sprint_deg': '5',
        'comfort_stand_follow_ms': '30', 'comfort_walk_follow_ms': '60', 'comfort_sprint_follow_ms': '60',
        'comfort_body_lock': '1', 'comfort_body_lock_lean_cm': '0', 'comfort_direction_deg': '5',
        'comfort_straight_deg': '15', 'comfort_strafe_pct': '100', 'comfort_forced_rotation': '0',
    }
    advanced, = [r for r in settings if r['key'] == 'overlay_advanced']
    assert (advanced['type'], advanced['default'], advanced['tab']) == ('bool', '0', 'comfort')
    assert not advanced['locked'] and not advanced['restart'] and 'show_if' not in advanced
    for key, kind, default, high in torso + animation + position + hands:
        row, = [r for r in settings if r['key'] == key]
        assert row['label'] and (row['type'], row['lo'], row['hi']) == (kind, 0, high)
        assert row['items'] == (['Off', 'On'] if kind == 'bool' else [])
        if key in {k for k, *_ in hands}:
            assert 'show_if' not in row
        recommended[key] = default
    for key, kind, default, lo, hi in viewer:
        row, = [r for r in settings if r['key'] == key]
        assert row['label'] and (row['type'], row['lo'], row['hi']) == (kind, lo, hi)
        if key == 'comfort_desktop_mode':
            assert row['items'] == ['Dual eye (centered)', 'Right eye (wide)', 'Left eye (wide)', 'Single eye (centered)']
        else:
            assert row['items'] == (['Off', 'On'] if kind == 'bool' else [])
        assert 'show_if' not in row
        recommended[key] = default
    # The DLL and launcher supply defaults for unset values. The optional
    # install profile writes the same values over existing VR Comfort edits.
    for key, value in recommended.items():
        row, = [r for r in settings if r['key'] == key]
        assert row['default'] == value and row['tab'] == 'comfort'
        assert not row['restart'] and not row['locked']
    recommended['ui_hud_follow_deg'] = '1'
    align, = [r for r in settings if r['key'] == 'comfort_body_alignment_pct']
    assert (align['type'], align['lo'], align['hi'], align['items']) == ('int', 0, 100, [])
    assert align['label'] == 'Body Alignment Strength' and align['show_if'] == {'overlay_advanced': 1}
    recovery, = [r for r in settings if r['key'] == 'comfort_body_alignment_return_ms']
    assert (recovery['type'], recovery['lo'], recovery['hi'], recovery['items']) == ('int', 0, 250, [])
    assert recovery['label'] == 'Body alignment recovery (ms)' and recovery['show_if'] == {'overlay_advanced': 1}
    for key, label, kind, high in (
        ('comfort_reuse_neutral', 'Reuse standing calibration', 'bool', 1),
        ('comfort_early_posture', 'Body fit while calibrating', 'bool', 1),
        ('comfort_parkour_ms', 'Parkour transition (ms)', 'int', 300),
        ('comfort_correction_log', 'Log correction changes', 'bool', 1),
        ('comfort_direct_pelvis', 'Direct pelvis follow', 'bool', 1),
        ('comfort_hip_center_pct', 'Hip centering (%)', 'int', 100),
        ('comfort_chest_clearance_cm', 'Chest clearance (cm)', 'int', 25),
    ):
        row, = [r for r in settings if r['key'] == key]
        assert row['label'] == label and row['show_if'] == {'overlay_advanced': 1}
        assert (row['type'], row['lo'], row['hi']) == (kind, 0, high)
        assert row['items'] == (['Off', 'On'] if kind == 'bool' else [])
    blend, = [r for r in settings if r['key'] == 'comfort_crouch_blend_ms']
    assert (blend['type'], blend['lo'], blend['hi'], blend['items']) == ('int', 0, 250, [])
    assert blend['label'] == 'Crouch transition (ms)' and blend['show_if'] == {'overlay_advanced': 1}
    direction, = [r for r in settings if r['key'] == 'comfort_direction_deg']
    assert (direction['type'], direction['lo'], direction['hi'], direction['items']) == ('int', 0, 30, [])
    assert direction['label'] == 'Movement direction deadzone (degrees)' and 'show_if' not in direction
    assert len([row for row in settings if row['key'].startswith('comfort_deadzone_')]) == 4
    assert not any(row['key'] == 'comfort_turn_mode' for row in settings)
    lock, = [r for r in settings if r['key'] == 'comfort_body_lock']
    assert lock['type'] == 'bool' and lock['label'] == 'Body Lock'
    room, = [r for r in settings if r['key'] == 'roomscale_enable']
    assert room['show_if'] == {'comfort_body_lock': 0}
    lean, = [r for r in settings if r['key'] == 'comfort_body_lock_lean_cm']
    assert lean['show_if'] == {'comfort_body_lock': 1}
    assert (lean['type'], lean['lo'], lean['hi'], lean['items']) == ('int', 0, 25, [])
    anim, = [r for r in settings if r['key'] == 'comfort_animation_lock']
    assert (anim['label'], anim['type'], anim['default']) == ('Camera animation lock', 'bool', '1')
    assert anim['show_if'] == {'overlay_advanced': 1}
    rate, = [r for r in settings if r['key'] == 'comfort_stand_follow_ms']
    assert (rate['type'], rate['lo'], rate['hi'], rate['default'], rate['items']) == ('int', 0, 250, '30', [])
    assert rate['label'] == 'Standing catch-up (ms)' and rate['show_if'] == {'overlay_advanced': 1}
    for name in ('stand_follow_ms', 'animation_lock', 'body_lock', 'body_lock_lean_cm', 'walk_follow_ms', 'sprint_follow_ms', 'straight_deg', 'stabilize_pct',
                 'bob_pct', 'sway_pct', 'forced_rotation', 'stairs'):
        row, = [r for r in settings if r['key'] == 'comfort_' + name]
        assert row['tab'] == 'comfort' and not row['locked'] and not row['restart']
    # Simulate a Build 01 profile, including a mismatch, before a legitimate upgrade.
    write(dll, 'inert build 01')
    meta['build01'] = digest(dll)
    write(manifest, json.dumps(meta))
    run(exe, '--install', game, refused=True)
    assert digest(dll) == meta['build01']
    write(ready, meta['build01'].upper())
    write(cfg, read(cfg) + 'comfort_deadzone_sprint_deg=4\n')
    run(exe, '--install', game)
    assert 'comfort_deadzone_sprint_deg=4' in read(cfg)
    assert digest(next(config.glob('PhysicalTurning-01-*/LibOVRRT64_1.dll'))) == meta['build01']
    assert digest(dll) == meta['layer']
    # Recognize every previous package, including the script-free installer refresh.
    assert meta['build14'] == '3fd4f89ee581a4372f59d9c445382e83da62e39d83c4bde83d4e69fcaf0a093d'
    assert meta['build15'] == 'e2a851fd34ebc9c75f2977e10bb7eaa7e6b6a62e3470b159a7ad66461e1b3557'
    assert meta['build16'] == '7527f8eef85718d75a73d5344fe1dcc680ceab0d9bd566ebb8185822952f79ac'
    assert meta['build17'] == '4adc4b9afc6704a93d95ae95f5fb0b4cebcdb482364719f3afa25bc67e2068e5'
    assert meta['build18'] == 'e9dd828b473346dd87ba7b66a615048457a2a4662dc3be8f8695b66d42ed7604'
    assert meta['build19'] == '5f7997efc9cd64d1539a6659e87896c8dee8e72c070cd9ba498e6ecb02efdf44'
    assert meta['build20'] == '5664b4fbb7b36371218c6cf4a23939cd916cea324c6913df213429b142f2930c'
    for previous in ('original02', 'installer02', 'build03', 'build04', 'build05', 'build06', 'build07', 'build08', 'preview09', 'build09', 'build10', 'build11', 'build12', 'build13', 'build14', 'build15', 'build16', 'build17', 'build18', 'build19', 'build20', 'build21', 'build22', 'build23'):
        version = int(previous[-2:])
        write(dll, 'simulated ' + previous)
        meta[previous] = digest(dll)
        write(manifest, json.dumps(meta))
        write(ready, meta[previous].upper())
        write(cfg, 'mirror=1\ncomfort_deadzone_stand_deg=13\ncomfort_walk_follow_ms=75\ncomfort_deadzone_sprint_deg=4\nroomscale_enable=0\ncomfort_body_lock=1\ncomfort_body_lock_lean_cm=0\ncomfort_bob_pct=0\ncomfort_sway_pct=0\n')
        if version == 9:
            write(cfg, read(cfg) + 'comfort_eye_anchor=0\n Comfort_Eye_Anchor = 1\ncomfort_down_deg=32\ncomfort_motion_trace=1\n')
        elif version >= 10:
            write(cfg, read(cfg) + 'comfort_eye_anchor=1\ncomfort_ground_anchor=0\ncomfort_forward_pct=72\n')
        if version >= 11:
            write(cfg, read(cfg) + 'comfort_crouch_blend_ms=35\ncomfort_direction_deg=8\n')
        if version >= 15:
            write(cfg, read(cfg) + 'comfort_reuse_neutral=0\ncomfort_early_posture=0\ncomfort_parkour_ms=75\ncomfort_correction_log=0\n')
        if version >= 14:
            write(cfg, read(cfg) + 'comfort_direct_pelvis=0\ncomfort_hip_center_pct=42\ncomfort_chest_clearance_cm=11\n')
        if version >= 12:
            if version >= 13:
                write(cfg, read(cfg) + 'comfort_body_alignment_return_ms=90\n')
            write(cfg, read(cfg) + 'comfort_body_alignment_pct=67\ncomfort_stand_follow_ms=60\ncomfort_down_deg=55\n')
        if version >= 16:
            write(cfg, read(cfg) + torso_edits + 'rig_arm_fit_follow_cm=3\nrig_arm_fit_shoulder_cm=8\n')
        if version >= 17:
            write(cfg, read(cfg) + animation_edits)
        if version >= 20:
            write(cfg, read(cfg) + hand_edits + 'cam_eye_forward=1.15\n')
        if version >= 21:
            write(cfg, read(cfg) + viewer_edits + 'overlay_advanced=1\n')
            turn = '15.00' if version >= 22 else '33'
            write(cfg, read(cfg) + f'ui_hud_follow_deg={turn}\nui_hud_follow_delay_ms=0\nui_hud_follow_ms=220\n')
        if version >= 18:
            write(cfg, read(cfg) + position_edits + 'comfort_body_follows_head=1\n')
            expected = read(cfg)
            if version < 23:
                expected = expected.replace('ui_hud_follow_deg=15.00', 'ui_hud_follow_deg=1')
            previous_settings = expected.splitlines()
        saved = digest(cfg)
        run(exe, '--install', game)
        if version >= 21:
            assert set(viewer_edits.splitlines()) <= set(read(cfg).splitlines())
            assert 'overlay_advanced=1' in read(cfg)
        else:
            assert all(key not in read(cfg) for key, *_ in viewer)  # Inherit new defaults.
        if version >= 20:
            assert set(hand_edits.splitlines()) <= set(read(cfg).splitlines())
            assert 'cam_eye_forward=1.15' in read(cfg) and 'mirror=1' in read(cfg)
        else:
            assert all(key not in read(cfg) for key, *_ in hands)
        if version >= 18:
            assert read(cfg).splitlines() == previous_settings
        else:
            assert all(key not in read(cfg) for key, *_ in position)  # Inherit the DLL defaults on upgrade.
        if version >= 17:
            assert set(animation_edits.splitlines()) <= set(read(cfg).splitlines())
        else:
            assert all(key not in read(cfg) for key, *_ in animation)
        if version >= 16:
            assert set(torso_edits.splitlines()) <= set(read(cfg).splitlines())
            assert 'rig_arm_fit_follow_cm=3' in read(cfg) and 'rig_arm_fit_shoulder_cm=8' in read(cfg)
        assert digest(dll) == meta['layer'] and digest(schema) == meta['schema']
        if version == 9:
            assert [x for x in read(cfg).splitlines() if 'comfort_eye_anchor' in x.lower()] == ['comfort_eye_anchor=0']
            assert 'comfort_down_deg=32' in read(cfg) and 'comfort_motion_trace=1' in read(cfg)
        elif version >= 10:
            # Preserve explicit choices on an upgrade from the calibrated camera build.
            assert 'comfort_eye_anchor=1' in read(cfg) and 'comfort_ground_anchor=0' in read(cfg)
            assert 'comfort_forward_pct=72' in read(cfg)
        if version == 11:
            assert 'comfort_crouch_blend_ms=35' in read(cfg) and 'comfort_direction_deg=8' in read(cfg)
            assert 'comfort_body_alignment_pct' not in read(cfg)  # Uses the new DLL default.
        if version >= 12:
            assert 'comfort_body_alignment_pct=67' in read(cfg)
            assert 'comfort_stand_follow_ms=60' in read(cfg) and 'comfort_down_deg=55' in read(cfg)
            if version >= 13:
                assert 'comfort_body_alignment_return_ms=90' in read(cfg)
            else:
                assert 'comfort_body_alignment_return_ms' not in read(cfg)
        if version == 13:
            for key in ('comfort_direct_pelvis', 'comfort_hip_center_pct', 'comfort_chest_clearance_cm'):
                assert key not in read(cfg)
        if version >= 14:
            assert 'comfort_direct_pelvis=0' in read(cfg)
            assert 'comfort_hip_center_pct=42' in read(cfg) and 'comfort_chest_clearance_cm=11' in read(cfg)
        if version >= 15:
            assert 'comfort_reuse_neutral=0' in read(cfg) and 'comfort_early_posture=0' in read(cfg)
            assert 'comfort_parkour_ms=75' in read(cfg) and 'comfort_correction_log=0' in read(cfg)
            assert 'comfort_crouch_blend_ms=35' in read(cfg) and 'comfort_direction_deg=8' in read(cfg)
        if version == 15:
            assert all(key not in read(cfg) for key, *_ in torso)  # Use the DLL defaults.
        if version == 14:
            for key in ('comfort_reuse_neutral', 'comfort_early_posture', 'comfort_parkour_ms', 'comfort_correction_log'):
                assert key not in read(cfg)  # Use DLL defaults without resetting prior choices.
        assert saved in {digest(p) for p in config.glob(f'PhysicalTurning-{previous[-2:]}-*/ovr2xr.txt')}
        assert 'comfort_deadzone_sprint_deg=4' in read(cfg) and 'roomscale_enable=0' in read(cfg)
        assert 'comfort_deadzone_stand_deg=13' in read(cfg) and 'comfort_walk_follow_ms=75' in read(cfg)
        assert 'comfort_body_lock=1' in read(cfg) and 'comfort_body_lock_lean_cm=0' in read(cfg)
        assert 'comfort_bob_pct=0' in read(cfg) and 'comfort_sway_pct=0' in read(cfg)
        assert meta[previous] in {digest(p) for p in config.glob(f'PhysicalTurning-{previous[-2:]}-*/LibOVRRT64_1.dll')}
        assert digest(backup / dll.name) == original[dll]
    # An alternate 21 with its own matching marker must upgrade, not be
    # treated as the same DLL as the new build.
    write(dll, 'simulated alternate 21')
    meta['other21'].append(digest(dll))
    write(manifest, json.dumps(meta))
    write(ready, digest(dll))
    run(exe, '--install', game)
    assert digest(dll) == meta['layer'] == read(ready)
    assert set(viewer_edits.splitlines()) <= set(read(cfg).splitlines())
    # Local builds have unique linker timestamps. Require the installed
    # schema, DLL identity and ready marker to agree for each schema format.
    for version, fixture, identity in ((21, 'legacy-schema.json', 'legacySchema'),
                                       (23, 'legacy-schema23.json', 'legacySchema23')):
        write(dll, f'simulated local {version}')
        write(ready, digest(dll))
        template = Path('build') / fixture
        current_schema = read(template)
        assert digest(template) == meta[identity]
        doc_hash = json.loads(current_schema)['dll_md5']
        assert doc_hash == '0' * 32 and current_schema.count(doc_hash) == 1
        run(exe, '--install', game, refused=True)  # wrong DLL identity in the schema
        local_schema = current_schema.replace(doc_hash, digest(dll, 'md5'))
        write(schema, local_schema.replace('comfort_desktop_run_pct', 'comfort_desktop_bad_pct'))
        run(exe, '--install', game, refused=True)  # correct identity, mismatched rows
        write(schema, local_schema)
        write(ready, 'f' * 64)
        run(exe, '--install', game, refused=True)  # wrong backup marker
        write(ready, digest(dll))
        # The old 90 default moves to 100 even with decimal formatting.
        # A HUD angle of 15 is a user choice from Build 23 onward.
        write(cfg, 'mirror=1\nui_hud_follow_deg=15\n Comfort_Desktop_FOV_Deg = 90.00\n'
              'comfort_desktop_blur_pct=25\ncomfort_body_follows_head=1\n')
        expected = read(cfg).replace('90.00', '100')
        if version < 23:
            expected = expected.replace('ui_hud_follow_deg=15', 'ui_hud_follow_deg=1')
        run(exe, '--install', game)
        assert digest(dll) == meta['layer'] == read(ready)
        assert digest(schema) == meta['schema'] and read(cfg) == expected
        assert digest(backup / dll.name) == original[dll]
    write(cfg, 'mirror=1\nui_hud_follow_deg=1\ncomfort_body_follows_head=1\n')
    # An ordinary reinstall keeps explicit settings, including zeros.
    # Set these explicitly before Repair so even a fresh stock schema cannot lose them.
    write(cfg, read(cfg) + 'comfort_body_alignment_pct=0\ncomfort_crouch_blend_ms=0\ncomfort_animation_lock=0\ncomfort_stand_follow_ms=0\ncomfort_direction_deg=0\n'
          'comfort_direct_pelvis=0\ncomfort_hip_center_pct=0\ncomfort_chest_clearance_cm=0\n'
          'comfort_reuse_neutral=0\ncomfort_early_posture=0\ncomfort_parkour_ms=0\ncomfort_correction_log=0\n' + position_edits + hand_edits + viewer_edits + focus_edits)
    saved = digest(cfg)
    run(exe, '--install', game)
    assert digest(cfg) == saved and digest(dll) == meta['layer']
    # Simulate a stock Repair that replaced only the patched DLL. A stale marker by
    # itself must never authorize an overwrite of an unknown DLL or damaged backup.
    release = config / 'launcher_release.txt'
    write(release, f"# release=1.2.7\n{meta['stock']}  {dll.name}\n")
    write(ready, meta['build20'].upper())
    stock = backup / dll.name
    shutil.copyfile(stock, dll)

    def assert_refused(path, replacement):
        before = path.read_bytes()
        if replacement is None:
            path.unlink()
        else:
            write(path, replacement)
        state = {p: digest(p) for p in (dll, cfg, binds, schema, *backup.iterdir())}
        snapshots = set(config.glob('PhysicalTurning-*'))
        for action in ('--install', '--restore'):
            run(exe, action, game, refused=True)
            assert all(digest(p) == value for p, value in state.items())
            assert set(config.glob('PhysicalTurning-*')) == snapshots
        path.write_bytes(before)

    assert_refused(dll, 'unrecognized layer')
    assert_refused(dll, 'simulated build19')  # Known DLL with a different ready marker.
    assert_refused(ready, '0' * 64)
    assert_refused(ready, None)
    assert_refused(stock, 'corrupt original')
    assert_refused(backup / 'launcher_schema.json.absent', None)
    assert_refused(record, 'release=1.2.8\nmode=vr\n')
    assert_refused(record, 'release=1.2.7\nmode=flatcoop\n')
    assert_refused(record, 'release=1.2.7\nmode=vr\nmode=flat\n')
    assert_refused(release, None)
    assert_refused(release, read(release).replace('1.2.7', '1.2.8'))
    assert_refused(release, read(release).replace(meta['stock'], '0' * 32))
    originals = {p: digest(p) for p in backup.iterdir() if p != ready}
    for version in ('20', '24'):
        if version == '24':
            # Deliberate edits after installing 24 survive both reapply and Repair.
            write(cfg, read(cfg).replace('comfort_desktop_fov_deg=103', 'comfort_desktop_fov_deg=90')
                  .replace('ui_hud_follow_deg=1\n', 'ui_hud_follow_deg=15\n'))
            before_reapply = digest(cfg)
            run(exe, '--install', game)
            assert digest(cfg) == before_reapply
        shutil.copyfile(stock, dll)
        write(schema, 'simulated reverted schema')
        before = {p.name: digest(p) for p in (dll, cfg, binds, schema)}
        values = sorted(read(cfg).splitlines())
        run(exe, '--install', game)
        snapshot, = config.glob(f'PhysicalTurning-repaired-{version}-*')
        assert all(digest(snapshot / name) == value for name, value in before.items())
        assert read(snapshot / 'ready') == original[dll]
        assert digest(dll) == read(ready) == meta['layer'] and digest(schema) == meta['schema']
        assert sorted(read(cfg).splitlines()) == values
        assert all(digest(p) == value for p, value in originals.items())
    # Apply the optional profile on an existing 24 and upgrades from 08 through 23.
    # Include duplicate and mixed-case old settings to check last-value behavior.
    untouched = ['overlay_advanced=1', 'mirror=0', 'cam_eye_forward=1.15', 'roomscale_enable=0', 'comfort_deadzone_crouch_deg=2', 'rig_arm_fit_follow_cm=3', 'rig_arm_fit_shoulder_cm=8']
    for previous in ('24', '08', '09', '10', '11', '12', '13', '14', '15', '16', '17', '18', '19', '20', '21', '22', '23'):
        if previous != '24':
            write(dll, 'simulated build' + previous)
            write(ready, meta['build' + previous])
        write(cfg, '\n'.join(untouched) + '\ncomfort_walk_follow_ms=5\ncomfort_sprint_follow_ms=5\n'
              'comfort_stand_follow_ms=25\ncomfort_body_lock=0\ncomfort_body_lock_lean_cm=0\n'
              'comfort_animation_lock=0\ncomfort_bob_pct=3\ncomfort_sway_pct=5\ncomfort_armed_heading=0\n'
              'comfort_crouch_blend_ms=0\ncomfort_camera_gap_ms=0\ncomfort_down_deg=0\ncomfort_forward_pct=0\ncomfort_eye_anchor=1\ncomfort_ground_anchor=0\n'
              'comfort_forced_rotation=1\ncomfort_straight_deg=20\ncomfort_strafe_pct=0\n'
              'comfort_body_alignment_pct=0\n Comfort_Body_Alignment_Pct = 47\ncomfort_body_alignment_return_ms=0\n'
              'comfort_direct_pelvis=0\ncomfort_hip_center_pct=0\ncomfort_chest_clearance_cm=0\n'
              'comfort_reuse_neutral=0\ncomfort_early_posture=0\ncomfort_parkour_ms=0\ncomfort_correction_log=0\n Comfort_parkour_ms = 84\n'
              'comfort_direction_deg=0\n Comfort_direction_deg = 29\n Comfort_Torso_Twist_Deg = 56\n' + torso_edits + animation_edits + position_edits + hand_edits + viewer_edits + focus_edits)
        saved = digest(cfg)
        run(exe, '--install-defaults', game)
        assert digest(dll) == meta['layer'] and digest(schema) == meta['schema']
        assert saved in {digest(p) for p in config.glob(f'PhysicalTurning-{previous}-*/ovr2xr.txt')}
        expected = untouched + ['comfort_body_follows_head=1'] + [f'{k}={v}' for k, v in recommended.items()]
        assert sorted(read(cfg).splitlines()) == sorted(expected)
        snapshots = set(config.glob('PhysicalTurning-24-*'))
        run(exe, '--install-defaults', game)
        assert set(config.glob('PhysicalTurning-24-*')) == snapshots
        assert digest(backup / dll.name) == original[dll]
    # An unchanged defaults profile should not skip reinstalling a repaired DLL.
    saved = digest(cfg)
    shutil.copyfile(stock, dll)
    run(exe, '--install-defaults', game)
    assert digest(cfg) == saved and digest(dll) == meta['layer']
    run(exe, '--restore', game)
    assert all(digest(path) == expected for path, expected in original.items())
    assert not schema.exists() and not backup.exists()
    # Restore also works directly after Repair. Keep the user's last profile in the undo folder.
    run(exe, '--install', game)
    write(cfg, read(cfg) + hand_edits + viewer_edits + focus_edits)
    saved = digest(cfg)
    shutil.copyfile(stock, dll)
    undo = set(config.glob('PhysicalTurning-before-restore-*'))
    run(exe, '--restore', game)
    added, = set(config.glob('PhysicalTurning-before-restore-*')) - undo
    assert digest(added / cfg.name) == saved and digest(added / dll.name) == original[dll]
    assert all(digest(path) == expected for path, expected in original.items())
    assert not schema.exists() and not backup.exists()
    print('Install, mismatch refusal, 01 to 23 upgrades, local profiles, HUD and desktop FOV migration, eye migration, defaults, saved settings, idempotency, Repair and restore passed.')


def launcher():
    release = bundle / 'Launcher'
    for name in ('DOCS', 'DESKTOP'):
        folder = work / name
        folder.mkdir()
        os.environ['DLVR_LAUNCHER_TEST_' + name] = str(folder)
    pak = game / 'DW/Data3.pak'
    write(pak, 'inert fixture')
    run(exe, '--prepare')
    for name, checksum in meta['upstream'].items():
        assert digest(release / name) == checksum
    # Do not run the redistributable installer in the fixture.
    (release / 'vc_redist.x64.exe').rename(work / 'vc_redist.x64.exe')

    def check_data():
        assert digest(pak, 'md5') == '082ae5090b13de122fafa2e5905dfad7'

    fork = release / 'DyingLightVR_Physical.exe'
    assert digest(fork) == meta['physical']

    def mode(action, custom=False):
        run(fork if custom else release / 'DyingLightVR_Launcher.exe', '--auto',
            f'game={game};release={release};action={action}')
        check_data()

    # The stock launcher treats even an empty dlvr folder as a pre-existing mod.
    assert not config.exists()
    mode('install')
    stock = digest(dll)
    run(exe, '--install', game)
    check_data()
    assert digest(schema) == meta['schema'] and digest(dll) == meta['layer']
    shot = work / 'desktop.png'
    run(fork, '--game-dir', game, '--release', release, '--shot', 'desktop_camera', shot,
        '--scale', '1.5', '--work', '1920x1040')
    assert shot.read_bytes().startswith(b'\x89PNG') and shot.stat().st_size > 4096
    print('Desktop Camera tab rendered on Windows.')
    settings = config / 'ovr2xr.txt'
    write(settings, read(settings) + '\ncomfort_body_alignment_pct=0\ncomfort_body_alignment_return_ms=0\ncomfort_stand_follow_ms=90\ncomfort_deadzone_stand_deg=18\ncomfort_body_lock=1\ncomfort_body_lock_lean_cm=0\ncomfort_direction_deg=0\ncomfort_ground_anchor=0\ncomfort_eye_anchor=1\ncomfort_crouch_blend_ms=0\n'
          'comfort_direct_pelvis=0\ncomfort_hip_center_pct=42\ncomfort_chest_clearance_cm=11\n'
          'comfort_reuse_neutral=0\ncomfort_early_posture=0\ncomfort_parkour_ms=75\ncomfort_correction_log=0\n' + torso_edits + animation_edits + position_edits + hand_edits + viewer_edits + focus_edits)
    flat = {p: digest(p) for p in (config / 'flat_coop').rglob('*') if p.is_file()}
    assert flat
    mode('flat', custom=True)
    assert not dll.exists() and digest(config / 'flat_off' / dll.name) == meta['layer']
    mode('vr', custom=True)
    assert digest(schema) == meta['schema'] and digest(dll) == meta['layer']
    mode('flat')
    run(exe, '--install', game, refused=True)
    assert not dll.exists() and digest(config / 'flat_off' / dll.name) == meta['layer']
    mode('vr')
    assert digest(schema) == meta['schema'] and digest(dll) == meta['layer']
    assert set((torso_edits + animation_edits + position_edits + hand_edits + viewer_edits + focus_edits).splitlines()) <= set(read(settings).splitlines())
    assert 'comfort_body_alignment_pct=0' in read(settings)
    assert 'comfort_body_alignment_return_ms=0' in read(settings)
    assert 'comfort_direct_pelvis=0' in read(settings)
    assert 'comfort_hip_center_pct=42' in read(settings) and 'comfort_chest_clearance_cm=11' in read(settings)
    assert 'comfort_reuse_neutral=0' in read(settings) and 'comfort_early_posture=0' in read(settings)
    assert 'comfort_parkour_ms=75' in read(settings) and 'comfort_correction_log=0' in read(settings)
    assert 'comfort_body_lock_lean_cm=0' in read(settings) and 'comfort_body_lock=1' in read(settings)
    assert 'comfort_stand_follow_ms=90' in read(settings) and 'comfort_deadzone_stand_deg=18' in read(settings)
    assert 'comfort_direction_deg=0' in read(settings) and 'comfort_crouch_blend_ms=0' in read(settings)
    assert 'comfort_ground_anchor=0' in read(settings) and 'comfort_eye_anchor=1' in read(settings)
    assert all(digest(path) == expected for path, expected in flat.items())
    backup = config / 'PhysicalTurning-127-backup'
    original = {p: digest(p) for p in backup.iterdir()}
    edits = sorted(read(settings).splitlines())
    mode('repair')
    assert digest(dll) == stock
    run(exe, '--install', game)
    assert digest(dll) == meta['layer'] and digest(schema) == meta['schema']
    assert sorted(read(settings).splitlines()) == edits
    assert all(digest(p) == value for p, value in original.items())
    assert all(digest(path) == expected for path, expected in flat.items())
    mode('repair')
    assert digest(dll) == stock
    run(exe, '--restore', game)
    assert digest(dll) == stock and digest(dll, 'md5') == meta['stock'].lower()
    assert not backup.exists()
    check_data()
    print('Official download, stock install, Build 24, flat co-op, return to VR, Repair, reapply and restore passed.')


with tempfile.TemporaryDirectory(prefix='DLVR test ') as base:
    work = Path(base)
    game = work / 'Fake Game'
    config = game / 'dlvr'
    (game / 'DW').mkdir(parents=True)
    write(game / 'DyingLightGame.exe', 'inert fixture')
    dll, schema = game / 'LibOVRRT64_1.dll', config / 'launcher_schema.json'
    bundle = shutil.copytree(Path('physical-build'), work / 'Build 24')
    exe, manifest = bundle / 'Build24.exe', bundle / 'build.json'
    meta = json.loads(read(manifest))
    {'profile': profile, 'launcher': launcher}[sys.argv[1]]()
