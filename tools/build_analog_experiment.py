#!/usr/bin/env python3
"""Build the pinned 0.5.1 experimental analog DSP extension; never flash or publish.

Only the official, exact GP-5 Frost 0.5.1 image and a separately built
controller stage from this checkout are accepted. Normal release packaging
is untouched; the DROP source correction is also applied to the pinned
experimental DSP without moving any existing code. This is intentionally not a general linker
patcher: any change to the verified original or extension bytes fails closed.
"""
import argparse
import hashlib
import importlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "firmware/dsp/analog_experiment"
BASE_SHA = "e296802fe3f467e5b3243c0525c5b0d35c5ebbd4bf6ec2086bc0dc4e0fd186cb"
EXT_SHA = "c59a3193a3bf96debb80769b43081953cfe2b55323ef7aa9e6d57b432dd31f24"
DSP_SHA = "3eb91ebea7804bbdcf7cd6ea1235b7092cc2f6c9b5ccc5cae8f72a07dd6aad8b"
DATA_SHA = "86b66780ebcc19f6426e40e37e060c2c9278748596640c3c7d1343029582ec38"
DROP_DATA_SHA = "3bdb61bba53766052e3fce80f55e6ebadea6c0730136418d9de67aade4bffb5f"
# Official 0.5.1 DROP long-correlation margin, the single VLDR at 0x226c4.
# Hardware-tested GEAR+DROP image changes this 0.1f literal to 0.0f.
DROP_MARGIN_OFFSET = 0xE864
DROP_INPUTS = {
    "effects/common/pitch_shift_impl.h": "021d43debf46e969fd6a609201cddf0a5133f7dab5ec380804554604babde4c9",
    "effects/drop_tune/drop_tune.c": "27f8d314a2a3717e1f281eb42eeaadbc9df93da13ade8c8a020f21e01707f4f0",
}
PLATFORM = "ce8417c80e78832c6744a0f606b6049303238699"
MEDIA = "dd399a2a94a2e0dadcd2a0a6188e74aa1a05b9db"
EXT_ADDRESS = 0x51A5C
XFLASH_BASE = 0x14000
DSP_BASE = 0x4000
HOOKS = (
    (0x9598, "frost_ana_render", "fbf770fd"),
    (0x8DCE, "frost_ana_flash_control", "fdf7fbff"),
    (0x8E22, "frost_ana_spi_quiet", "fdf777ff"),
    (0xA910, "frost_ana_dispatch", "fdf7fcf9"),
)
CONTROLLER = ("slot_editor.h", "global_settings.h", "midi_control.h", "gear_art.h")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def require_legacy_eq_header(header):
    require(b"FROST_GLOBAL_EQ_VERSION" not in header,
            "The pinned 0.5.1 analog DSP cannot be paired with the newer EQ controller; use the original reviewed experiment revision")


def sha(data):
    return hashlib.sha256(data).hexdigest()


def thumb_bl(pc, target):
    """Thumb-2 BL immediate, with checked even displacement and range."""
    delta = target - (pc + 4)
    require(delta % 2 == 0 and -0x1000000 <= delta < 0x1000000,
            "Thumb branch target outside the supported range")
    u = delta & 0x1FFFFFF
    sign, i1, i2 = (u >> 24) & 1, (u >> 23) & 1, (u >> 22) & 1
    j1, j2 = 1 ^ (i1 ^ sign), 1 ^ (i2 ^ sign)
    return struct.pack("<HH", 0xF000 | (sign << 10) | ((u >> 12) & 0x3FF),
                       0xD000 | (j1 << 13) | (j2 << 11) | ((u >> 1) & 0x7FF))


def patch_dsp(dsp, data, extension, symbols):
    """Produce the byte-identical, already hardware-tried DSP sections."""
    require(len(dsp) == 49992 and len(data) == 348200,
            "Unexpected baseline section sizes")
    require(sha(extension) == EXT_SHA and len(extension) == 1492,
            "Extension machine code differs from the qualified experiment")
    a, b = bytearray(dsp), bytearray(data)
    for addr, name, previous in HOOKS:
        offset = addr - DSP_BASE
        require(a[offset:offset + 4] == bytes.fromhex(previous),
                f"Unexpected original instruction at {addr:#x}")
        target = symbols.get(name)
        require(target is not None and EXT_ADDRESS <= target < EXT_ADDRESS + len(extension),
                f"Extension symbol outside validated section: {name}")
        a[offset:offset + 4] = thumb_bl(addr, target)
    offset = EXT_ADDRESS - XFLASH_BASE
    require(b[offset:offset + len(extension)] == b"\xff" * len(extension),
            "Extension must fit in the original erased XFLASH tail")
    b[offset:offset + len(extension)] = extension
    require(sha(a) == DSP_SHA and sha(b) == DATA_SHA,
            "Patched DSP differs from the exact hardware-tried experiment")
    return bytes(a), patch_drop_margin(bytes(b))


def patch_drop_margin(data):
    """Apply the source-level DROP fix without relocating the pinned DSP.

    Only the exact already-tried analog DSP-data is accepted. The NDS32 app,
    resident DSP, every other overlay and the analog extension are unchanged.
    """
    require(sha(data) == DATA_SHA, "Unknown analog DSP-data image")
    offset = DROP_MARGIN_OFFSET
    require(data[offset:offset + 4] == bytes.fromhex("cdcccc3d"),
            "Unexpected original DROP long-correlation margin")
    patched = data[:offset] + bytes(4) + data[offset + 4:]
    require(sha(patched) == DROP_DATA_SHA, "DROP patch differs from tested DSP-data")
    return patched


