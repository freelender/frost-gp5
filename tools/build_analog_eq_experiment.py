#!/usr/bin/env python3
"""Exact-profile, layout-preserving EQ-v3 analog route experiment.

This is NOT the normal source linker path. Keep the strict source-layout gate
intact. Compile the previously exercised detached extension into an erased
XFLASH tail of one independently built and pinned native 0.5.1 EQ image.
Every original byte except four reviewed runtime call instructions must remain
unchanged. Mandatory offline execution checks precede any experimental output.
No device access, release bundle, or hardware qualification is implied.
"""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from audit_gp5_layout import Elf
from build_analog_experiment import compile_extension, require, sha, thumb_bl

ROOT = Path(__file__).resolve().parents[1]
STAGE_INFO_SHA = "43859ac24b58233a1c2d3ffa2249f74578f364ab490a46bc77634d4b64ced649"
BASE_IMAGE_SHA = "88255cf69c7a3f78e2804d81fbc3278e3fd2102be0bde812fb1bedd2baf00aac"
BASE_ELF_SHA = "f4ce56f8c1b11975256ada84dee01931695c3f226a2412a1a2b32b374c8e05ab"
EXPERIMENTAL_IMAGE_SHA = "6df38ea1c6a6cea0c828df2e4f21052cb7d15caae13e88cb4782ff9964e4f311"
PACKER_SHA = "627ada584ad7a2875b00b77e5780395d159d26a2b2b9da50a8a324899879a7b4"
BASE_SECTIONS = {
    0x62: (289728, "9a39a5ce1e4dabbffbe87cb4460c7e15bf0648e8ce1df4f8e87d2277a90ee2ee"),
    0x63: (49992, "97457e6d38b3e952a1c7c88699e567dbf6509ee81e2f56ba7bec92fd3840a860"),
    0x67: (348200, "36807411cc516b7e9be9864522dca4672262e755264f2a14f1e879b778c19c46"),
}
PATCHED_SECTIONS = {
    0x62: BASE_SECTIONS[0x62],
    0x63: (49992, "3025310970cc09b8fc7983a8e0263632b47e9c296237023d701f6ee0e9debe66"),
    0x67: (348200, "66ceba6596bb867095e1f6d5efd7d46bdc01553bc363fa37c3679784082f1f8e"),
}
EXT_ADDRESS = 0x5301C
EXT_SHA = "93ccb5e2f7301f95d2db341f27eee6f7417cf35e2dc3a4cf61e85d1d70c94032"
EXT_SIZE = 1492
DSP_BASE, DATA_BASE = 0x4000, 0x14000
# (call site, enclosing runtime function, original target, extension target).
# The four original calls and the untouched boot/rehearsal functions were
# examined in the exact baseline's disassembly. No pattern scanning/rebase.
HOOKS = (
    (0x9538, "audio_poll.isra.0", 0x5088, "frost_ana_render", 0x53020),
    (0x8D5A, "fw_command.constprop.0", 0x6D54, "frost_ana_flash_control", 0x53468),
    (0x8DAE, "fw_command.constprop.0", 0x6CA0, "frost_ana_spi_quiet", 0x53428),
    (0xA8B0, "resp_main", 0x7C98, "frost_ana_dispatch", 0x534AC),
)
LINK_CONSTANTS = {
    "frost_chain": 0x10018274, "frost_tuner": 0x20005044,
    "line_output": 0x20001938, "frost_global_mode": 0x20001930,
    "frost_nam_free": 0x10018E84, "fw_output_block": 0x5089,
    "frost_nam_spi_quiet": 0x6CA1, "frost_irl_flash_control": 0x6D55,
    "original_fw_command": 0x7C99, "original_send_frame": 0x20000E01,
}
LINK_SYMBOLS = {
    "original_fw_command": "fw_command.constprop.0",
    "original_send_frame": "send_frame",
}
PROTECTED = ("reset_handler", "fw_init", "fw_prepare", "gain_sample",
             "frost_chain_process_guarded", "fw_process")


def canonical_digest(info):
    return sha(json.dumps(info, sort_keys=True, separators=(",", ":")).encode())


