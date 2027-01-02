"""Build the experimental 48 kHz Frost with native NAM. Linux/WSL only. Never flashes."""
import argparse
import hashlib
import json
import os
import random
import re
import shutil
import struct
import subprocess
import sys
import zlib
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from build_native_nam import (
    HOT_CODE, adapt_flash, adapt_hot_code, adapt_kernel, check_capture, check_hot_code, read_cab, replace_once, shorten_request_wait, write_array,
)
from ir_normalize import response_gain
from build_native_nam_baseline import NAM_LOADER_COMMIT, ROOT, git, require, run, stage_reference, tool_output

SOURCE_FOLDERS = ("assets", "effects", "engine", "firmware", "tests", "tools", "web")
SWAPPED = {"process_frame": ("irl_work", "irl_find"),
           "a2r_run": ("nam_run*", "nam_conv*", "nam_layer*", "nam_post*", "cabq_run*"),
           "frost_native_unpack20": ("frost_native_unpack20*",),
           "mix_block": ("irl_spis_start", "irl_spis_done")}
HOT = tuple(name for old in HOT_CODE for name in SWAPPED.get(old, (old,)))
# The names that must end up there: the rest are the other native image's, or go into their callers.
HOT_PRESENT = ("gp5_link_irq", "irl_work", "frost_native_unpack20*", "nam_conv*", "cabq_run*",
               "gp5_usb_audio_record", "usb_audio_link_block")
FILES = 0x13F000, 0x160000               # firmware/controller/flash_files.h
STORE = 0x060000, 0x13C000               # captures, firmware/native_nam/nds32/storage.h
CHECK_MEMORY_MB = 700


def edit(path, *changes):
    text = path.read_text(encoding="utf-8")
    for old, new in changes:
        text = replace_once(text, old, new)
    path.write_text(text, encoding="utf-8", newline="\n")


def copy_source(work, reference, taps, test):
    """Frost's sources with the NAM kernel and the cab added, and the made-up capture for the host tests only."""
    source = work / "source"
    for name in SOURCE_FOLDERS:
        shutil.copytree(ROOT / name, source / name, ignore=shutil.ignore_patterns("__pycache__"))
    shutil.copyfile(ROOT / "dependencies.lock.json", source / "dependencies.lock.json")
    native = source / "firmware/native_link"
    controller = native / "ctl"
    kernel = work / "kernel"
    kernel.mkdir()
    shutil.copytree(reference / "kernel", kernel / "kernel")
    shutil.copyfile(reference / "split.h", kernel / "split.h")
    controller.mkdir(parents=True)
    adapt_kernel(kernel)
    for name in ("a2r.c", "a2r.h", "a2r_blob.c", "a2r_blob.h"):
        shutil.copyfile(kernel / "kernel" / name, controller / name)
    (controller / "cab").mkdir()
    shutil.copyfile(reference / "cab/cabq.h", controller / "cab/cabq.h")
    shutil.copyfile(ROOT / "firmware/native_nam/pack20.h", native / "pack20.h")
    # The other native image's stored files, here captures only. The website writes them; the settings log stays out.
    text = (ROOT / "firmware/native_nam/nds32/storage.h").read_text(encoding="utf-8")
    (controller / "nam_storage.h").write_text("#define FROST_CAPTURES_ONLY 1\n" + text, encoding="utf-8", newline="\n")
    text = (ROOT / "firmware/native_nam/nds32/storage.c").read_text(encoding="utf-8")
    text = text[:text.index("/* Choices: a log over two sectors")]
    text = replace_once(text, '#include "storage.h"\n#include "hal/flash.h"\n#include "kernel/a2r_blob.h"\n',
                        '#include "nam_storage.h"\n')
    (controller / "nam_storage.c").write_text(text, encoding="utf-8", newline="\n")
    write_array(source / "tests/native_frost/test_model.h", "uint32_t", "frost_test_model",
                [f"0x{word:08x}u" for (word,) in struct.iter_unpack("<I", test)])
    write_array(controller / "native_cab.h", "float", "frost_native_cab", [f"{tap.hex()}f" for tap in taps])
    return source


