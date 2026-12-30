"""Build and test the Windows VR-layer ZIP in a clean temporary workspace."""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import urllib.request
import zipfile


ROOT = Path(__file__).resolve().parents[1]
OCULUS = 'd828e816b331125aa541d9840fdb80016cdc6c22'
SCHEMA = 'dcab221606e3364bea832e73bf1abdfb0f83bcd2bffd3543ee8f7ceb970a72a1'
# vcpkg-tool release referenced by the vcpkg.json baseline's bootstrap script.
TOOL_TAG = '2026-07-27'
TOOL_SHA = '13b8175e99a884c5ad34249218754b45541a1a63f216e92603aee57a285ac741'


def run(*args):
    print('>', subprocess.list2cmdline(args), flush=True)
    subprocess.run(args, check=True)


def download(url, path, expected):
    print('Downloading', path.name)
    with urllib.request.urlopen(url, timeout=120) as response:
        data = response.read()
    if hashlib.sha256(data).hexdigest() != expected:
        raise ValueError(f'Unexpected SHA-256 for {path.name}. Check your download and source version.')
    path.write_bytes(data)


def toolchain():
    if not shutil.which('git'):
        raise RuntimeError('Install Git for Windows with command-line access.')
    finder = Path(os.environ['ProgramFiles(x86)']) / 'Microsoft Visual Studio/Installer/vswhere.exe'
    if not finder.is_file():
        raise RuntimeError('Install Visual Studio 2022 or later with Desktop development with C++ and the Windows SDK.')
    instances = json.loads(subprocess.check_output([
        finder, '-utf8', '-format', 'json', '-products', '*', '-requires',
        'Microsoft.VisualStudio.Component.VC.Tools.x86.x64']))
    for vs in instances:
        major = int(vs['installationVersion'].split('.')[0])
        folder = Path(vs['installationPath'])
        vcvars = folder / 'VC/Auxiliary/Build/vcvars64.bat'
        if major < 17 or not vcvars.is_file():
            continue
        bundled = folder / 'Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe'
        for cmake in (shutil.which('cmake'), bundled):
            if not cmake or not Path(cmake).is_file():
                continue
            info = json.loads(subprocess.check_output([cmake, '-E', 'capabilities']))
            for option in info['generators']:
                if not option['name'].startswith(f'Visual Studio {major} '):
                    continue
                # Capture vcvars64's environment for this process only.
                env = dict(os.environ, DLVR_VCVARS=str(vcvars))
                values = subprocess.check_output(
                    'cmd.exe /d /u /s /c "call "%DLVR_VCVARS%" >nul && set"',
                    env=env, encoding='utf-16-le')
                for line in values.splitlines():
                    key, eq, value = line.partition('=')
                    if key and eq:
                        os.environ[key] = value
                os.environ['VCPKG_VISUAL_STUDIO_PATH'] = str(folder)
                os.environ['PATH'] = str(Path(cmake).parent) + os.pathsep + os.environ['PATH']
                print('Using', option['name'], 'at', folder)
                return cmake, option['name']
    raise RuntimeError('Install the x64 C++ tools, Windows SDK and matching CMake for Visual Studio 2022 or newer.')


def checkout(repo, folder, revision, sparse=None):
    if not re.fullmatch('[0-9a-f]{40}', revision):
        raise ValueError(f'Invalid pinned revision for {repo}')
    run('git', 'clone', '--filter=blob:none', '--no-checkout', '--config', 'core.longpaths=true',
        f'https://github.com/{repo}.git', folder)
    if sparse:
        run('git', '-C', folder, 'sparse-checkout', 'set', sparse)
    run('git', '-C', folder, 'checkout', '--detach', revision)
    if subprocess.check_output(['git', '-C', folder, 'rev-parse', 'HEAD'], text=True).strip() != revision:
        raise RuntimeError(f'Unexpected revision of {repo}')


def dependencies():
    checkout('jherico/OculusSDK', 'sdk-ovr', OCULUS, 'LibOVR/Include')
    shutil.copytree('sdk-ovr/LibOVR/Include', 'third_party/OVR/Include')
    download('https://github.com/bymodify-ux/Dying-Light-VR/releases/download/1.2.7/settings_schema.json',
             Path('settings_schema.json'), SCHEMA)
    baseline = json.loads(Path('vcpkg.json').read_text(encoding='utf-8-sig'))['builtin-baseline']
    checkout('microsoft/vcpkg', 'vcpkg', baseline)
    vcpkg = Path('vcpkg').resolve()
    metadata = (vcpkg / 'scripts/vcpkg-tool-metadata.txt').read_text(encoding='utf-8-sig')
    if 'VCPKG_TOOL_RELEASE_TAG=' + TOOL_TAG not in metadata.splitlines():
        raise RuntimeError('The vcpkg baseline has changed. Update the verified tool version and SHA-256.')
    # Same executable as bootstrap-vcpkg.bat on Windows x64. Verify the binary
    # directly without running a PowerShell bootstrapper or changing policy.
    download(f'https://github.com/microsoft/vcpkg-tool/releases/download/{TOOL_TAG}/vcpkg.exe',
             vcpkg / 'vcpkg.exe', TOOL_SHA)
    os.environ['VCPKG_ROOT'] = str(vcpkg)
    os.environ['VCPKG_DISABLE_METRICS'] = '1'
    run(vcpkg / 'vcpkg.exe', 'version', '--disable-metrics')
    return vcpkg / 'scripts/buildsystems/vcpkg.cmake'