def verify_stage(stage):
    info = json.loads((stage / "frost-input.json").read_text())
    require(canonical_digest(info) == STAGE_INFO_SHA, "Unknown normal EQ stage/profile")
    require(not info.get("analog_source_experimental"), "Source analog stages are not valid baselines")
    # The native builder creates a pinned source copy (including external NAM
    # and cabinet sources); all inputs must still agree with its manifest.
    source = stage.parent / "source"
    for key, digest in info["inputs"].items():
        require(sha((source / key).read_bytes()) == digest, "Staged source mismatch: " + key)
        if not key.startswith("firmware/native_link/"):
            require(sha((ROOT / key).read_bytes()) == digest, "Checkout source mismatch: " + key)
    checked = {key for key in info["inputs"] if not key.startswith("firmware/native_link/")}
    current = {p.relative_to(ROOT).as_posix()
               for folder in ("engine", "effects", "firmware", "assets/branding", "tests/fixtures")
               for p in (ROOT / folder).rglob("*") if p.is_file()
               and not p.relative_to(ROOT).as_posix().startswith("firmware/native_link/")
               and "__pycache__" not in p.parts}
    require(current == checked, "Checkout source inventory differs from the pinned profile")
    for key, digest in info["staging_tools"].items():
        require(sha((source / "tools" / key).read_bytes()) == digest
                and sha((ROOT / "tools" / key).read_bytes()) == digest,
                "Staging tool mismatch: " + key)
    elf = stage / "build/audit/dsp.elf"
    require(sha(elf.read_bytes()) == BASE_ELF_SHA, "Unknown baseline DSP ELF")
    image = stage / "build/GP5_Frost_line_test.bin"
    require(sha(image.read_bytes()) == BASE_IMAGE_SHA, "Unknown baseline container")
    require(sha((stage / "tools/gp5tool.py").read_bytes()) == PACKER_SHA, "Unknown image packer")
    return elf, image


def verify_sections(sections, specification):
    require(set(sections) == set(specification), "Unexpected firmware sections")
    for k, (length, digest) in specification.items():
        require(len(sections[k]) == length and sha(sections[k]) == digest,
                f"Unknown firmware section {k:#x}")


def linker_script(path, baseline):
    by_name = {s["name"]: s for s in baseline.symbols}
    for alias, address in LINK_CONSTANTS.items():
        target = by_name[LINK_SYMBOLS.get(alias, alias)]
        expected = address & ~1 if target["kind"] == 2 else address
        require(target["address"] == expected, "Linked ABI address mismatch: " + alias)
    require(by_name["frost_nam_free"]["size"] >= 24, "Reserved route state does not fit")
    # The fixed section is appended to existing XFLASH, not linked into the
    # native image. Its assembler-visible entry points are pinned below.
    script = (
        "ENTRY(frost_ana_render)\nSECTIONS {\n"
        f" .frost_ana_extra {EXT_ADDRESS:#x} : {{ KEEP(*(.frost_ana_extra)) *(.text*) *(.rodata*) }}\n"
        " /DISCARD/ : { *(.ARM.exidx*) *(.comment) *(.ARM.attributes) }\n}\n"
        f"ASSERT(SIZEOF(.frost_ana_extra) == {EXT_SIZE}, \"Unexpected extension size\");\n"
    )
    script += "".join(f"{name} = {address:#x};\n" for name, address in LINK_CONSTANTS.items())
    path.write_text(script)


def physical_address(elf, addr, size):
    header = struct.unpack_from("<16sHHIIIIIHHHHHH", elf.data)
    for i in range(header[10]):
        typ, _, vaddr, paddr, filesz, _, _, _ = struct.unpack_from(
            "<8I", elf.data, header[5] + i * header[9])
        if typ == 1 and vaddr <= addr and addr + size <= vaddr + filesz:
            return paddr + addr - vaddr
    raise ValueError(f"Unmapped executable address {addr:#x}")


def mapped_bytes(sections, address, size):
    for key, start in ((0x63, DSP_BASE), (0x67, DATA_BASE)):
        data = sections[key]
        if start <= address and address + size <= start + len(data):
            return data[address - start:address - start + size]
    raise ValueError("Executable address outside the packed DSP sections")


def verify_delta(original, candidate, extension):
    """Fail closed on unrelated edits, even inside unused padding."""
    require(len(original) == len(candidate), "Firmware section size changed")
    expected = bytearray(original)
    end = 0
    for offset, payload in sorted(extension):
        require(0 <= offset <= len(expected) - len(payload), "Patch outside section")
        require(offset >= end and payload, "Overlapping or empty patch")
        end = offset + len(payload)
        expected[offset:offset + len(payload)] = payload
    require(bytes(expected) == candidate, "Unexpected modification outside exact patch sites")