def adapt_controller(stage, platform, hot=HOT):
    """48 kHz, 320 MHz, the audio code in RAM and flash writes between audio blocks. platform: the NAM Loader's."""
    controller = stage / "platform/nds32"
    # This CPU-only sector-copy buffer can live in cacheable RAM; reserve scarce low RAM for DMA buffers.
    edit(controller / "gp5_store.c", (
        '#define LOWRAM __attribute__((section(".lowram")))',
        "#define LOWRAM"))
    profile_path = stage / "firmwares/frost/firmware.json"
    profile = json.loads(profile_path.read_text(encoding="utf-8"))
    profile["audio"].update(sample_rate=48000, link=True, link_words=208)
    profile["control"]["mhz"] = 320
    profile["usb_audio"] = {"record_from": "control"}
    profile["bluetooth"] = True
    profile_path.write_text(json.dumps(profile, indent=2) + "\n", encoding="utf-8")

    # Share the unused native-link reservation with the boot-only rehearsal buffers.
    prepare_words = 5 * 64
    edit(stage / "firmwares/frost/dsp/nam_link.h", (
        "frost_nam_free[1591]", f"frost_nam_free[{1591 - prepare_words}]"))
    edit(stage / "firmwares/frost/dsp/firmware.h",
        ("    int32_t input[GP5_BLOCK] = {0};\n    int32_t left[GP5_BLOCK];\n    int32_t right[GP5_BLOCK];\n",
         "    /* Boot-only rehearsal buffers stay off the 4 KB DSP stack. */\n"
         "    static int32_t input[GP5_BLOCK] FROST_NAM_RAM;\n"
         "    static int32_t left[GP5_BLOCK] FROST_NAM_RAM;\n"
         "    static int32_t right[GP5_BLOCK] FROST_NAM_RAM;\n"),
        ("        uint32_t scratch_left[GP5_BLOCK];\n        uint32_t scratch_right[GP5_BLOCK];\n",
         "        static uint32_t scratch_left[GP5_BLOCK] FROST_NAM_RAM;\n"
         "        static uint32_t scratch_right[GP5_BLOCK] FROST_NAM_RAM;\n"))

    layout = (platform / "platform/nds32/start/app.ld").read_text()
    low = layout[layout.index("    .lowram (NOLOAD)"):layout.index("    .noinit (NOLOAD)")]
    script = controller / "start/app.ld"
    if "LOW (rw)" not in script.read_text():
        edit(script, ("    RAM (rwx)", "    LOW (rw)  : ORIGIN = 0x20000000, LENGTH = 0x3000\n    RAM (rwx)"))
    edit(script, ("    /DISCARD/", low + "    /DISCARD/"))
    adapt_hot_code(stage, hot, "firmware.c")

    for name in ("hal/clock.c", "hal/clock.h", "hal/timer.h", "hal/tick.c", "led.c"):
        shutil.copyfile(platform / "platform/nds32" / name, controller / name)
    edit(controller / "gp5_firmware.h",
         ("#define GP5_SAMPLE_RATE 44100u", "#define GP5_SAMPLE_RATE 48000u"),
         ("#define GP5_CTL_MHZ 288u", "#define GP5_CTL_MHZ 320u"))
    edit(controller / "usb_midi.c", ('"F144"', '"F148"'))      # Windows keeps the audio format by serial number
    # Frost's files and the stored captures; everything between and Valeton's presets above are out of reach.
    for name in ("hal/flash.c", "hal/flash.h"):
        shutil.copyfile(platform / "platform/nds32" / name, controller / name)
    adapt_flash(controller, *FILES, also=STORE)
    shorten_request_wait(controller, stage / "firmwares/frost/nds32/media_bluetooth.inc")

    dsp = stage / "platform/dsp"
    edit(dsp / "gp5_dsp.h", ("#define GP5_SAMPLE_RATE 44100u", "#define GP5_SAMPLE_RATE 48000u"))
    edit(dsp / "audio.h", ("REG(0x4000E01Cu) = 0x24F3200Fu;",
                           "REG(0x4000E01Cu) = 0x2029200Fu;    /* 48 kHz, stock's table entry 1 */"))


