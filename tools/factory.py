"""Assemble or check the image for an STM32H743II with a 128 KiB boot partition."""
from pathlib import Path
import struct
import subprocess
import sys

PARTITION = 128 * 1024
MAX_APP = 768 * 1024


def assemble(boot, path, key):
    app = path.read_bytes()
    if len(boot) < 8 or len(boot) > PARTITION or not 1032 <= len(app) <= MAX_APP:
        sys.exit('Invalid bootloader or application size')
    magic, _, header = struct.unpack_from('<IIH', app)
    if magic != 0x96f3b83d or header != 1024:
        sys.exit('Invalid MCUboot header')
    for blob, start, offset in [(boot, 0x08000000, 0), (app, 0x08020000, header)]:
        sp, pc = struct.unpack_from('<II', blob, offset)
        if not (0x24000000 < sp <= 0x24080000 and sp % 8 == 0 and pc & 1 and
                start + offset < pc < start + len(blob)):
            sys.exit('Invalid vector table')
    subprocess.run(['imgtool', 'verify', '-k', key, str(path)], check=True)
    image = boot.ljust(PARTITION, b'\xff') + app
    return image + b'\xff' * (-len(image) % 32)


if __name__ == '__main__':
    if sys.argv[1] == '--check':
        path = Path(sys.argv[2])
        image = path.read_bytes()
        if image != assemble(image[:PARTITION], path.with_name('application.signed.bin'), sys.argv[3]):
            sys.exit('Factory image does not match the companion signed application')
        print(f'Checked factory layout and application signature ({len(image)} bytes)')
    else:
        import yaml
        root = Path(__file__).resolve().parents[1] / 'build/secure'
        boot = (root / 'mcuboot/zephyr/zephyr.bin').read_bytes()
        domain = yaml.safe_load((root / 'domains.yaml').read_text())['default']
        path = root / domain / 'zephyr/zephyr.signed.bin'
        image = assemble(boot, path, sys.argv[1])
        (root / 'application.signed.bin').write_bytes(path.read_bytes())
        (root / 'factory.bin').write_bytes(image)
        print(f'MCUboot {len(boot)} bytes, signed application {path.stat().st_size} bytes')
