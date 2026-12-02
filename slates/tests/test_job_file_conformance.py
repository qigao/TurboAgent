import importlib.util
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

spec = importlib.util.spec_from_file_location("job_gate", Path(__file__).resolve().parents[1] / "run-job-file-conformance.py")
gate = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gate)

def traces(path):
    for cut in gate.CUTS:
        crash = '87' if cut.endswith('lost_ack') else '86'
        stages = [('init', '0'), ('crash', crash), ('inspect', '0'), ('denied', '0'), ('stale', '0'),
                  ('verification_source_changed', '0'), ('verification_evidence_missing', '0'),
                  ('verification_evidence_changed', '0'), ('recover', '0'), ('replay', '0')]
        (path / f'{cut}.tsv').write_text(''.join(f'{stage}\t{code}\t{code}\n' for stage, code in stages))


class QualificationGuards(unittest.TestCase):
    def test_inventory_requires_every_case_exactly_once(self):
        names = sorted(gate.EXPECTED)
        self.assertEqual(gate.check_cases(names), names)
        for items in ([], names[1:], names + ["extra"], names[:-1] + names[:1]):
            with self.subTest(items=items), self.assertRaises(ValueError):
                gate.check_cases(items)

    def test_each_cut_requires_ten_ordered_actual_exit_records(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory)
            traces(path)
            self.assertEqual(gate.check_traces(path), 90)
            target = path / f'{gate.CUTS[0]}.tsv'
            for mutation in ('missing_cut', 'missing_stage', 'wrong_actual_exit', 'wrong_expected_exit', 'wrong_order'):
                traces(path)
                rows = target.read_text().splitlines()
                if mutation == 'missing_cut': target.unlink()
                if mutation == 'missing_stage': target.write_text('\n'.join(rows[:-1]) + '\n')
                if mutation == 'wrong_actual_exit': target.write_text('\n'.join([rows[0], 'crash\t0\t86', *rows[2:]]) + '\n')
                if mutation == 'wrong_expected_exit': target.write_text('\n'.join([rows[0], 'crash\t86\t0', *rows[2:]]) + '\n')
                if mutation == 'wrong_order': target.write_text('\n'.join(reversed(rows)) + '\n')
                with self.subTest(mutation=mutation), self.assertRaises(ValueError): gate.check_traces(path)

    def test_macos_requires_the_native_arm64_toolchain_and_runner(self):
        native = {"host": {"platform": "macos-arm64"}, "target": {"platform": "macos-arm64"}}
        with patch.object(gate.platform, "system", return_value="Darwin"), patch.object(gate.platform, "machine", return_value="arm64"):
            gate.check_host(native, True)
            with self.assertRaises(ValueError):
                gate.check_host({**native, "target": {"platform": "android-arm64"}}, True)
        for system, arch in (("Linux", "arm64"), ("Darwin", "x86_64")):
            with patch.object(gate.platform, "system", return_value=system), patch.object(gate.platform, "machine", return_value=arch):
                with self.assertRaises(ValueError):
                    gate.check_host(native, True)


if __name__ == "__main__":
    unittest.main()
