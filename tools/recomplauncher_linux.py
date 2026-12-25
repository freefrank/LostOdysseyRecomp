"""Build the Linux launcher profile from the shared graphics settings."""
import io
import json
from pathlib import Path
import tarfile

ROOT = Path(__file__).resolve().parents[1]


def profile():
    result = json.loads((ROOT / 'recomplauncher.json').read_text(encoding='utf-8'))
    # Given RECOMPLAUNCHER_DATA, the game keeps settings, saves, mods and
    # caches there, never beside usr/bin/LostOdysseyRecomp.
    result['start'] = {
        'program': ['LostOdysseyRecomp.AppImage'],
        'env': {'LO_LOG_DIR': '{data}/logs', 'LO_NO_UPDATE': '1'},
        'opens': 'game',
    }
    result['prepare']['program'] = ['LostOdysseyRecomp.AppImage']
    result['config'][0]['file'] = [{'path': '{data}/settings.ini'}]
    # Same single entry, changed in place: earlier backups restore into it.
    result['saves'] = ['{data}/save']
    result['folders'] = {
        'saves': [{'path': '{data}/save'}],
        'mods': [{'path': '{data}/mods'}],
        'logs': [{'path': '{data}/logs'}],
        # The build folder: with keeps_copy, the setup step rebuilds from what it kept there.
        'game': [{'path': '{install}/game'}],
    }
    # Linux releases have Vulkan DLSS/FSR SR, but no XeSS, neural rendering
    # or frame generation. Keep shared row IDs and persisted values in sync.
    excluded = {'backend', 'xess_quality', 'frame_generation', 'frame_generation_multiplier'}
    result['settings'] = [row for row in result['settings']
                          if row['id'] not in excluded and not row['id'].startswith('dlss_n')]
    aa = next(row for row in result['settings'] if row['id'] == 'antialiasing')
    aa['choices'] = [choice for choice in aa['choices'] if choice['set'].get('upscaler') != '4']
    aa['help'] = 'Temporal upscaling replaces ordinary anti-aliasing where supported. DLSS needs a compatible NVIDIA RTX GPU. Unsupported requests fall back to ordinary anti-aliasing.'
    result['looks']['reason'] = 'The game uses Vulkan and has its own anti-aliasing, upscaling and HDR settings.'
    return result


def profile_bytes():
    return (json.dumps(profile(), ensure_ascii=False, indent=2) + '\n').encode('utf-8')


def package(image, destination):
    """The same profile beside the AppImage, for launchers that read a loose file."""
    with tarfile.open(destination, 'w:gz') as archive:
        entry = archive.gettarinfo(image, arcname='LostOdysseyRecomp.AppImage')
        entry.mode = 0o755
        with image.open('rb') as source:
            archive.addfile(entry, source)
        data = profile_bytes()
        entry = tarfile.TarInfo('recomplauncher.json')
        entry.mode, entry.size = 0o644, len(data)
        archive.addfile(entry, io.BytesIO(data))
