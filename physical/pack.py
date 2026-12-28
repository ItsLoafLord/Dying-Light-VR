"""Package a replacement VR layer and its matching launcher preferences."""
from pathlib import Path
import hashlib
import json
import shutil
import subprocess
import sys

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
    ('stand', 25, 'Standing', "Free look while standing. The body follows the part of a turn beyond this angle."),
    ('walk', 10, 'Walking', "Walk straight during small glances. Turn farther to bring your body and movement around."),
    ('sprint', 6, 'Sprinting', "A smaller angle follows deliberate turns sooner while sprinting."),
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
removed = {'comfort_turn_mode', 'comfort_snap_angle', 'comfort_snap_repeat_ms',
           'comfort_body_follows_head', 'vr_turn', 'vr_decouple_move', 'vr_decouple_max_deg'}
for r in doc['settings']:
    if r['key'] in removed:
        continue
    if r['key'] == 'swap_sticks_buttons':
        r['help'] = 'Swap the movement stick and face buttons. Turn physically with either hand layout.'
    rows.append(r)
doc['settings'] = rows
doc['dll_md5'] = hashlib.md5(binary).hexdigest()  # launcher file identity
out = Path('physical-build')
out.mkdir(exist_ok=True)
for item in [dll, 'LICENSE', 'THIRD_PARTY_NOTICES.txt', 'physical/Install.cmd',
             'physical/Restore.cmd', 'physical/PhysicalTurning.ps1', 'physical/README.md']:
    shutil.copy2(item, out)
shutil.copy2('sdk-ovr/LICENSE.txt', out / 'OCULUS_SDK_LICENSE.txt')
(out / 'launcher_schema.json').write_text(json.dumps(doc, ensure_ascii=False), encoding='utf-8')
revision = subprocess.check_output(['git', 'rev-parse', 'HEAD'], text=True).strip()
manifest = dict(stock=original, layer=hashlib.sha256(binary).hexdigest(),
                schema=hashlib.sha256((out / 'launcher_schema.json').read_bytes()).hexdigest(),
                source='https://github.com/ItsLoafLord/Dying-Light-VR/tree/' + revision)
(out / 'build.json').write_text(json.dumps(manifest, indent=2), encoding='ascii')
print('Physical turning for 1.2.7', revision, 'DLL bytes', len(binary), 'SHA256', manifest['layer'])
