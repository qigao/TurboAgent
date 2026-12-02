#!/usr/bin/env python3
"""Run and audit the native Job file gate; never infer success from an empty set."""
import argparse
import csv
import hashlib
import json
import os
from pathlib import Path
import platform
import subprocess
import sys

# Independent qualification oracle. Changing Slate's registrations must not
# silently shrink the required case set or process-stage coverage.
CUTS = (
    'delivery_intent_before', 'delivery_intent_after', 'delivery_intent_lost_ack',
    'delivery_intent_returned', 'delivery_after_send', 'delivery_receipt_before',
    'delivery_receipt_after', 'delivery_receipt_lost_ack', 'delivery_receipt_returned',
)
EXPECTED = {'test_turbo_agent_job_file_verifier', *(f'test_job_files_{c}' for c in CUTS)}
SOURCE = Path(__file__).resolve().parents[1]


def require(condition, message):
    if not condition:
        raise ValueError(message)



def check_cases(names):
    require(len(names) == len(EXPECTED) and set(names) == EXPECTED,
            f"Unexpected Job file case inventory: {names}")
    return sorted(names)


def check_host(tools, require_mac):
    host = tools["host"]["platform"]
    require(host == tools["target"]["platform"], "Job file verification requires a native build")
    if require_mac:
        require(host == "macos-arm64" and platform.system() == "Darwin" and platform.machine() == "arm64",
                "Requires a native macOS arm64 runner")

def check_traces(directory):
    require({p.name for p in directory.glob('*.tsv')} == {f'{c}.tsv' for c in CUTS}, 'Missing/extra cut traces')
    processes = 0
    for cut in CUTS:
        crash = '87' if cut.endswith('lost_ack') else '86'
        expected = [('init', '0'), ('crash', crash), ('inspect', '0'), ('denied', '0'), ('stale', '0'),
                    ('verification_source_changed', '0'), ('verification_evidence_missing', '0'),
                    ('verification_evidence_changed', '0'), ('recover', '0'), ('replay', '0')]
        with (directory / f'{cut}.tsv').open(newline='', encoding='utf-8') as stream:
            rows = list(csv.reader(stream, delimiter='\t'))
        require(rows == [[stage, code, code] for stage, code in expected], f'Wrong stage/exit trace: {cut}: {rows}')
        processes += len(rows)
    return processes


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build-dir', required=True, type=Path)
    parser.add_argument('--evidence-dir', required=True, type=Path)
    parser.add_argument('--preset', default='praktor')
    parser.add_argument('--expected-commit')
    parser.add_argument('--require-macos-arm64', action='store_true')
    args = parser.parse_args(argv)
    build, evidence = args.build_dir.resolve(), args.evidence_dir.resolve()
    require(not evidence.exists(), f'Refusing to reuse qualification evidence: {evidence}')
    evidence.mkdir(parents=True)
    report = {'passed': False, 'host_os': platform.system(), 'host_arch': platform.machine(), 'build_dir': str(build),
              'require_macos_arm64': args.require_macos_arm64, 'preset': args.preset}
    try:
        commit = subprocess.check_output(['git', '-C', str(SOURCE), 'rev-parse', 'HEAD'], text=True).strip()
        dirty = bool(subprocess.check_output(['git', '-C', str(SOURCE), 'status', '--porcelain', '--untracked-files=no'], text=True).strip())
        report.update(checkout_sha=commit, tracked_source_dirty=dirty)
        if args.expected_commit:
            require(commit == args.expected_commit and not dirty, 'Checkout differs from expected clean CI commit')

        tools = build / "toolchains.json"
        report["toolchains_sha256"] = hashlib.sha256(tools.read_bytes()).hexdigest()
        check_host(json.loads(tools.read_text(encoding="utf-8")), args.require_macos_arm64)
        command = ["slate", "test", "--preset", args.preset, "--build-dir", str(build), "--label", "job-files"]
        inventory = subprocess.run(command + ["--list"], cwd=SOURCE, check=True, capture_output=True, text=True, timeout=60)
        (evidence / "inventory.txt").write_text(inventory.stdout, encoding="utf-8")
        report["tests"] = check_cases(inventory.stdout.splitlines())
        cuts = evidence / "cuts"
        cuts.mkdir()
        report["command"] = command
        log = evidence / "slate.log"
        with log.open("w", encoding="utf-8") as output:
            completed = subprocess.run(command, cwd=SOURCE, env={**os.environ, "TURBOAGENT_JOB_FILE_EVIDENCE_DIR": str(cuts)},
                                       stdout=output, stderr=subprocess.STDOUT, timeout=600)
        report["exit_code"] = completed.returncode
        require(completed.returncode == 0, "Job file tests failed; see slate.log")
        passed = [line.split(None, 1)[1] for line in log.read_text(encoding="utf-8").splitlines() if line.startswith("PASS ")]
        report["passed_tests"] = len(check_cases(passed))
        report['fixture_application_processes'] = check_traces(cuts)
        report['passed'] = True
    except (ValueError, OSError, subprocess.SubprocessError) as error:
        report['error'] = str(error)
    finally:
        report['evidence_sha256'] = {str(p.relative_to(evidence)): hashlib.sha256(p.read_bytes()).hexdigest()
                                     for p in sorted(evidence.rglob('*')) if p.is_file()}
        (evidence / 'qualification.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    summary = {k: report[k] for k in ('passed', 'host_os', 'host_arch', 'checkout_sha',
                                     'passed_tests', 'fixture_application_processes', 'error') if k in report}
    print(json.dumps({**summary, 'evidence_dir': str(evidence)}))
    return 0 if report['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