def test_capture():
    """A capture for the tests, so that none is needed to build: the A2 Lite shape with fixed random weights. It is no amp."""
    pick = random.Random(48000)
    some = lambda count, most: [pick.randint(-most, most) for _ in range(count)]
    cycle = 1, 3, 7, 17, 41, 101, 239
    body = struct.pack("<BBbbb3x4iff24s", 23, 16, 24, 22, 16, 655, 7955910, 34623036, -4096406, 0.0, 0.01, b"Test capture")
    for taps, dilation in [(6, d) for d in cycle + cycle] + [(15, 1), (15, 13)] + [(6, d) for d in cycle]:
        body += struct.pack("<BxHbbxx", taps, dilation, 23, 22) + struct.pack("<3i3i3i", *some(3, 3000000), *some(3, 9000000), *some(3, 2000000))
        body += struct.pack("<9h2x", *some(9, 20000))
        weights = struct.pack(f"<{9 * taps}h", *some(9 * taps, 12000))
        body += weights + bytes(-len(weights) % 4)
    body += struct.pack("<48h", *some(48, 12000))
    return check_capture(struct.pack("<4sII", b"A2R1", len(body) + 12, zlib.crc32(body)) + body)


def test_files(work, capture, cabinet):
    """The host tests' stored files: the made-up capture, and a cab unlike the built-in one."""
    taps = struct.unpack_from("<512f", cabinet, 16)
    paths = work / "test-capture.a2r", work / "test-cab.cab"
    paths[0].write_bytes(capture)
    paths[1].write_bytes(cabinet[:16] + struct.pack("<512f", *(0.0,) * 5, *(0.7 * tap for tap in taps[:-5])))
    return paths


def host_check_commands(work, source, stage, files):
    """The commands that test both processors' real link code joined by a simulated wire, and the screens with the DSP's admission."""
    tests = source / "tests/native_frost"
    cc = (os.environ.get("CC", "clang"), "-std=gnu11", "-O1", "-w", "-ffp-contract=off")
    checked = (*cc, "-g", "-fsanitize=address,undefined", "-fno-sanitize=alignment,shift,float-cast-overflow")
    include = ("-I", tests / "shim", "-I", tests, "-I", source, "-I", source / "firmware/controller",
               "-I", source / "firmware/native_link", "-I", source / "firmware/native_link/ctl",
               "-I", stage / "platform/nds32")
    no_leak_check = ("env", "ASAN_OPTIONS=detect_leaks=0")
    link = []
    objects = []
    for name, prefix in (("dsp", "ds_"), ("controller", "ct_"), ("reference", "rf_"), ("main", None)):
        objects.append(work / f"link-{name}.o")
        link.append((*checked, *(include if name == "controller" else include[4:]), "-c", tests / f"link_{name}.c", "-o", objects[-1]))
        if prefix:
            link.append(("objcopy", "-w", "-G", prefix + "*", objects[-1]))      # each side has its own a2r.c
    link.append((*checked, *objects, "-lm", "-o", work / "link-host"))
    link.append((*no_leak_check, work / "link-host", *files))

    shim = work / "screens-shim"
    (shim / "tests").mkdir(parents=True)
    text = (source / "tests/slot_editor_host.c").read_text(encoding="utf-8")
    (shim / "tests/slot_editor_host.c").write_text(text.replace('"../firmware', '"firmware'))
    text = (source / "tools/doc_screens_host.c").read_text(encoding="utf-8")
    (shim / "host.c").write_text(text.replace('#include "../', '#include "'))
    screens = work / "screens"
    screens.mkdir()
    include = ("-I", shim, "-I", source / "tests/stubs", *include)
    checks = [((*checked, "-O2", *include, tests / f"{name}.c", "-lm", "-o", work / f"{name}-host"),
               (*no_leak_check, work / f"{name}-host", *files, screens))
              for name in ("storage", "factory", "foot", "midi", "web", "keys")]
    draw = ((*cc, *include, tests / "screens.c", "-lm", "-o", work / "screens-host"),
            (*no_leak_check, work / "screens-host", *files, screens))
    return [*checks, link, draw]


