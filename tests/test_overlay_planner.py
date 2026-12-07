"""Optional linked planner regression; no device IO or physical timing claims.

Set FROST_PLANNER_ELF and FROST_PLANNER_BASELINE_ELF; requires Unicorn.
"""
import os
from pathlib import Path
import random
import struct
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))


@unittest.skipUnless(os.environ.get("FROST_PLANNER_ELF") and os.environ.get("FROST_PLANNER_BASELINE_ELF"),
                     "set FROST_PLANNER_ELF and FROST_PLANNER_BASELINE_ELF")
class OverlayPlannerTest(unittest.TestCase):
    def test_planning_and_bounded_copy_match_original_loader(self):
        from emulate_gp5_startup import Target

        old = Target(os.environ["FROST_PLANNER_BASELINE_ELF"])
        new = Target(os.environ["FROST_PLANNER_ELF"])
        for target in (old, new):
            self.assertTrue(target.boot()["reached_audio_poll"])

        def read(target, name):
            s = target.symbols[name]
            return bytes(target.uc.mem_read(s["address"], s["size"]))

        def word(target, name, value):
            target.uc.mem_write(target.symbols[name]["address"], struct.pack("<I", value))

        def call(target, name, *args):
            result = target.call(name, *args)
            self.assertTrue(result["returned"], result)
            return result["r0"]

        table = new.symbols["frost_ovl_modules"]
        cache = new.symbols["frost_ovl_plan_cache"]
        descriptors = read(new, "frost_ovl_modules")
        self.assertEqual(bytes(new.uc.mem_read(cache["address"], len(descriptors))), descriptors)
        rows = list(struct.iter_unpack("<IIII", descriptors))
        effects = new.symbols["frost_load_cost"]["size"] // 4
        index = bytearray(effects)
        for i, (kind, *_rest) in enumerate(rows):
            index[kind] = i + 1
        self.assertEqual(bytes(new.uc.mem_read(cache["address"] + len(descriptors), effects)), bytes(index))

        # Infer ARM instance stride from the linked boot defaults, rather than
        # assuming the host pointer width or maintaining a second struct layout.
        chain = new.symbols["frost_chain"]["address"]
        defaults = (0, 1, 2, 3, 255, 255, 255, 255, 255)
        strides = [stride for stride in range(4, 2048, 4)
                   if tuple(struct.unpack("<I", new.uc.mem_read(chain + stride * i, 4))[0]
                            for i in range(9)) == defaults]
        self.assertEqual(len(strides), 1)
        stride = strides[0]
        names = ["frost_ovl_kernel", "frost_ovl_block", "frost_fcm_block_kernel",
                 "frost_amphead_block_kernel", "frost_sl100_block_kernel", "frost_ts_block_kernel",
                 "frost_dd3_block_kernel", "frost_ovl_loaded_bytes", "frost_ovl_overflows",
                 "frost_ovl_loaded_inv", "frost_ovl_copy"]
        for target in (old, new):
            word(target, "frost_ovl_defer", 1)
            word(target, "frost_ovl_overflows", 0xfffffffe)
        self.assertEqual(old.symbols["frost_ovl_pool"]["address"], new.symbols["frost_ovl_pool"]["address"])
        rng = random.Random(0x7f42)
        routes = [[255] * 9, list(range(45, 52)) + [255, 255],
                  [16, 33, 34] + [255] * 6, [16, 32, 17, 33] + [255] * 5]
        routes += [[kind] * 9 for kind in range(effects)]
        choices = list(range(effects)) + [255] * 12 + [0xffffffff]
        for _ in range(1000):
            route = rng.choices(choices, k=9)
            routes += [route, rng.sample(route, len(route))]  # same module set, changed order

        for route in routes:
            for target in (old, new):
                base = target.symbols["frost_chain"]["address"]
                for i, kind in enumerate(route):
                    target.uc.mem_write(base + stride * i, struct.pack("<I", kind))
                call(target, "frost_ovl_load", base)
            # The optimized start cursor has already skipped unused modules;
            # the old zero-budget scan brings both to the same public state.
            self.assertEqual(call(old, "frost_ovl_copy_step", 0), call(new, "frost_ovl_copy_step", 0))
            for name in names:
                self.assertEqual(read(old, name), read(new, name), (route, name))
            for budget in (1, 3, 4, 7, 2048, 2048, 2048, 2048, 2048, 2048):
                self.assertEqual(call(old, "frost_ovl_copy_step", budget), call(new, "frost_ovl_copy_step", budget))
                self.assertEqual(call(old, "frost_ovl_copy_step", 0), call(new, "frost_ovl_copy_step", 0))
                self.assertEqual(read(old, "frost_ovl_copy"), read(new, "frost_ovl_copy"))
            self.assertEqual(read(old, "frost_ovl_pool"), read(new, "frost_ovl_pool"), route)
            for name in names:
                self.assertEqual(read(old, name), read(new, name), (route, name))
        for target in (old, new):
            word(target, "frost_ovl_defer", 0)
        for route in routes[:72:3]:
            for target in (old, new):
                base = target.symbols["frost_chain"]["address"]
                for i, kind in enumerate(route):
                    target.uc.mem_write(base + stride * i, struct.pack("<I", kind))
                call(target, "frost_ovl_load", base)
            for name in names + ["frost_ovl_pool"]:
                self.assertEqual(read(old, name), read(new, name), (route, name))
        word(new, "frost_ovl_defer", 1)
        # Copy calls still use the unchanged original descriptor table; loader
        # reads are checked separately below with copying deferred.
        table_reads = []
        hook = new.uc.hook_add(new.unicorn.UC_HOOK_MEM_READ,
                               lambda _u, _a, address, _s, _v, _c: table_reads.append(address),
                               begin=table["address"], end=table["address"] + table["size"] - 1)
        new.uc.mem_write(new.symbols["frost_ovl_loaded_inv"]["address"], bytes(8))
        call(new, "frost_ovl_load", chain)
        call(new, "frost_ovl_copy_step", 0)
        new.uc.hook_del(hook)
        self.assertEqual(table_reads, [], "deferred planning must not read flash descriptors")


if __name__ == "__main__":
    unittest.main()
