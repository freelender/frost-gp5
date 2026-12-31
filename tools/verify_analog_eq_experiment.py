"""Offline execution checks for the pinned detached EQ experiment.

The boot/shutdown guards and baseline audio code are not replaced. These
comparisons execute actual retained ARM code with the existing scripted
peripheral models; they are not electrical or timing measurements.
"""
import struct
from unittest.mock import patch

from build_analog_experiment import require
from build_analog_eq_experiment import EXT_ADDRESS, EXT_SIZE, HOOKS, DSP_BASE
from emulate_gp5_startup import Target, frame
import emulate_gp5_service as service


def verify_execution(elf, extension_elf, original, candidate, extension):
    symbols = {s["name"]: s for s in extension_elf.symbols if s["name"].startswith("frost_ana_")}

    def target():
        t = Target(elf)
        for address, _, _, _, _ in HOOKS:
            at = address - DSP_BASE
            require(bytes(t.uc.mem_read(address, 4)) == original[0x63][at:at + 4],
                    "Emulated baseline hook differs from packed image")
            t.uc.mem_write(address, candidate[0x63][at:at + 4])
        t.uc.mem_write(EXT_ADDRESS, extension)
        t.symbols.update(symbols)
        return t

    # Neither any of the four runtime hook sites nor the appended route code
    # may execute in reset or the private boot rehearsal.
    a, b = Target(elf), target()
    entered = []
    def trace(uc, address, size, _context):
        entered.append(address)
    traces = [b.uc.hook_add(b.unicorn.UC_HOOK_CODE, trace, begin=address, end=address)
              for address, *_ in HOOKS]
    traces.append(b.uc.hook_add(b.unicorn.UC_HOOK_CODE, trace,
                                begin=EXT_ADDRESS, end=EXT_ADDRESS + EXT_SIZE - 1))
    boot_a, boot_b = a.boot(), b.boot()
    require(boot_a == boot_b and boot_a["reached_audio_poll"] and not boot_a["error"],
            "Boot state or MMIO trace changed")
    require(bytes(b.uc.mem_read(0x10018E84, 24)) == bytes(24), "Route state not initialized")
    for name in ("fw_init", "fw_prepare"):
        ca, cb = a.call(name), b.call(name)
        require(ca == cb and ca["returned"] and not ca["error"], "Boot rehearsal changed: " + name)
    require(not entered and a.mmio_writes == b.mmio_writes, "Analog runtime hook reached during boot")
    for hook in traces:
        b.uc.hook_del(hook)

    def request(t, name, cmd, payload):
        t.uc.mem_write(0x20006C04, payload)
        before = t.queued_bytes()
        result = t.call(name, cmd, len(payload))
        require(result["returned"] and not result["error"], "DSP command did not return")
        after = t.queued_bytes()
        require(after.startswith(before), "Unexpected queue mutation")
        reply = after[len(before):]
        require(len(reply) >= 8 and reply == frame(reply[4:]), "Reply CRC or length mismatch")
        return reply, result["r0"]

    def wire(cmd, version, token, op, *values):
        return struct.pack("<HH6I", cmd, 28, version, token, op, *values)

    def band(hz, q, g, shape):
        return hz | (q << 15) | ((g + 12) << 25) | (shape << 30)

    bands = (band(240, 71, 4, 1), band(791, 100, -2, 0), band(3200, 90, 3, 2))
    commands = [
        (0x7f50, wire(0x7f50, 3, 101, 0, 0, 0, 0)),
        (0x7f50, wire(0x7f50, 3, 102, 1 | (41 << 8) | (234 << 16) | (33 << 24), *bands)),
        (0x7f50, wire(0x7f50, 3, 103, 0, 0, 0, 0)),
        (0x7f50, wire(0x7f50, 1, 104, 0, 0, 0, 0)),
        (0x7f50, wire(0x7f50, 2, 105, 0, 0, 0, 0)),
        (0x7f4a, wire(0x7f4a, 1, 106, 0, 0, 0, 0)),
    ]
    for cmd, payload in commands:
        original_reply = request(a, "fw_command.constprop.0", cmd, payload)
        patched_reply = request(b, "frost_ana_dispatch", cmd, payload)
        require(original_reply == patched_reply and original_reply[1] == 1,
                "Existing EQ/global protocol changed")
    reply, ret = request(b, "frost_ana_dispatch", 0x7f54, wire(0x7f54, 1, 107, 1, 1, 0, 0))
    require(ret == 1 and reply[4:6] == b"\x54\x7f"
            and struct.unpack_from("<I", reply, 16)[0] == 0, "Analog command failed")

    # Exercise the real linked main loop, DMA and UART service with the
    # candidate's default digital route. The general service fixture's
    # older EQ parameter counts are not the expected oracle here: compare
    # every actual reply against the pinned normal binary, including CRC,
    # command/version/token/slot and successful/duplicate status.
    normal_model = service.ServiceModel(elf, blocks=128, edits=16)
    normal = normal_model.run()
    with patch.object(service, "Target", side_effect=lambda _: target()):
        patched = service.ServiceModel(elf, blocks=128, edits=16).run()
    for key in ("stop", "error", "completed_blocks", "received_replies", "all_replies_match",
                "all_expected_replies_received", "output_sha256", "output_peak_q31",
                "line_gain_q16", "line_flags", "errors", "invalid"):
        require(normal[key] == patched[key], "Default digital service changed: " + key)
    require(normal["completed_blocks"] == 128 and not normal["error"] and not normal["errors"]
            and not normal["invalid"] and not normal["line_flags"]
            and normal["all_expected_replies_received"]
            and len(normal["tx"]) == len(normal_model.rows),
            "Baseline DMA/UART service did not finish")
    require(all(row["crc_valid"] for row in normal["tx"])
            and [x["wire_hex"] for x in normal["tx"]] == [x["wire_hex"] for x in patched["tx"]],
            "Default digital protocol or CRC changed")
    for row, tx in zip(normal_model.rows, normal["tx"]):
        data, query = bytes.fromhex(tx["wire_hex"])[4:], row["request"]
        require(data[:2] == query[:2] and data[4:12] == query[4:12]
                and data[20:24] == query[20:24]
                and struct.unpack_from("<I", data, 12)[0] in (0, 1), "Service reply mismatch")
    return dict(boot_identical=True, boot_mmio_writes=len(boot_a["mmio_writes"]),
                boot_runtime_hooks_reached=False, rehearsal_identical=True,
                eq_global_transactions=len(commands), actual_analog_command=True,
                service_blocks=normal["completed_blocks"], service_replies=normal["received_replies"],
                service_output_sha256=normal["output_sha256"],
                limit="Offline scripted ARM/MMIO execution; no real clocks, DAC, GPIO, or electrical proof.")
