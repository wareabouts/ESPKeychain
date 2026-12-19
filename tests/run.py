"""Run native C++17 checks. --preview also records animated OLED previews."""
from pathlib import Path
from struct import pack
import os
import subprocess
import sys
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
SKETCH = ROOT / 'firmware' / 'ESPKeychain'
TESTS = ROOT / 'tests'


def png_chunk(kind, payload):
    return pack('>I', len(payload)) + kind + payload + pack('>I', zlib.crc32(kind + payload))


def make_preview(frames, filename, interval):
    # The simulator emits actual OLED page buffers at fixed intervals.
    # Apply the physical 3 mm opening to actual OLED frames at 2x scale.
    size = 128 * 16
    frames = bytearray(frames)
    for y in range(15):
        for x in range(15):
            if (15-x)**2 + (15-y)**2 <= 15**2:
                continue
            for row in (y, 127-y):
                for col in (x, 127-x):
                    for offset in range(col + row//8*128, len(frames), size):
                        frames[offset] &= ~(1 << (row % 8))
    assert frames and len(frames) % size == 0
    image = bytearray(b'\x89PNG\r\n\x1a\n')
    image += png_chunk(b'IHDR', pack('>IIBBBBB', 256, 256, 1, 3, 0, 0, 0))
    image += png_chunk(b'PLTE', bytes.fromhex('0a1e23 e3fff8'))
    image += png_chunk(b'acTL', pack('>II', len(frames) // size, 0))
    for i in range(0, len(frames), size):
        seq = max(0, 2 * (i // size) - 1)
        image += png_chunk(b'fcTL', pack('>IIIIIHHBB', seq, 256, 256, 0, 0, interval, 1000, 0, 0))
        raw = bytearray()
        for y in range(128):
            start = i + (y // 8) * 128
            row = bytearray([0])
            for j in range(start, start + 128, 4):
                value = 0
                for pixels in frames[j:j+4]:
                    value = value * 4 + (3 if pixels & (1 << (y % 8)) else 0)
                row.append(value)
            raw.extend(row * 2)
        data = zlib.compress(raw)
        image += png_chunk(b'fdAT', pack('>I', seq + 1) + data) if i else png_chunk(b'IDAT', data)
    image += png_chunk(b'IEND', b'')
    (SKETCH.parent / filename).write_bytes(image)


with tempfile.TemporaryDirectory() as tmp:
    cases = ['runtime', 'sand', 'labyrinth', 'console', 'sound', 'ink', 'hotspot', 'keyboard', 'launcher', 'jelly', 'arcade', 'race_particles', 'race_physics', 'racing', 'drive_audio', 'scores', 'swarm', 'dogfight', 'gino', 'screen', 'trial_boot', 'ota', 'saved', 'fonts']
    for name in cases:
        exe = Path(tmp) / name
        sources = [TESTS / (name + '.cpp')]
        if name == 'runtime':
            sources += [SKETCH / source for source in ('Keychain.cpp', 'Devices.cpp', 'Hotspot.cpp', 'ESPKeychain.ino')]
        if name == 'hotspot':
            sources.append(SKETCH / 'Hotspot.cpp')
        compiler = [os.environ.get('CXX', 'c++'), '-std=c++17', '-O2', '-Wall', '-Wextra',
                    '-Werror', '-I', TESTS, '-I', SKETCH, '-x', 'c++']
        if '--check-legacy' in sys.argv and name in ('runtime', 'console', 'trial_boot', 'ota'):
            # Exercise the original, active-low D1 wiring alongside the current
            # active-high switch. Check both legacy ADC options in isolation.
            variants = [['-DKEYCHAIN_LEGACY_WIRING=1']]
            if name == 'ota':
                variants.append(['-DKEYCHAIN_BATTERY_DIVIDER=0'])
            if name in ('console','ota'):
                variants.append(['-DKEYCHAIN_LEGACY_WIRING=1', '-DKEYCHAIN_BATTERY_DIVIDER=1'])
            for flags in variants:
                subprocess.run([*compiler, *flags, *sources, '-o', exe], check=True)
                subprocess.run([exe], check=True)
        subprocess.run([*compiler, *sources, '-o', exe], check=True)
        if name == 'launcher':
            subprocess.run([exe, '--check'], check=True)
            if '--preview' in sys.argv[1:]:
                make_preview(subprocess.check_output([exe]), 'Games.png', 1050)
                make_preview(subprocess.check_output([exe, '--keyboard']), 'Keyboard-preview.png', 1050)
                make_preview(subprocess.check_output([exe, '--sound']), 'Sound-controls.png', 1050)
                make_preview(subprocess.check_output([exe, '--update']), 'Update-preview.png', 1250)
                make_preview(subprocess.check_output([exe, '--font']), 'Font-preview.png', 1250)
                frames = subprocess.check_output([exe, '--battery'])
                assert len(frames) == 3 * 2048
                for i, state in enumerate(('Low', 'Pause', 'Resume')):
                    make_preview(frames[i*2048:(i+1)*2048], f'Battery-{state}.png', 0)
            continue
        subprocess.run([exe], check=True)
        if name == 'saved' and '--preview' in sys.argv[1:]:
            make_preview(subprocess.check_output([exe, '--frames']), 'Saved-preview.png', 1250)
        if name == 'sand' and '--preview' in sys.argv[1:]:
            make_preview(subprocess.check_output([exe, '--frames']), 'Sand-preview.png', 48)
            make_preview(subprocess.check_output([exe, '--panel']), 'Flow-controls.png', 1250)
            make_preview(subprocess.check_output([exe, '--corners']), 'Sand-corners.png', 24)
        if name == 'labyrinth' and '--preview' in sys.argv[1:]:
            make_preview(subprocess.check_output([exe, '--frames']), 'Labyrinth-preview.png', 32)
            make_preview(subprocess.check_output([exe, '--boards']), 'Labyrinth-boards.png', 1700)

        if '--preview' in sys.argv[1:]:
            if name == 'arcade':
                make_preview(subprocess.check_output([exe, '--hunter']), 'Hunter-preview.png', 40)
                make_preview(subprocess.check_output([exe, '--orbit']), 'Orbit-preview.png', 40)
            if name == 'racing':
                make_preview(subprocess.check_output([exe, '--frames']), 'Racing-preview.png', 40)
            if name in ('dogfight', 'gino', 'screen'):
                make_preview(subprocess.check_output([exe, '--frames']), name.title()+'-preview.png', 60 if name=='screen' else 40)
            if name == 'swarm':
                make_preview(subprocess.check_output([exe, '--frames']), 'Swarm-preview.png', 40)
            if name == 'jelly':
                make_preview(subprocess.check_output([exe, '--frames']), 'Jelly-preview.png', 32)
            if name == 'scores':
                make_preview(subprocess.check_output([exe, '--frames']), 'Scores-preview.png', 115)
            if name == 'ink':
                make_preview(subprocess.check_output([exe, '--frames']), 'Ink-preview.png', 42)
