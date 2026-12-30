"""App-only upgrade for an already provisioned OrbitPal. No write by default."""
import argparse
import errno
try:
    from termios import error as TerminalError
except ImportError:
    TerminalError = OSError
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


def connect(uid):
    # Retry enumeration only. Never retry an erase or write automatically.
    for attempt in range(2):
        for _ in range(120):
            rom = next((p for p, code in devices() if code == uid and 'JTAG' in p.description), None)
            if rom:
                break
            time.sleep(.1)
        require(rom, 'Bootloader unavailable')
        time.sleep(.8)
        try:
            return esptool.detect_chip(rom.device, connect_mode='no-reset', connect_attempts=4)
        except (OSError, esptool.FatalError) as err:
            if attempt:
                raise SystemExit('Bootloader handshake failed before writing. Reset and retry.') from err
            print('Retrying bootloader handshake before write…')
            time.sleep(1)


def wait_for_app(uid):
    for i in range(60):
        port = next((p for p, code in devices() if code == uid), None)
        if port and 'JTAG' not in port.description:
            print('Application USB port available. Confirm the profile on screen.')
            return
        if port and i in (4, 20, 40):
            try:
                with serial.Serial(port.device, 115200, timeout=.15, exclusive=True) as link:
                    link.dtr = False
                    link.rts = False
                    time.sleep(.2)
            except OSError:
                pass
        time.sleep(.5)
    raise SystemExit('Flash verified, USB application port missing. Reset the board before retrying the bridge.')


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
    require(hashlib.sha256(table).hexdigest() ==
            '23529aa66afff6875547ef565214e23727a97e92e3306be8354910ce42c7df81',
            'Unsupported partition layout')
    profile = data['PROFILE'].decode().split()[0]
    marker = {'Codex': b'CodexWatch-', 'Qoder-Desktop': b'QoderWatch-'}.get(profile)
    require(marker and marker in image, 'Package profile mismatch')
    ports = devices()
    print('Verified package', data['PROFILE'].decode().strip())
    for p, uid in ports:
        print(p.device, uid)
    if not args.write:
        return
    require(len(ports) == 1 and ports[0][1] == args.write, 'Connect only the selected board')
    port = ports[0][0]
    if 'JTAG' not in port.description:
        try:
            with serial.Serial(port.device, 1200, timeout=.2, exclusive=True):
                time.sleep(.1)
        except (OSError, TerminalError) as err:
            # macOS can remove the CDC node during tcsetattr. Re-check
            # bootloader identity below before permitting any flash operation.
            if not err.args or err.args[0] != errno.ENXIO:
                raise
            print("USB reset during 1200bps touch; check bootloader identity")
    esp = connect(args.write)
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
    wait_for_app(args.write)


if __name__ == '__main__':
    main()
