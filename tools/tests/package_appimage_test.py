"""AppImage packager collects linuxdeploy output before the temp dir is deleted."""
import contextlib
import filecmp
import importlib.util
import io
import os
import shutil
import subprocess
import tempfile
import json
import tarfile
import unittest
from pathlib import Path
from unittest.mock import patch
import sys


ROOT = Path(__file__).resolve().parents[2]
# package_appimage.py imports its sibling modules from tools/.
sys.path.insert(0, str(ROOT / 'tools'))
# What compiler_libraries() reports. linuxdeploy is mocked, so they need not exist.
COMPILER_RUNTIMES = [Path('/toolchain/libstdc++.so.6'), Path('/toolchain/libgcc_s.so.1')]


def create_mock_apprun(cmd):
    appdir = Path(cmd[cmd.index('--appdir') + 1])
    entry = appdir / 'AppRun'
    entry.write_bytes(b'mock executable')
    entry.chmod(0o755)


@contextlib.contextmanager
def offline_checks(module):
    """Replace the steps that need a real compiler, readelf, ldd and ELF files.

    test_appimage_compat.py covers their parsing and version policy.
    """
    with tempfile.TemporaryDirectory() as runtime_directory:
        runtime = Path(runtime_directory) / 'runtime-x86_64'
        runtime.write_bytes(b'package')
        (runtime.parent / 'licenses').mkdir()
        for filename in ('runtime-relink.tar.gz', 'build-packages.txt', 'runtime.sha256', 'patch.sha256'):
            (runtime.parent / filename).write_bytes(b'fixture')
        with patch.object(module, 'APPIMAGE_RUNTIME', runtime), \
            patch.object(module, 'compiler_libraries', return_value=COMPILER_RUNTIMES), \
            patch.object(module, 'validate_abi') as abi, \
            patch.object(module, 'validate_image_runtime'), \
            patch.object(module, 'validate_loader') as loader:
            yield abi, loader


def with_image(linuxdeploy):
    """Route linuxdeploy calls to `linuxdeploy` and also stand in for the image.

    `<image> --appimage-extract` unpacks what the --output pass packed, the
    AppDir, as squashfs-root in its working directory.
    """
    packed = []

    def run(cmd, **kwargs):
        if [str(argument) for argument in cmd[1:]] == ['--appimage-extract']:
            shutil.copytree(packed[-1], Path(kwargs['cwd']) / 'squashfs-root', symlinks=True)
            return subprocess.CompletedProcess(cmd, 0)
        if '--output' in cmd:
            packed.append(cmd[cmd.index('--appdir') + 1])
        return linuxdeploy(cmd, **kwargs)
    return run