def kernel_check_commands(work, source, andes):
    """The commands that compare the controller's NAM kernel in the chip's simulator: it is partly assembler, which no host test runs."""
    program = work / "kernel-test.elf"
    return ((andes / "nds32le-elf-gcc", "-std=gnu99", "-mcpu=d1088-spu", "-mext-dsp", "-mext-zol", "-mcmodel=medium", "-O2",
             "-fsingle-precision-constant", "-I", source / "firmware/native_link/ctl", "-I", source / "firmware/controller",
             source / "tests/native_frost/kernel.c", "-o", program),
            (andes / "nds32le-elf-run", program))


def run_commands_in_order(commands, work):
    """Runs one check's commands in order and returns their output, so that checks side by side do not mix their lines."""
    output = ""
    for command in commands:
        result = subprocess.run(command, cwd=work, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                text=True, errors="replace")
        output += result.stdout
        if result.returncode:
            print(output, end="", flush=True)
            raise subprocess.CalledProcessError(result.returncode, command)
    return output


def parallel_check_limit():
    """One check per processor core, fewer when the free memory does not hold that many compilers."""
    free = re.search(r"^MemAvailable:\s+(\d+) kB", Path("/proc/meminfo").read_text(), re.M)
    return max(1, min(len(os.sched_getaffinity(0)), int(free[1]) // 1024 // CHECK_MEMORY_MB))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--work", required=True, type=Path, help="new directory outside Frost")
    parser.add_argument("--toolchains", required=True, type=Path)
    parser.add_argument("--platform", required=True, type=Path, help="regular Frost's OpenGP5 checkout")
    parser.add_argument("--media-platform", required=True, type=Path, help="regular Frost's OpenGP5Media checkout")
    parser.add_argument("--cab", required=True, type=Path, help="built-in cab: 512-tap 48 kHz CAB1 file")
    parser.add_argument("--channel", choices=("beta", "release"), default="release")
    parser.add_argument("--beta-number", type=int, default=1)
    parser.add_argument("--no-bluetooth-audio", dest="bluetooth_audio", action="store_false",
                        help="leave out music from a phone (Frost's own Bluetooth Classic link); Bluetooth MIDI stays")
    parser.add_argument("--analog-source-experimental", action="store_true",
                        help="Review-only source-integrated analog route; never a release or a flash authorization")
    parser.add_argument("--analog-layout-baseline", type=Path,
                        help="Exact matching normal build stage; required for analog source experiment")
    options = parser.parse_args()
    if options.analog_source_experimental != bool(options.analog_layout_baseline):
        parser.error("Source analog testing requires the matching normal stage; baseline is not used for normal builds")
    cabinet, taps = read_cab(options.cab)
    # As loud as an imported cabinet: those are levelled to a response peak of one when they load (ir_normalize.h).
    level = response_gain(taps)
    taps = struct.unpack("<512f", struct.pack("<512f", *(tap * level for tap in taps)))
    test = test_capture()
    work, tools = options.work.resolve(), options.toolchains.resolve()
    reference, platform, _ = stage_reference(work, tools)
    source = copy_source(work, reference, taps, test)
    stage = work / "stage"
    env = dict(os.environ, PYTHONDONTWRITEBYTECODE="1")
    run(sys.executable, "-B", source / "tools/prepare_gp5.py", "--platform", options.platform.resolve(),
        "--media-platform", options.media_platform.resolve(), "--stage", stage, "--channel", options.channel,
        "--beta-number", str(options.beta_number), "--audio-input", "adc", "--audio-output", "line-test", "--control-scheduler",
        "--large-code", "--xflash", "--overlays", "--reverb-int16", "--dsp-usage", "--ir-link", *(["--bt-own", "--ble-beside"] if options.bluetooth_audio else []), cwd=source, env=env)
    frost = stage / "firmwares/frost"
    shutil.copyfile(source / "firmware/dsp/nam_link.h", frost / "dsp/nam_link.h")
    if options.analog_source_experimental:
        # Reuse the regular toolchain and all its guards. Wire the actual DMA
        # path only, never the boot rehearsal. The old binary-patch tool stays
        # pinned to the older official firmware and cannot be used here.
        shutil.copytree(source / "firmware/dsp/analog_experiment", frost / "dsp/analog_experiment")
        responder = stage / "platform/dsp/responder.c"
        responder.write_text("#define FROST_ANALOG_SOURCE_EXPERIMENT 1\n" + responder.read_text())
        edit(stage / "platform/dsp/audio.h",
             ("static void fw_prepare(void);", "static void fw_prepare(void);\n"
              "void frost_ana_render(const int32_t *,const int32_t *,volatile uint32_t *,volatile uint32_t *,uint32_t);"),
             ("        fw_output_block(bl,br,outL,outR,(uint32_t)g);",
              "        frost_ana_render(bl,br,outL,outR,(uint32_t)g);"))
        info_path = stage / "frost-input.json"
        info = json.loads(info_path.read_text())
        baseline = options.analog_layout_baseline.resolve()
        baseline_info = json.loads((baseline / "frost-input.json").read_text())
        require(not baseline_info.get("analog_source_experimental") and baseline_info == info,
                "Analog experiment requires identical source/profile metadata from a normal build")
        info["analog_source_experimental"] = True
        info_path.write_text(json.dumps(info, indent=2) + "\n")
    for processor in ("dsp", "nds32"):
        shutil.copytree(source / "firmware/native_link", frost / processor / "firmware/native_link")
    # The music from Bluetooth joins the sound in the audio interrupt: that part runs from RAM too.
    hot_bt = ("frost_bts_pull", "bts_feed") if options.bluetooth_audio else ()
    adapt_controller(stage, platform, HOT + hot_bt)
    andes = tools / "andes/v3s/nds32le-elf-mculib-v3s/bin"
    checks = [*host_check_commands(work, source, stage, test_files(work, test, cabinet)), kernel_check_commands(work, source, andes)]
    with ThreadPoolExecutor(parallel_check_limit()) as pool:
        results = [pool.submit(run_commands_in_order, commands, work) for commands in checks]
        try:
            run("bash", source / "tools/build_gp5.sh", stage, tools, cwd=stage, env=env)
            for result in results:
                print(result.result(), end="", flush=True)
        except BaseException:
            pool.shutdown(wait=False, cancel_futures=True)
            raise
    if options.analog_source_experimental:
        from audit_gp5_layout import Elf, audit
        original = baseline / "build/audit/dsp.elf"
        candidate = stage / "build/audit/dsp.elf"
        old, new = Elf(original), Elf(candidate)
        stop = next(s for s in old.functions if s["name"] == "fw_process")
        end = stop["address"] + stop["size"]
        layout = lambda image: [(s["name"], s["address"], s["size"])
                                for s in image.functions if s["address"] < end]
        require(layout(old) == layout(new),
                "Analog source experiment changed boot-sensitive layout; experimental image withheld")
        report = audit(original, candidate)
        (work / "analog-layout-audit.json").write_text(json.dumps(report, indent=2) + "\n")
        require(report["passed"], "Analog source experiment failed boot byte audit; experimental image withheld")
    image = shutil.copyfile(stage / "build/GP5_Frost_line_test.bin", work /
                            ("GP-5_Frost_ANALOG_SOURCE_EXPERIMENTAL.bin" if options.analog_source_experimental
                             else "GP-5_Frost_Merged_48k.bin"))
    elf = stage / "platform/nds32/out/app.elf"
    hot = check_hot_code(tool_output(andes / "nds32le-elf-nm", "--defined-only", elf),
                         tool_output(andes / "nds32le-elf-objdump", "-d", "-j", ".hot", elf), HOT_PRESENT + hot_bt[:1])
    print(f"controller audio code: {hot} bytes, all in RAM")
    record = {"frost_revision": git(ROOT, "rev-parse", "HEAD"),
              "source_dirty": bool(git(ROOT, "status", "--porcelain")),
              "nam_loader_revision": NAM_LOADER_COMMIT,
              "bluetooth_audio": options.bluetooth_audio, "analog_source_experimental": options.analog_source_experimental,
              "built_in_capture": None, "cab_sha256": hashlib.sha256(cabinet).hexdigest(), "cab_gain": level,
              "image": image.name, "bytes": image.stat().st_size, "sha256": hashlib.sha256(image.read_bytes()).hexdigest()}
    (work / "build-input.json").write_text(json.dumps(record, indent=2) + "\n")
    print(f"Frost image: {image}\nSHA-256: {record['sha256']}")


if __name__ == "__main__":
    main()