def patch_sections(sections, baseline, extension, extension_elf):
    verify_sections(sections, BASE_SECTIONS)
    require(len(extension) == EXT_SIZE and sha(extension) == EXT_SHA,
            "Compiled extension differs from pinned EQ profile")
    raw = [s for s in extension_elf.sections if s[3] == EXT_ADDRESS]
    require(len(raw) == 1 and extension_elf.section_data(raw[0]) == extension,
            "Extension ELF and bytes differ")
    functions = {s["name"]: s for s in baseline.functions}
    extra = {s["name"]: s for s in extension_elf.functions}
    resident, data = sections[0x63], sections[0x67]
    patches = []
    for address, owner, old, name, target in HOOKS:
        fn = functions[owner]
        require(fn["address"] <= address and address + 4 <= fn["address"] + fn["size"],
                "Call is not in the reviewed runtime function")
        previous = thumb_bl(address, old)
        require(baseline.memory(address, 4) == previous
                and mapped_bytes(sections, address, 4) == previous,
                "Original call-site instruction differs")
        require(extra[name]["address"] == target and EXT_ADDRESS <= target < EXT_ADDRESS + EXT_SIZE,
                "Unexpected extension entry point")
        patches.append((address - DSP_BASE, thumb_bl(address, target)))
    start = EXT_ADDRESS - DATA_BASE
    require(len(data.rstrip(b"\xff")) == start
            and data[start:start + EXT_SIZE] == b"\xff" * EXT_SIZE, "XFLASH tail is not erased")
    resident_new = bytearray(resident)
    for offset, payload in patches:
        resident_new[offset:offset + len(payload)] = payload
    data_new = data[:start] + extension + data[start + EXT_SIZE:]
    candidate = {0x62: sections[0x62], 0x63: bytes(resident_new), 0x67: data_new}
    verify_delta(resident, candidate[0x63], patches)
    verify_delta(data, candidate[0x67], [(start, extension)])
    # This explicitly protects the installed guard, rehearsal and processing
    # functions in their actual packed load locations, not just symbol names.
    for name in PROTECTED:
        fn = functions[name]
        addr, n = fn["address"], fn["size"]
        physical = physical_address(baseline, addr, n)
        require(mapped_bytes(sections, physical, n) == baseline.memory(addr, n)
                and mapped_bytes(candidate, physical, n) == baseline.memory(addr, n),
                "Protected function bytes differ: " + name)
    verify_sections(candidate, PATCHED_SECTIONS)
    return candidate


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stage", required=True, type=Path)
    parser.add_argument("--arm-bin", required=True, type=Path)
    parser.add_argument("--audit-dir", required=True, type=Path, help="new external directory for audit reports")
    parser.add_argument("--out", type=Path, help="optional new explicitly EXPERIMENTAL .bin; omit to audit only")
    args = parser.parse_args()
    require(__debug__, "Run without Python optimization; checks must execute")
    stage, audit = args.stage.resolve(), args.audit_dir.resolve()
    require(not audit.exists() and not audit.is_relative_to(ROOT), "Choose a new external audit directory")
    out = args.out.resolve() if args.out else None
    if out:
        require(not out.exists() and not out.is_relative_to(ROOT)
                and not out.is_relative_to(stage) and out.suffix == ".bin"
                and "EXPERIMENTAL" in out.name.upper(), "Choose a new external experimental filename")
    elf, image = verify_stage(stage)
    baseline = Elf(elf)
    sys.path.insert(0, str(stage / "tools"))
    import gp5tool
    from verify_analog_eq_experiment import verify_execution
    sections = dict(gp5tool.load_sections(image.read_bytes()))
    verify_sections(sections, BASE_SECTIONS)
    require(not gp5tool.check_app(sections[0x62]) and not gp5tool.check_dsp(sections[0x63]),
            "Baseline loader check failed")
    with tempfile.TemporaryDirectory(prefix="analog-eq-") as tmp:
        work = Path(tmp)
        linker = work / "exact-eq.ld"
        linker_script(linker, baseline)
        extension, _, ext_elf = compile_extension(stage, args.arm_bin.resolve(), work, linker)
        extra = Elf(ext_elf)
        candidate = patch_sections(sections, baseline, extension, extra)
        require(not gp5tool.check_dsp(candidate[0x63]), "Patched DSP loader check failed")
        result = verify_execution(elf, extra, sections, candidate, extension)
        # Require the compiled route regression before any candidate output.
        regression = json.loads(subprocess.check_output([
            sys.executable, "-B", str(ROOT / "tools/verify_analog_experiment.py"),
            "--profile", "eq-v3", "--elf", str(ext_elf)], text=True))
        require(regression["compiled_arm_extension"] == "passed"
                and regression["frames"] == 1738 and regression["preference_requests"] == 10,
                "Compiled route regression incomplete")
        image_bytes = gp5tool.make_image(candidate)
        require(sha(image_bytes) == EXPERIMENTAL_IMAGE_SHA
                and dict(gp5tool.load_sections(image_bytes)) == candidate, "Experimental container differs")
        trial = work / "GP5_EQ_ANALOG_EXPERIMENTAL.bin"
        trial.write_bytes(image_bytes)
        output = subprocess.check_output(["node", str(ROOT / "tests/js/flasher_frost.mjs"), str(trial)], text=True)
        transfer = json.loads(output.strip().splitlines()[-1])
        require(transfer["mode"] == "open firmware" and len(transfer["sections"]) == 3
                and all(row["same"] for row in transfer["sections"]), "Simulated flasher check failed")
        report = dict(result, baseline_sha256=BASE_IMAGE_SHA, candidate_sha256=sha(image_bytes),
                      extension_sha256=EXT_SHA, extension_bytes=EXT_SIZE, runtime_hooks=len(HOOKS),
                      protected_functions=list(PROTECTED), loader_check=True, simulated_transfer=True,
                      compiled_route_frames=regression["frames"],
                      compiled_route_requests=regression["preference_requests"],
                      hardware_qualified=False)
        audit.mkdir()
        (audit / "extension.elf").write_bytes(ext_elf.read_bytes())
        (audit / "report.json").write_text(json.dumps(report, indent=2) + "\n")
        if out:
            with out.open("xb") as file:
                file.write(image_bytes)
        print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