def load_packager():
    spec = importlib.util.spec_from_file_location('package_appimage', ROOT / 'tools/package_appimage.py')
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class PackageAppImageTests(unittest.TestCase):
    def test_runtime_mismatch_is_rejected(self):
        module = load_packager()
        with tempfile.TemporaryDirectory() as temporary:
            runtime = Path(temporary) / 'runtime'
            image = Path(temporary) / 'image'
            runtime.write_bytes(bytes(16) + b'pinned runtime')
            image.write_bytes(b'1234567890123456pinned runtime' + b'squashfs payload')
            with patch.object(module.subprocess, 'check_output', return_value=
                              '.digest_md5 PROGBITS 00000000 000000 000010'):
                module.validate_image_runtime(image, runtime)
                image.write_bytes(bytes(16) + b'other runtime' + b'squashfs payload')
                with self.assertRaisesRegex(SystemExit, 'selected runtime'):
                    module.validate_image_runtime(image, runtime)

    def test_explicit_appdir_persists_final_linuxdeploy_tree(self):
        module = load_packager()
        with tempfile.TemporaryDirectory(prefix='lo-persist-appdir-') as tmp:
            base = Path(tmp)
            binaries = base / 'build' / 'LostOdysseyRecomp'
            binaries.mkdir(parents=True)
            (binaries / 'LostOdysseyRecomp').write_bytes(b'mock-runtime')
            (binaries / 'libdxcompiler.so').write_bytes(b'mock-dxc')
            output = base / 'output'
            destination = output / 'LostOdysseyRecomp.AppDir'
            calls = []

            def fake_linuxdeploy(cmd, **kwargs):
                calls.append(list(cmd))
                appdir = Path(cmd[cmd.index('--appdir') + 1])
                if '--output' not in cmd:
                    create_mock_apprun(cmd)
                    library = appdir / 'usr/lib/libcurl.so.4'
                    library.write_bytes(b'linuxdeploy dependency')
                    if os.name != 'nt':
                        (appdir / 'usr/lib/libcurl.so').symlink_to('libcurl.so.4')
                else:
                    (Path(kwargs['cwd']) / 'LostOdysseyRecomp-x86_64.AppImage').write_bytes(b'package')

            argv = ['package_appimage.py', '--build', str(base / 'build'),
                    '--output', str(output), '--appdir', str(destination),
                    '--version', 'v0.7.3']
            with patch.object(sys, 'argv', argv), \
                    patch.object(module.shutil, 'which', return_value='linuxdeploy'), \
                    patch.object(module.subprocess, 'run', side_effect=with_image(fake_linuxdeploy)), \
                    offline_checks(module):
                module.main()

            self.assertEqual(len(calls), 2)
            self.assertEqual((destination / 'usr/bin/LostOdysseyRecomp').read_bytes(), b'mock-runtime')
            self.assertEqual((destination / 'usr/lib/libcurl.so.4').read_bytes(), b'linuxdeploy dependency')
            self.assertEqual((destination / 'AppImage-runtime/runtime-relink.tar.gz').read_bytes(), b'fixture')
            self.assertFalse((destination / 'usr/share/licenses/lost-odyssey-recomp/AppImage-runtime').exists())
            self.assertTrue((destination / 'usr/share/metainfo/io.github.freefrank.LostOdysseyRecomp.metainfo.xml').is_file())
            for filename in ('portrait.png', 'header.png', 'hero.png', 'logo.png', 'icon.png'):
                self.assertEqual((destination / 'usr/share/lost-odyssey-recomp/steam' / filename).read_bytes(),
                                 (ROOT / 'assets/steam' / filename).read_bytes())
            self.assertEqual((destination / 'usr/share/licenses/lost-odyssey-recomp/XeGTAO.txt').read_bytes(),
                             (ROOT / 'thirdparty/licenses/XeGTAO.txt').read_bytes())
            self.assertTrue((destination / 'AppRun').is_file())
            if os.name != 'nt':
                link = destination / 'usr/lib/libcurl.so'
                self.assertTrue(link.is_symlink())
                self.assertEqual(os.readlink(link), 'libcurl.so.4')
            self.assertTrue((output / 'LostOdysseyRecomp-linux-x64-v0.7.3.AppImage').is_file())
            with tarfile.open(output / 'LostOdysseyRecomp-linux-x64-v0.7.3.tar.gz') as archive:
                self.assertEqual(set(archive.getnames()), {'LostOdysseyRecomp.AppImage', 'recomplauncher.json'})
                self.assertEqual(archive.extractfile('LostOdysseyRecomp.AppImage').read(),
                                 (output / 'LostOdysseyRecomp-linux-x64-v0.7.3.AppImage').read_bytes())
                self.assertEqual(archive.getmember('LostOdysseyRecomp.AppImage').mode & 0o777, 0o755)
                profile = json.load(archive.extractfile('recomplauncher.json'))
                # The AppImage carries the same profile at its root.
                self.assertEqual(json.loads((destination / 'recomplauncher.json').read_text(encoding='utf-8')), profile)
                self.assertEqual(profile['prepare']['program'], ['LostOdysseyRecomp.AppImage'])
                self.assertEqual(profile['config'][0]['file'], [{'path': '{data}/settings.ini'}])
                self.assertEqual(profile['saves'], ['{data}/save'])
                self.assertEqual(profile['folders'], {'saves': [{'path': '{data}/save'}],
                                                      'mods': [{'path': '{data}/mods'}],
                                                      'logs': [{'path': '{data}/logs'}],
                                                      'game': [{'path': '{install}/game'}]})
                self.assertTrue(profile['prepare']['keeps_copy'])
                self.assertEqual(profile['prepare']['done'], ['{install}/game/disc1/default.xex'])
                self.assertEqual(profile['start']['env'], {'LO_LOG_DIR': '{data}/logs', 'LO_NO_UPDATE': '1'})
                rows = {row['id']: row for row in profile['settings']}
                self.assertNotIn('backend', rows)
                self.assertNotIn('frame_generation', rows)
                self.assertNotIn('xess_quality', rows)
                self.assertFalse(any(key.startswith('dlss_n') for key in rows))

    def test_explicit_appdir_rejects_existing_destination_without_overwrite(self):
        module = load_packager()
        with tempfile.TemporaryDirectory(prefix='lo-existing-appdir-') as tmp:
            base = Path(tmp)
            destination = base / 'existing.AppDir'
            destination.mkdir()
            marker = destination / 'keep.txt'
            marker.write_text('preserve', encoding='utf-8')
            argv = ['package_appimage.py', '--appdir', str(destination)]
            with patch.object(sys, 'argv', argv), \
                    patch.object(module.subprocess, 'run') as run:
                with self.assertRaisesRegex(SystemExit, 'already exists'):
                    module.main()
            run.assert_not_called()
            self.assertEqual(marker.read_text(encoding='utf-8'), 'preserve')

    def test_collects_appimage_from_linuxdeploy_cwd_before_temp_cleanup(self):
        module = load_packager()
        with tempfile.TemporaryDirectory(prefix='lo-package-appimage-') as tmp:
            base = Path(tmp)
            binaries = base / 'build' / 'LostOdysseyRecomp'
            binaries.mkdir(parents=True)
            (binaries / 'LostOdysseyRecomp').write_bytes(b'mock-runtime')
            (binaries / 'libdxcompiler.so').write_bytes(b'mock-dxc')
            output = base / 'output'
            calls = []

            def fake_linuxdeploy(cmd, **kwargs):
                calls.append(list(cmd))
                self.assertIn('--desktop-file', cmd)
                self.assertIn('--icon-file', cmd)
                self.assertEqual(cmd[cmd.index('--exclude-library') + 1], 'libwayland*')
                self.assertEqual([cmd[index + 1] for index, argument in enumerate(cmd)
                                  if argument == '--library'],
                                 [str(library) for library in COMPILER_RUNTIMES])
                if '--output' not in cmd:
                    create_mock_apprun(cmd)
                    return
                cwd = Path(kwargs['cwd'])
                produced = cwd / 'LostOdysseyRecomp-x86_64.AppImage'
                produced.write_bytes(b'successful mock package')
                self.assertTrue(produced.exists())
                self.assertIn('--appdir', cmd)
                self.assertEqual(cmd[cmd.index('--output') + 1], 'appimage')
                # Exclusion must be requested while linuxdeploy resolves
                # dependencies, before this call emits the sealed image.
                self.assertIn('--exclude-library', cmd)
                self.assertEqual(cmd[cmd.index('--exclude-library') + 1], 'libwayland*')

            argv = [
                'package_appimage.py',
                '--build', str(base / 'build'),
                '--output', str(output),
                '--version', 'v0.5.13',
            ]
            with patch.object(sys, 'argv', argv), \
                    patch.object(module.shutil, 'which', return_value='linuxdeploy'), \
                    patch.object(module.subprocess, 'run', side_effect=with_image(fake_linuxdeploy)), \
                    offline_checks(module):
                module.main()

            destination = output / 'LostOdysseyRecomp-linux-x64-v0.5.13.AppImage'
            self.assertEqual(len(calls), 2)
            self.assertNotIn('--output', calls[0])
            self.assertIn('--output', calls[1])
            self.assertTrue(destination.is_file())
            self.assertEqual(destination.read_bytes(), b'successful mock package')

    def test_relative_linuxdeploy_is_resolved_before_subprocess_cwd_change(self):
        module = load_packager()
        with tempfile.TemporaryDirectory(prefix='lo-relative-linuxdeploy-') as tmp:
            base = Path(tmp)
            binaries = base / 'build' / 'LostOdysseyRecomp'
            binaries.mkdir(parents=True)
            (binaries / 'LostOdysseyRecomp').write_bytes(b'mock-runtime')
            (binaries / 'libdxcompiler.so').write_bytes(b'mock-dxc')
            tool_dir = base / 'out' / 'tools' / 'linuxdeploy'
            tool_dir.mkdir(parents=True)
            if os.name == 'nt':
                tool = tool_dir / 'linuxdeploy.cmd'
                tool.write_text('@echo off\r\n', encoding='ascii')
                relative = r'out\tools\linuxdeploy\linuxdeploy.cmd'
            else:
                tool = tool_dir / 'linuxdeploy'
                tool.write_text('#!/bin/sh\n')
                tool.chmod(0o755)
                relative = 'out/tools/linuxdeploy/linuxdeploy'

            captured = {}

            def fake_linuxdeploy(cmd, **kwargs):
                captured['cmd'] = list(cmd)
                captured['cwd'] = kwargs['cwd']
                if '--output' not in cmd:
                    create_mock_apprun(cmd)
                else:
                    self.assertTrue(Path(kwargs['env']['LDAI_RUNTIME_FILE']).is_absolute())
                    Path(kwargs['cwd'], 'LostOdysseyRecomp-x86_64.AppImage').write_bytes(b'ok')

            argv = [
                'package_appimage.py',
                '--build', str(base / 'build'),
                '--output', str(base / 'output'),
                '--version', 'v0.5.13',
                '--linuxdeploy', relative,
            ]
            previous = Path.cwd()
            try:
                os.chdir(base)
                self.assertEqual(module.shutil.which(relative), relative.replace('\\', os.sep)
                                 if os.name == 'nt' else relative)
                with patch.object(sys, 'argv', argv), \
                        patch.object(module.subprocess, 'run', side_effect=with_image(fake_linuxdeploy)), \
                        offline_checks(module):
                    module.main()
            finally:
                os.chdir(previous)

            self.assertTrue(Path(captured['cmd'][0]).is_absolute())
            self.assertEqual(Path(captured['cmd'][0]).resolve(), tool.resolve())
            self.assertNotEqual(Path(captured['cwd']).resolve(), base.resolve())
            destination = base / 'output' / 'LostOdysseyRecomp-linux-x64-v0.5.13.AppImage'
            self.assertTrue(destination.is_file())

    def test_relative_linuxdeploy_executable_survives_real_subprocess_cwd_change(self):
        module = load_packager()
        with tempfile.TemporaryDirectory(prefix='lo-relative-linuxdeploy-run-') as tmp:
            base = Path(tmp)
            binaries = base / 'build' / 'LostOdysseyRecomp'
            binaries.mkdir(parents=True)
            (binaries / 'LostOdysseyRecomp').write_bytes(b'mock-runtime')
            (binaries / 'libdxcompiler.so').write_bytes(b'mock-dxc')
            tool_dir = base / 'out' / 'tools' / 'linuxdeploy'
            tool_dir.mkdir(parents=True)
            # --library arguments shift the position of --output, so scan for it.
            if os.name == 'nt':
                tool = tool_dir / 'linuxdeploy.cmd'
                tool.write_text(
                    '@echo off\r\n'
                    'echo mock executable>"%~2\\AppRun"\r\n'
                    ':scan\r\n'
                    'if "%~1"=="" exit /b 0\r\n'
                    'if "%~1"=="--output" echo successful mock package>LostOdysseyRecomp-x86_64.AppImage\r\n'
                    'shift\r\n'
                    'goto scan\r\n',
                    encoding='ascii')
                relative = r'out\tools\linuxdeploy\linuxdeploy.cmd'
            else:
                tool = tool_dir / 'linuxdeploy'
                tool.write_text("#!/bin/sh\nprintf '%s' 'mock executable' > \"$2/AppRun\"\n"
                                "chmod +x \"$2/AppRun\"\n"
                                "case \" $* \" in *' --output '*)\n"
                                "  printf '%s' 'successful mock package' > LostOdysseyRecomp-x86_64.AppImage ;;\n"
                                "esac\n")
                tool.chmod(0o755)
                relative = 'out/tools/linuxdeploy/linuxdeploy'

            argv = [
                'package_appimage.py',
                '--build', str(base / 'build'),
                '--output', str(base / 'output'),
                '--version', 'v0.5.13',
                '--linuxdeploy', relative,
            ]
            # linuxdeploy really runs; only the extraction of the image is simulated.
            run = with_image(subprocess.run)
            previous = Path.cwd()
            try:
                os.chdir(base)
                with patch.object(sys, 'argv', argv), \
                        patch.object(module.subprocess, 'run', side_effect=run), \
                        offline_checks(module):
                    module.main()
            finally:
                os.chdir(previous)

            destination = base / 'output' / 'LostOdysseyRecomp-linux-x64-v0.5.13.AppImage'
            self.assertTrue(destination.is_file())
            self.assertTrue(destination.stat().st_size > 0)
            self.assertTrue(tool.exists())
            self.assertIn('successful mock package', destination.read_text(encoding='utf-8'))

    def test_missing_entry_stops_before_output_plugin(self):
        module = load_packager()
        with tempfile.TemporaryDirectory(prefix='lo-missing-apprun-') as tmp:
            base = Path(tmp)
            binaries = base / 'build/LostOdysseyRecomp'
            binaries.mkdir(parents=True)
            (binaries / 'LostOdysseyRecomp').write_bytes(b'mock-runtime')
            (binaries / 'libdxcompiler.so').write_bytes(b'mock-dxc')
            output = base / 'output'
            argv = ['package_appimage.py', '--build', str(base / 'build'),
                    '--output', str(output), '--version', 'v0.5.14']
            with patch.object(sys, 'argv', argv), \
                    patch.object(module.shutil, 'which', return_value='linuxdeploy'), \
                    patch.object(module.subprocess, 'run') as run, \
                    offline_checks(module):
                with self.assertRaisesRegex(SystemExit, 'Invalid AppRun entry'):
                    module.main()
            self.assertEqual(run.call_count, 1)
            self.assertNotIn('--output', run.call_args.args[0])
            self.assertEqual(list(output.glob('*.AppImage*')), [])

    def test_staging_tree_and_extracted_image_are_checked_before_publication(self):
        module = load_packager()
        with tempfile.TemporaryDirectory(prefix='lo-final-image-') as tmp:
            base = Path(tmp)
            binaries = base / 'build/LostOdysseyRecomp'
            binaries.mkdir(parents=True)
            (binaries / 'LostOdysseyRecomp').write_bytes(b'mock-runtime')
            (binaries / 'libdxcompiler.so').write_bytes(b'mock-dxc')
            output = base / 'output'
            events = []

            def fake_linuxdeploy(cmd, **kwargs):
                appdir = Path(cmd[cmd.index('--appdir') + 1])
                if '--output' in cmd:
                    events.append(('output plugin', appdir.name))
                    (Path(kwargs['cwd']) / 'LostOdysseyRecomp-x86_64.AppImage').write_bytes(b'package')
                else:
                    events.append(('deploy', appdir.name))
                    create_mock_apprun(cmd)

            argv = ['package_appimage.py', '--build', str(base / 'build'),
                    '--output', str(output), '--version', 'v0.7.30']
            with patch.object(sys, 'argv', argv), \
                    patch.object(module.shutil, 'which', return_value='linuxdeploy'), \
                    patch.object(module.subprocess, 'run', side_effect=with_image(fake_linuxdeploy)), \
                    offline_checks(module) as (abi, loader):
                abi.side_effect = lambda appdir: events.append(('abi', appdir.name))
                # An image whose libraries do not resolve once extracted is not published.
                loader.side_effect = module.CompatibilityError('libmissing.so.1 => not found')
                with self.assertRaises(module.CompatibilityError):
                    module.main()
                self.assertEqual(list(output.glob('*.AppImage*')), [])
                events.clear()
                loader.side_effect = lambda appdir: events.append(('loader', appdir.name))
                module.main()

            # The ABI gate sees the staging tree before the output plugin seals it,
            # then both gates see what the image actually extracts to.
            self.assertEqual(events, [('deploy', 'LostOdysseyRecomp.AppDir'),
                                      ('abi', 'LostOdysseyRecomp.AppDir'),
                                      ('output plugin', 'LostOdysseyRecomp.AppDir'),
                                      ('abi', 'squashfs-root'),
                                      ('loader', 'squashfs-root')])
            self.assertTrue((output / 'LostOdysseyRecomp-linux-x64-v0.7.30.AppImage').is_file())

    @unittest.skipIf(os.name == 'nt', 'POSIX symlink and executable permissions')
    def test_entry_validation_rejects_broken_escaping_and_nonexecutable_targets(self):
        module = load_packager()
        with tempfile.TemporaryDirectory(prefix='lo-invalid-apprun-') as tmp:
            base = Path(tmp)
            appdir = base / 'AppDir'
            appdir.mkdir()
            entry = appdir / 'AppRun'
            entry.symlink_to('missing')
            with self.assertRaisesRegex(SystemExit, 'Invalid AppRun entry'):
                module.validate_apprun(appdir)
            entry.unlink()
            outside = base / 'external'
            outside.write_bytes(b'executable')
            outside.chmod(0o755)
            entry.symlink_to(outside)
            with self.assertRaisesRegex(SystemExit, 'inside the AppDir'):
                module.validate_apprun(appdir)
            entry.unlink()
            target = appdir / 'runtime'
            target.write_bytes(b'executable')
            target.chmod(0o644)
            entry.symlink_to('runtime')
            with self.assertRaisesRegex(SystemExit, 'not executable'):
                module.validate_apprun(appdir)
            target.chmod(0o755)
            module.validate_apprun(appdir)


    def test_ngx_snippet_must_match_nvidia_bytes(self):
        module = load_packager()
        with tempfile.TemporaryDirectory(prefix='lo-ngx-snippet-') as tmp:
            base = Path(tmp)
            source = base / module.NGX_SNIPPET
            source.write_bytes(b'signed snippet')
            appdir = base / 'AppDir'
            with self.assertRaisesRegex(SystemExit, 'snippet missing'):
                module.validate_ngx_snippet(source, appdir)
            packaged = appdir / module.NGX_DIRECTORY / module.NGX_SNIPPET
            packaged.parent.mkdir(parents=True)
            # An RPATH rewrite can keep the size; only the bytes tell.
            packaged.write_bytes(b'signed snippeT')
            with self.assertRaisesRegex(SystemExit, 'modified the signed NGX snippet'):
                module.validate_ngx_snippet(source, appdir)
            packaged.write_bytes(b'signed snippet')
            # filecmp caches outcomes by size and mtime, and on Linux this
            # same-size rewrite can land within the same timestamp tick.
            filecmp.clear_cache()
            module.validate_ngx_snippet(source, appdir)

    def test_dlss_runtime_bundled_with_license_in_ngx_folder(self):
        module = load_packager()
        with tempfile.TemporaryDirectory(prefix='lo-dlss-appimage-') as tmp:
            base = Path(tmp)
            binaries = base / 'build' / 'LostOdysseyRecomp'
            binaries.mkdir(parents=True)
            (binaries / 'LostOdysseyRecomp').write_bytes(b'mock-runtime')
            (binaries / 'libdxcompiler.so').write_bytes(b'mock-dxc')
            (binaries / 'libnvidia-ngx-dlss.so.310.9.1').write_bytes(b'mock-dlss-so')
            output = base / 'output'

            argv = [
                'package_appimage.py',
                '--build', str(base / 'build'),
                '--output', str(output),
                '--version', 'v0.6.11',
                '--dry-layout',
            ]

            # 1. Missing DLSS license triggers exit when neither candidate path exists
            with patch.object(module, 'ROOT', base / 'fake_root'):
                with patch.object(sys, 'argv', argv):
                    with self.assertRaisesRegex(SystemExit, 'DLSS SDK license is missing'):
                        module.main()

            # 2. Provide mock DLSS SDK license in candidate path under module.ROOT
            fake_root = base / 'fake_root'
            sdk_dir = fake_root / 'out/deps/nvidia-dlss'
            sdk_dir.mkdir(parents=True, exist_ok=True)
            (sdk_dir / 'LICENSE.txt').write_text('mock license', encoding='utf-8')
            gtao_license = fake_root / 'thirdparty/licenses/XeGTAO.txt'
            gtao_license.parent.mkdir(parents=True, exist_ok=True)
            gtao_license.write_text('mock XeGTAO license', encoding='utf-8')
            for relative in ('LICENSE.txt', 'signalsmith-linear/LICENSE.txt'):
                audio_license = fake_root / 'thirdparty/signalsmith-stretch' / relative
                audio_license.parent.mkdir(parents=True, exist_ok=True)
                audio_license.write_text('mock MIT license', encoding='utf-8')
            shutil.copytree(ROOT / 'assets/steam', fake_root / 'assets/steam')

            listing = io.StringIO()
            with patch.object(module, 'ROOT', fake_root):
                with patch.object(sys, 'argv', argv), contextlib.redirect_stdout(listing):
                    # Dry layout creates layout and prints paths without linuxdeploy
                    module.main()
            files = set(listing.getvalue().splitlines())
            self.assertIn('usr/bin/ngx/libnvidia-ngx-dlss.so.310.9.1', files)
            self.assertIn('usr/share/licenses/lost-odyssey-recomp/NVIDIA-DLSS/LICENSE.txt', files)
            self.assertIn('usr/share/licenses/lost-odyssey-recomp/Signalsmith-Stretch.txt', files)
            self.assertIn('usr/share/licenses/lost-odyssey-recomp/Signalsmith-Linear.txt', files)
            self.assertIn('usr/share/licenses/lost-odyssey-recomp/XeGTAO.txt', files)
            # Nothing linuxdeploy rewrites may hold or alias the snippet.
            self.assertEqual([name for name in files
                              if 'ngx-dlss' in name and not name.startswith('usr/bin/ngx/')], [])


if __name__ == '__main__':
    unittest.main(verbosity=2)