def compile_tests():
    cl = ['cl', '/nologo', '/EHsc', '/std:c++17', '/W4']
    # Keep the portable suites in lockstep with the Windows CI job.
    workflow = (ROOT / '.github/workflows/physical-turning.yml').read_text(encoding='utf-8')
    match = re.search(r'for %%T in \(([\w\s]+)\) do', workflow)
    if not match:
        raise RuntimeError('Could not read the test list in .github/workflows/physical-turning.yml.')
    tests = match[1].split()
    for suite in ('viewer_motion', 'viewer_pair', 'viewer_stereo'):
        if suite not in tests:
            tests.append(suite)
    for name in tests:
        run(*cl, r'/Isrc\ovr2xr', r'/Isrc\common', f'src/tests/{name}_test.cpp', f'/Fe:{name}.exe')
        run(Path(name + '.exe').resolve())
    run(*cl, r'/Isrc\launcher', r'/Isrc\setup', 'src/tests/body_lock_schema_test.cpp',
        '/Fe:body_lock_schema_test.exe')
    for name in ('desktop21_warp', 'viewer_capture'):
        run(*cl, r'/Isrc\ovr2xr', f'src/tests/{name}_test.cpp', f'/Fe:{name}.exe',
            '/link', 'd3d11.lib', 'd3dcompiler.lib')
        run(Path(name + '.exe').resolve())


def package(build):
    python = [sys.executable, '-I', '-u']
    run(*python, 'physical/pack.py')
    run(*python, f'physical/verify{build}.py')
    run(Path('body_lock_schema_test.exe').resolve(), 'physical-build/launcher_schema.json')
    for mode in ('profile', 'launcher'):
        run(*python, 'physical/test_installer.py', mode)
    bundle = Path('physical-build')
    coop = (bundle / 'Co-op.txt').read_text(encoding='ascii')
    pose = re.search(r'VR pose build ID\s+([0-9A-F]{8})\b', coop)
    if not pose:
        raise RuntimeError('Missing verified co-op build ID.')
    name = f'DyingLightVR-1.2.7-Build{build}-Win64-{pose[1]}.zip'
    output = ROOT / name
    with zipfile.ZipFile(name, 'x', compression=zipfile.ZIP_DEFLATED) as archive:
        for file in sorted(bundle.rglob('*')):
            if file.is_file():
                archive.write(file, file.relative_to(bundle))
    with zipfile.ZipFile(name) as archive:
        if archive.testzip() is not None:
            raise RuntimeError('ZIP verification failed.')
    # An interrupted or full-disk copy cannot leave a partial ZIP in the
    # source folder. Windows rename refuses to overwrite an existing file.
    with tempfile.TemporaryDirectory(prefix='dlvr-output-', dir=ROOT) as staging:
        staged = Path(staging) / name
        shutil.copyfile(name, staged)
        if output.exists():
            raise FileExistsError(f'Kept existing ZIP at {output}.')
        staged.rename(output)
    print(f'\nBuild passed. Use this same ZIP on both VR PCs.\n{output}')


def main():
    if sys.platform != 'win32':
        raise RuntimeError('Run Build-Windows.cmd on Windows x64.')
    if not (ROOT / 'vcpkg.json').is_file() or not (ROOT / '.github/workflows/physical-turning.yml').is_file():
        raise RuntimeError('Extract the full fork source ZIP, including the .github folder.')
    cmake, generator = toolchain()
    csc = Path(os.environ['WINDIR']) / 'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
    if not csc.is_file():
        raise RuntimeError('The Windows .NET Framework 4 x64 compiler is missing.')
    installers = list((ROOT / 'physical').glob('Build[0-9]*.cs'))
    if len(installers) != 1 or not (ROOT / 'src/ovr2xr/ovr2xr.cpp').is_file():
        raise RuntimeError('Extract the full fork source ZIP before running Build-Windows.cmd.')
    build = installers[0].stem[5:]
    revision = 'source-archive'
    if (ROOT / '.git').exists():
        revision = subprocess.check_output(['git', '-C', ROOT, 'rev-parse', 'HEAD'], text=True).strip()
    os.environ['DLVR_SOURCE_REVISION'] = revision
    with tempfile.TemporaryDirectory(prefix='dlvr-') as temp:
        previous = Path.cwd()
        try:
            os.chdir(temp)
            for folder in ('src', 'physical'):
                shutil.copytree(ROOT / folder, folder)
            if (ROOT / 'launcher_art').is_dir():
                shutil.copytree(ROOT / 'launcher_art', 'launcher_art')
            for file in ('LICENSE', 'THIRD_PARTY_NOTICES.txt', 'CMakeLists.txt', 'vcpkg.json'):
                shutil.copyfile(ROOT / file, file)
            run(csc, '/nologo', '/target:winexe', '/platform:x64', '/optimize+', f'/out:Build{build}.exe',
                '/r:System.Core.dll', '/r:System.Drawing.dll', '/r:System.Windows.Forms.dll',
                '/r:System.Web.Extensions.dll', f'physical/Build{build}.cs', 'physical/Installer.cs')
            compile_tests()
            toolchain_file = dependencies()
            run(cmake, '-S', '.', '-B', 'build', '-G', generator, '-A', 'x64',
                f'-DCMAKE_TOOLCHAIN_FILE={toolchain_file}', '-DDLVR_BETA_BUILD=ON')
            os.environ['CL'] = '/MP3'
            run(cmake, '--build', 'build', '--config', 'Release', '--target', 'LibOVRRT64_1', 'DyingLightVR_Launcher', '--parallel', '3')
            package(build)
        finally:
            os.chdir(previous)


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError) as error:
        sys.exit(f'Build failed. {error}')