def compile_extension(stage, arm_bin, directory, linker=None):
    def tool(name):
        path = arm_bin / ("arm-none-eabi-" + name)
        require(path.is_file(), f"Pinned tool missing: {path.name}")
        return str(path)
    elf = directory / "analog-extension.elf"
    raw = directory / "analog-extension.bin"
    subprocess.run([tool("gcc"), "-mcpu=cortex-m4", "-mthumb", "-mfloat-abi=hard",
                    "-mfpu=fpv4-sp-d16", "-O2", "-ffreestanding", "-fno-math-errno",
                    "-nostdlib", "-nostartfiles", "-ffunction-sections", "-fdata-sections",
                    "-I" + str(stage / "platform/dsp"),
                    "-I" + str(stage / "firmwares/frost/dsp"), "-I" + str(SOURCE),
                    "-Wl,-T," + str(linker or SOURCE / "ext.ld"), "-Wl,--gc-sections",
                    str(SOURCE / "extension.c"), "-o", str(elf)], check=True)
    subprocess.run([tool("objcopy"), "-O", "binary", "--only-section=.frost_ana_extra",
                    str(elf), str(raw)], check=True)
    symbols = {}
    for line in subprocess.check_output([tool("nm"), "--defined-only", str(elf)], text=True).splitlines():
        fields = line.split()
        if len(fields) == 3:
            symbols[fields[2]] = int(fields[0], 16)
    return raw.read_bytes(), symbols, elf


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stage", type=Path, required=True, help="built external Frost controller/DSP stage")
    parser.add_argument("--baseline", type=Path, required=True, help="official Frost GP-5 0.5.1 image")
    parser.add_argument("--arm-bin", type=Path, required=True, help="pinned Arm GNU toolchain bin directory")
    parser.add_argument("--out", type=Path, required=True, help="new experimental .bin, never an official release file")
    parser.add_argument("--audit-dir", type=Path, help="optional new directory for the linked extension ELF")
    args = parser.parse_args()
    stage, out = args.stage.resolve(), args.out.resolve()
    require("EXPERIMENTAL" in out.name.upper() and out.suffix == ".bin" and not out.exists(),
            "Choose a new explicitly EXPERIMENTAL .bin output")
    require(not args.audit_dir or not args.audit_dir.exists(), "Audit directory must be new")
    baseline = args.baseline.read_bytes()
    require(sha(baseline) == BASE_SHA, "Only official Frost 0.5.1 is supported")
    info = json.loads((stage / "frost-input.json").read_text())
    require(info.get("platform_commit") == PLATFORM and info.get("media", {}).get("commit") == MEDIA
            and info.get("release_version") == "0.5.1" and info.get("ir_link"),
            "Stage platform/media/version differ from the tested build")
    for name in CONTROLLER:
        source = ROOT / "firmware/controller" / name
        staged = stage / "firmwares/frost/nds32" / name
        require(source.read_bytes() == staged.read_bytes() and
                info["inputs"].get("firmware/controller/" + name) == sha(source.read_bytes()),
                f"Stage controller source mismatch: {name}")
    for name, expected in DROP_INPUTS.items():
        source = ROOT / name
        staged = stage / "firmwares/frost/dsp" / name
        require(sha(source.read_bytes()) == expected and
                staged.read_bytes() == source.read_bytes() and
                info["inputs"].get(name) == expected,
                f"Stage or source DROP implementation differs from tested correction: {name}")
    # This pinned binary understands only global EQ v1 and the earlier effect
    # catalog. A new EQ controller is not a compatible companion image.
    require_legacy_eq_header((stage / "firmwares/frost/nds32/firmware/protocol/global_wire.h").read_bytes())
    protocol = ROOT / "firmware/protocol/analog_wire.h"
    require(protocol.read_bytes() == (stage / "firmwares/frost/nds32/firmware/protocol/analog_wire.h").read_bytes()
            and info["inputs"].get("firmware/protocol/analog_wire.h") == sha(protocol.read_bytes()),
            "Stage analog protocol mismatch")
    # The stage's pinned OpenGP5 packer enforces the image format, section
    # order, address map, boot headers and CRCs. No device API is invoked.
    sys.path.insert(0, str(stage / "tools"))
    gp5tool = importlib.import_module("gp5tool")
    sections = dict(gp5tool.load_sections(baseline))
    require(set(sections) == {0x62, 0x63, 0x67}, "Unexpected baseline section set")
    app = (stage / "platform/nds32/out/app_0x62.bin").read_bytes()
    require(not gp5tool.check_app(app), "Controller image failed loader checks")
    with tempfile.TemporaryDirectory(prefix="frost-analog-") as work:
        extension, symbols, elf = compile_extension(stage, args.arm_bin.resolve(), Path(work))
        dsp, data = patch_dsp(sections[0x63], sections[0x67], extension, symbols)
        image = gp5tool.make_image({0x62: app, 0x63: dsp, 0x67: data})
        require(dict(gp5tool.load_sections(image)) == {0x62: app, 0x63: dsp, 0x67: data},
                "Image round-trip mismatch")
        if args.audit_dir:
            args.audit_dir.mkdir(parents=True)
            (args.audit_dir / "extension.elf").write_bytes(elf.read_bytes())
        out.write_bytes(image)
    print(json.dumps({"image": str(out), "sha256": sha(image),
                      "controller_sha256": sha(app), "dsp_sha256": sha(dsp),
                      "dsp_data_sha256": sha(data), "experimental": True}, indent=2))


if __name__ == "__main__":
    main()
