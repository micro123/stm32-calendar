"""Assemble the first-install image. Only the signed app goes to MCUmgr."""
from pathlib import Path
import struct
import sys
import subprocess
import yaml

root = Path(__file__).resolve().parents[1] / 'build/secure'
boot = (root / 'mcuboot/zephyr/zephyr.bin').read_bytes()
domain = yaml.safe_load((root / 'domains.yaml').read_text())['default']
path = root / domain / 'zephyr/zephyr.signed.bin'
subprocess.run(['imgtool', 'verify', '-k', sys.argv[1], str(path)], check=True)
app = path.read_bytes()
partition = 128 * 1024
magic, _, header = struct.unpack_from('<IIH', app)
if magic != 0x96f3b83d or header != 1024 or len(boot)>partition or len(app)>768*1024:
    sys.exit('Check MCUboot header, slot size and alignment')
for blob, start, offset in [(boot, 0x08000000, 0), (app, 0x08020000, header)]:
    sp, pc = struct.unpack_from('<II', blob, offset)
    if not (0x24000000 < sp <= 0x24080000 and sp%8==0 and pc&1 and
            start+offset < pc < start+len(blob)):
        sys.exit('Invalid vector table')
(root / 'application.signed.bin').write_bytes(app)
image = boot.ljust(partition, b'\xff') + app
(root / 'factory.bin').write_bytes(image + b'\xff'*(-len(image)%32))
print(f'MCUboot {len(boot)} bytes, signed application {len(app)} bytes')
