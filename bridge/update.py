"""一键更新：releases manifest + sha256 校验 + touch 烧录流（主会话统一烧录纪律下的自助入口）。
用法: python3 bridge/update.py --manifest <path|url> [--port /dev/cu.usbmodemXXX] [--yes]"""
import argparse
import hashlib
import json
import subprocess
import sys
import tempfile
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

def fetch(src):
    if src.startswith("http://") or src.startswith("https://"):
        with urllib.request.urlopen(src, timeout=30) as r:
            return r.read()
    return Path(src).read_bytes()

def sha256(b):
    return hashlib.sha256(b).hexdigest()

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--manifest", required=True)
    ap.add_argument("--port", default=None)
    ap.add_argument("--yes", action="store_true")
    a = ap.parse_args()
    man = json.loads(fetch(a.manifest))
    print("release:", man.get("version"))
    bins = {}
    for key in ("firmware", "assets", "partitions"):
        ent = man.get(key)
        if not ent:
            continue
        data = fetch(ent["path"] if "path" in ent else ent["url"])
        digest = sha256(data)
        if digest != ent["sha256"]:
            print(f"SHA256 MISMATCH {key}: {digest} != {ent['sha256']}")
            sys.exit(1)
        tmp = Path(tempfile.gettempdir()) / f"qw-update-{key}.bin"
        tmp.write_bytes(data)
        bins[key] = tmp
        print(f"{key}: {len(data)} B sha256 ok -> {tmp}")
    if not bins:
        print("manifest empty"); sys.exit(1)
    if not a.yes:
        ans = input("确认烧录以上产物？(yes/N) ")
        if ans.strip().lower() != "yes":
            print("aborted"); sys.exit(0)
    sys.path.insert(0, str(ROOT / "scripts"))
    from flash import touch_to_bootloader
    port = a.port or touch_to_bootloader()
    esptool = str(Path.home() / ".platformio/packages/tool-esptoolpy/esptool.py")
    base = [sys.executable, esptool, "--chip", "esp32s3", "--port", port, "--before", "no_reset"]
    # 先 assets/partitions（no_reset 保持 bootloader），最后 firmware（hard_reset 收尾）
    if "partitions" in bins:
        subprocess.run(base + ["--after", "no_reset", "write_flash", "0x8000", str(bins["partitions"])], check=True)
    if "assets" in bins:
        subprocess.run(base + ["--after", "no_reset", "write_flash", "0x410000", str(bins["assets"])], check=True)
    if "firmware" in bins:
        subprocess.run(base + ["--after", "hard_reset", "write_flash", "0x10000", str(bins["firmware"])], check=True)
    print("update done; 若 PHY 残留拔插 USB 一次")

if __name__ == "__main__":
    main()
