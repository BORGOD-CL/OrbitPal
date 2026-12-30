"""App-only upgrade for an already provisioned OrbitPal. No write by default."""
import argparse
import hashlib
import time
from pathlib import Path

import esptool
import serial
from serial.tools.list_ports import comports


def require(ok, message):
    if not ok:
        raise SystemExit(message)


def devices():
    return [(p, p.serial_number.replace(':', '').upper()) for p in comports()
            if p.vid == 0x303a and p.serial_number]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--write', metavar='DEVICE_ID')
    args = parser.parse_args()
    root = Path(__file__).resolve().parent
    data = {}
    for line in (root/'SHA256SUMS').read_text().splitlines():
        digest, name = line.split(maxsplit=1)
        require(Path(name).name == name, 'Unexpected manifest path')
        data[name] = (root/name).read_bytes()
        require(hashlib.sha256(data[name]).hexdigest() == digest, 'Bad checksum '+name)
    image, table = data['firmware.bin'], data['partitions.bin']
    require(len(table) == 3072 and 32 < len(image) <= 0x400000 and image[0] == 233
            and image[12:14] == bytes([9, 0]), 'Invalid S3 package')
    ports = devices()
    print('Verified package', data['PROFILE'].decode().strip())
    for p, uid in ports:
        print(p.device, uid)
    if not args.write:
        return
    require(len(ports) == 1 and ports[0][1] == args.write, 'Connect only the selected board')
    port = ports[0][0]
    if 'JTAG' not in port.description:
        with serial.Serial(port.device, 1200, timeout=.2, exclusive=True):
            time.sleep(.1)
    for _ in range(120):
        rom = next((p for p, uid in devices() if uid == args.write and 'JTAG' in p.description), None)
        if rom:
            break
        time.sleep(.1)
    require(rom, 'Bootloader unavailable')
    esp = esptool.detect_chip(rom.device, connect_mode='no-reset', connect_attempts=4)
    try:
        require(esp.CHIP_NAME == 'ESP32-S3' and bytes(esp.read_mac()).hex().upper() == args.write,
                'Wrong chip or identity')
        esptool.attach_flash(esp)

        def verify(offset, payload):
            require(esp.flash_md5sum(offset, len(payload)).lower() == hashlib.md5(payload).hexdigest(),
                    'Flash mismatch at '+hex(offset))

        verify(0x8000, table)
        esptool.write_flash(esp, [(0x10000, image)], compress=True, flash_size='32MB')
        verify(0x10000, image)
        verify(0x8000, table)
        print('Application and partition table verified')
    finally:
        try:
            esptool.reset_chip(esp, 'hard-reset')
        finally:
            esp._port.close()


if __name__ == '__main__':
    main()
