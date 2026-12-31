"""Negative checks for the exact-profile detached analog package path."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import build_analog_eq_experiment as experiment
from build_analog_experiment import thumb_bl
from audit_gp5_layout import Elf


class ExactEqLayoutTests(unittest.TestCase):
    def test_delta_rejects_every_other_byte_including_padding(self):
        original = b"abcdef" + b"\xff" * 4
        candidate = b"abXYef" + b"\xff" * 4
        experiment.verify_delta(original, candidate, [(2, b"XY")])
        for altered in (b"Q" + candidate[1:], candidate[:-1] + b"\0", candidate + b"\xff"):
            with self.assertRaises(ValueError):
                experiment.verify_delta(original, altered, [(2, b"XY")])
        with self.assertRaisesRegex(ValueError, "outside"):
            experiment.verify_delta(original, candidate, [(len(original), b"X")])
        with self.assertRaisesRegex(ValueError, "Overlapping"):
            experiment.verify_delta(original, candidate, [(2, b"XY"), (3, b"Y")])

    def test_unknown_profile_rejected_before_packaging(self):
        with tempfile.TemporaryDirectory() as td:
            stage = Path(td) / "stage"
            stage.mkdir()
            (stage / "frost-input.json").write_text(json.dumps({"ir_link": True}))
            with self.assertRaisesRegex(ValueError, "Unknown normal EQ stage"):
                experiment.verify_stage(stage)

    def test_image_sections_are_exact_and_not_interchangeable(self):
        data = {0x62: b"app", 0x63: b"dsp", 0x67: b"data"}
        fingerprint = {k: (len(v), experiment.sha(v)) for k, v in data.items()}
        experiment.verify_sections(data, fingerprint)
        for key in data:
            with self.assertRaises(ValueError):
                experiment.verify_sections({**data, key: data[key] + b"\0"}, fingerprint)
        with self.assertRaises(ValueError):
            experiment.verify_sections({**data, 0x61: b"loader"}, fingerprint)
        with self.assertRaises(ValueError):
            experiment.verify_sections({0x62: b"app", 0x63: b"dsp"}, fingerprint)

    def test_compiled_hooks_are_distinct_bounded_calls(self):
        for address, owner, old, name, new in experiment.HOOKS:
            self.assertTrue(owner)
            self.assertTrue(name.startswith("frost_ana_"))
            self.assertEqual(address % 2, 0)
            self.assertNotEqual(thumb_bl(address, old), thumb_bl(address, new))
            self.assertTrue(experiment.EXT_ADDRESS <= new <
                            experiment.EXT_ADDRESS + experiment.EXT_SIZE)
        self.assertEqual(len({a for a, *_ in experiment.HOOKS}), 4)

    @unittest.skipUnless(os.environ.get("FROST_EQ_ANALOG_STAGE"), "Exact native stage required")
    def test_stage_provenance_and_protected_functions(self):
        stage = Path(os.environ["FROST_EQ_ANALOG_STAGE"])
        elf, img = experiment.verify_stage(stage)
        baseline = Elf(elf)
        symbols = {s["name"]: s for s in baseline.functions}
        for address, owner, old, _name, _new in experiment.HOOKS:
            self.assertEqual(baseline.memory(address, 4), thumb_bl(address, old))
            self.assertLessEqual(symbols[owner]["address"], address)
        for name in experiment.PROTECTED:
            s = symbols[name]
            experiment.physical_address(baseline, s["address"], s["size"])
        self.assertEqual(experiment.sha(img.read_bytes()), experiment.BASE_IMAGE_SHA)

    def test_cli_unknown_stage_withholds_output(self):
        with tempfile.TemporaryDirectory() as td:
            folder = Path(td)
            stage = folder / "stage"
            stage.mkdir()
            (stage / "frost-input.json").write_text("{}")
            out, audit = folder / "ANALOG_EXPERIMENTAL.bin", folder / "audit"
            r = subprocess.run([sys.executable, "-B", str(ROOT / "tools/build_analog_eq_experiment.py"),
                                "--stage", str(stage), "--arm-bin", str(folder),
                                "--audit-dir", str(audit), "--out", str(out)],
                               capture_output=True, text=True)
            self.assertNotEqual(r.returncode, 0)
            self.assertIn("Unknown normal EQ stage", r.stderr)
            self.assertFalse(out.exists())
            self.assertFalse(audit.exists())

    def test_optimized_python_cannot_skip_audit(self):
        with tempfile.TemporaryDirectory() as td:
            folder = Path(td)
            r = subprocess.run([sys.executable, "-O", "-B", str(ROOT / "tools/build_analog_eq_experiment.py"),
                                "--stage", str(folder), "--arm-bin", str(folder),
                                "--audit-dir", str(folder / "audit")], capture_output=True, text=True)
            self.assertNotEqual(r.returncode, 0)
            self.assertIn("without Python optimization", r.stderr)
            self.assertFalse((folder / "audit").exists())
