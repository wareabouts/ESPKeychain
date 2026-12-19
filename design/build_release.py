"""Build the square OLED release with the switched divider and D7 piezo with the installed, pinned Mac toolchain."""
from pathlib import Path
import argparse
import json
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SKETCH = ROOT / "firmware/ESPKeychain"
CLI = "/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli"
FQBN = "esp32:esp32:XIAO_ESP32C6:CDCOnBoot=cdc"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="Fresh local build directory outside the checkout")
    parser.add_argument("--config-file", type=Path, help="Optional Arduino CLI config")
    args = parser.parse_args()
    dest = args.output.resolve()
    if ROOT in dest.parents or dest.exists() or " " in str(dest):
        parser.error("Choose a new build directory outside the checkout, with no spaces")
    if not (SKETCH / "UpdateKey.h").exists():
        parser.error("Missing public key. Restore UpdateKey.h before building.")
    if not (SKETCH / "partitions.csv").exists():
        parser.error("Restore the paired-slot partitions.csv before building.")
    dest.mkdir(mode=0o700)
    # Compile from a clean path so SDK assertions never include the checkout path.
    src = dest / SKETCH.name
    shutil.copytree(SKETCH, src)
    config = ["--config-file", args.config_file] if args.config_file else []
    flags = " ".join(f"-ffile-prefix-map={path}=/build" for path in
                     (Path.home(), "/" + str(Path.home()), dest, Path(tempfile.gettempdir())))
    profile = "switched"
    out = dest / profile
    defines = "-DKEYCHAIN_LEGACY_WIRING=0 -DKEYCHAIN_BATTERY_DIVIDER=1"
    subprocess.run([CLI, "compile", *config, "--fqbn", FQBN, "--build-path", out,
                    "--build-property", "upload.maximum_size=1966080",
                    "--build-property", "compiler.c.extra_flags="+flags,
                    "--build-property", "compiler.cpp.extra_flags="+flags+" "+defines, src], check=True)
    opts = json.loads((out / "build.options.json").read_text())
    if opts["fqbn"] != FQBN or defines not in opts["customBuildProperties"]:
        raise SystemExit("Check the board and switch profile before signing.")
    if (out / "partitions.csv").read_bytes() != (SKETCH / "partitions.csv").read_bytes():
        raise SystemExit("The compiled partition table differs from the sketch.")
    symbols = (out / "ESPKeychain.ino.map").read_text().splitlines()
    if not any(s.startswith("verifyRollbackLater ") and "Keychain.cpp.o" in s for s in symbols):
        raise SystemExit("Boot confirmation override missing. Check the core version.")
    image = (out / "ESPKeychain.ino.bin").read_bytes()
    if len(image) > 0x1e0000 or any(path in image for path in
                                   (b"/Users/", b"/private/tmp/", b"/home/")):
        raise SystemExit("Image too large or contains local paths. Check the release flags.")
    print(f"{profile} · {len(image):,} bytes · {0x1e0000-len(image):,} free")


if __name__ == "__main__":
    main()
