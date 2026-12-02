"""Run a recovery fixture in fresh processes and retain failed cases for inspection."""
import hashlib
import json
import os
import re
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


BOUNDARIES = {
    "admission": {
        "before_write": "before_atomic_create",
        "after_write": "after_atomic_create_before_enqueue",
        "lost_ack": "after_lost_ack_return",
        "queue_rejected": "after_queue_rejection",
        "in_model": "model_entry_after_counter_commit",
        "before_delivery": "terminal_before_delivery",
        "after_observation": "terminal_observation_before_delivery"
    },
    "group": {
        "before_write": "before_atomic_create",
        "after_write": "after_atomic_create_before_handoff",
        "lost_ack": "after_lost_ack_return",
        "after_handoff": "after_handoff_before_delivery",
        "after_delivery": "after_application_delivery"
    },
    "review": {
        "before_write": "before_atomic_create",
        "after_write": "after_atomic_create_before_enqueue",
        "lost_ack": "after_lost_ack_return",
        "queue_rejected": "after_queue_rejection",
        "in_tool": "tool_effect_committed_before_return",
        "before_delivery": "terminal_before_delivery",
        "after_observation": "terminal_observation_before_delivery",
        "handoff_before_write": "handoff_before_atomic_create",
        "handoff_after_write": "handoff_after_atomic_create_before_transfer",
        "handoff_lost_ack": "handoff_after_lost_ack_return",
        "handoff_after_take": "handoff_after_transfer_before_delivery",
        "handoff_after_delivery": "handoff_after_delivery"
    },
    "report": {
        "gate_before_record": "after_drain_before_gate_failure_record",
        "gate_after_record": "after_gate_failure_record_before_error_return",
        "gate_after_return": "after_gate_error_return",
        "gate_lost_ack": "after_gate_failure_lost_ack_return",
        "gate_unwritten": "after_unwritten_gate_error_return",
        "cleanup_before_failure": "after_cleanup_error_before_failure_record",
        "cleanup_after_failure": "after_cleanup_failure_record_before_return",
        "cleanup_after_return": "after_cleanup_error_return",
        "cleanup_lost_ack": "after_cleanup_diagnostic_lost_ack_return",
        "cleanup_unwritten": "after_unwritten_cleanup_error_return",

        "before_manifest": "before_manifest_create",
        "after_manifest": "after_manifest_before_admission",
        "after_fan_in": "after_cohort_before_aggregation",
        "after_review": "after_review_intent_before_enqueue",
        "before_ready": "before_ready_create",
        "after_ready": "after_ready_before_publication",
        "after_return": "after_return_before_delivery",
        "after_delivery": "after_application_delivery",
        "stop_before_observation": "after_drain_before_terminal_observation",
        "stop_after_observation": "after_terminal_observation_before_stop_record",
        "stop_before_record": "after_terminal_observation_before_stop_record",
        "stop_after_record": "after_stop_record_before_error_return",
        "stop_after_return": "after_stop_error_return",
        "stop_lost_ack": "after_stop_lost_ack_return"
    }
}


def sqlite_case(run, work, phase, fault, recovery):
    journal = work / "journal.db-journal"
    database = work / "journal.db"
    hot = bytes.fromhex("d9d505f920a163d7")

    def snapshot(dest):
        dest.mkdir()
        shutil.copy2(database, dest)
        shutil.copy2(journal, dest)

    run("init")
    if fault.startswith("crash_"):
        run("inject", 86, ["VFS_CRASH hit=1", f"ARM phase={phase} fault={fault}"])
        data = journal.read_bytes()
        if not data:
            raise ValueError("empty rollback journal")
        expected = {"crash_journal_invalidate_before": hot, "crash_journal_invalidate_after": bytes(8)}
        if fault in expected and data[:8] != expected[fault]:
            raise ValueError("unexpected rollback journal header")
        original = hashlib.sha256(data).digest()
        snapshot(work / "pre-recovery")
    else:
        run("inject")
        run("inspect")
    if recovery:
        run("recovery_effects")
        for attempt in (1, 2):
            profile = "sync_after" if attempt == 2 and recovery == "partial_then_sync" else recovery
            stage = "recover_fail_" + profile
            if profile.endswith("_error"):
                output = run(stage)
                if not re.search(r"RECOVERY_ERROR.*out_store_clear=1 live_files=0", output):
                    raise ValueError("recovery-open cleanup evidence missing")
            else:
                operation = int(profile.startswith("sync_"))
                mode = 3 if profile.endswith("_before") else 5 if profile == "partial_then_sync" else 4
                run(stage, 86, [f"RECOVERY_ARM phase={phase} fault={fault} recovery={profile}",
                    f"VFS_CRASH hit=1 mode={mode} kind=0 operation={operation}", f"ARM phase={phase} fault={fault}"])
            data = journal.read_bytes()
            if data[:8] != hot or hashlib.sha256(data).digest() != original:
                raise ValueError("recovery interruption changed the hot journal")
            snapshot(work / "pre-recovery" / f"attempt-{attempt}")
            run("recovery_effects")
    for stage in ("recover", "inspect", "replay", "inspect"):
        run(stage)


def report_cli(worker, work):
    env = os.environ.copy()
    for key in ("REPORT_A_MODEL", "REPORT_B_MODEL", "REPORT_PLAN_MODEL", "REPORT_EXEC_MODEL"):
        env.pop(key, None)
    for identity in ("bad/id", "valid"):
        result = subprocess.run([worker, "host-parent", "goal", "brief"], capture_output=True, timeout=10,
            env={**env, "REPORT_AUDIT_DIR": str(work), "REPORT_AUDIT_ID": identity})
        if result.returncode != 1 or result.stdout or b"Report stopped at configuration" not in result.stderr:
            raise RuntimeError(f"{identity}: unexpected report configuration result {result}")
    for args in ((work, "valid"), (work, "bad/id", "host-parent"), (work / "absent directory", "valid", "host-parent")):
        result = subprocess.run([worker, "--inspect", *args], capture_output=True, timeout=10, env=env)
        if result.returncode != 1 or result.stdout:
            raise ValueError(f"unexpected inspection result for {args}")
    if (work / "absent directory/host.db").exists():
        raise ValueError("inspection created a missing database")
    if not (work / "host.db").exists() or (work / "draft.db").exists():
        raise ValueError("unexpected stores after configuration failure")


def inspect_report(cli, work, cut):
    env = {k: v for k, v in os.environ.items() if k not in
           ("REPORT_A_MODEL", "REPORT_B_MODEL", "REPORT_EXEC_MODEL", "REPORT_PLAN_MODEL")}
    proc = subprocess.run([cli, "--inspect", work, "subject", "report-host"],
                          env=env, capture_output=True, timeout=20)
    if cut == "before_manifest":
        if proc.returncode != 1 or proc.stdout or b"inspection failed" not in proc.stderr:
            raise ValueError("missing manifest inspection did not fail")
        return
    proc.check_returncode()
    result = json.loads(proc.stdout)
    if proc.stderr or result["semantics"] != "historical_report_trace_inspection" or result["recovery_authorized"] or result["delivery_proven"]:
        raise ValueError("inspection returned invalid historical semantics")
    failure = result["records"]["gate-failure"]
    if cut.startswith("gate_") and cut != "gate_before_record":
        if (failure["semantics"] != "post_drain_report_gate_failure_observation" or
                failure["gate_id"] != "subject-fan-in" or failure["gate_outcome"] != "unresolved" or
                not failure["gate_return_code"] or len(failure["acknowledged_gates"]) != 3):
            raise ValueError("invalid gate failure projection")
    elif cut == "stop_lost_ack" or (cut.startswith("cleanup_") and cut != "cleanup_before_failure"):
        if (failure["schema_version"] != 2 or failure["semantics"] != "post_drain_report_cleanup_failure_observation"
                or not failure["operation_code"] or not failure["gate_return_code"] or failure["gate_outcome"] != "unresolved"):
            raise ValueError("invalid cleanup failure projection")
    elif failure is not None:
        raise ValueError("unexpected gate failure projection")


def sqlite_owner(worker, work, profile):
    args = [work / "journal.db", work / "external-effects.marker", work / "contender-checked.marker"]
    crash = profile == "crash_after_effect"
    subprocess.run([worker, "seed", *args], check=True, timeout=15)
    with subprocess.Popen([worker, "hold_crash" if crash else "hold", *args], stdout=subprocess.PIPE) as holder:
        try:
            subprocess.run([worker, "contend", *args], stdin=holder.stdout, check=True, timeout=25)
            if holder.wait(timeout=25) != (86 if crash else 0):
                raise RuntimeError("unexpected SQLite holder exit")
        finally:
            if holder.poll() is None:
                holder.kill()
    subprocess.run([worker, "reopen_crash" if crash else "reopen", *args], check=True, timeout=15)


def job_case(worker, work, cut, mode):
    trace_dir = os.environ.get("TURBOAGENT_JOB_FILE_EVIDENCE_DIR") if mode == "files" else None
    if trace_dir:
        trace_dir = Path(trace_dir)
        if not trace_dir.is_absolute():
            raise ValueError("evidence directory must be absolute")
        trace_dir.mkdir(exist_ok=True, parents=True)
        trace = trace_dir / (cut + ".tsv")
        trace.touch(exist_ok=False)
    stages = ["init", "crash", "inspect"]
    if mode in ("acceptance", "delivery", "verified", "files", "job"):
        stages.append("denied")
        if mode != "job" or cut != "before_claim":
            stages.append("stale")
        if mode in ("verified", "files"):
            stages.extend(["verification_source_changed", "verification_evidence_missing", "verification_evidence_changed"])
        stages.extend(["recover", "replay"])
    elif mode in ("admission", "receipt", "observation"):
        stages.append("denied")
        if mode != "observation":
            stages.append("duplicate")
        stages.append("verify")
    else:
        stages.extend(["recover", "verify" if mode == "root" else "replay"])
    for stage in stages:
        expected = (87 if cut.endswith("lost_ack") else 86) if stage == "crash" else 0
        args = [worker, stage, cut, work] + ([] if mode == "root" else [mode])
        result = subprocess.run(args, capture_output=True, timeout=20)
        output = result.stdout + result.stderr
        if trace_dir:
            with trace.open("a", encoding="utf-8") as f:
                print(stage, result.returncode, expected, sep="\t", file=f)
            (trace_dir / f"{cut}-{stage}.log").write_bytes(output)
        if result.returncode != expected:
            raise RuntimeError(f"{stage}: expected {expected}, got {result.returncode}: {output!r}")


def recovery_case(run, family, cut, role, work):
    run("init")
    markers = []
    recovered = []
    if family in BOUNDARIES:
        boundary = BOUNDARIES[family][cut]
        if family == "admission":
            submitted = 2 if cut == "queue_rejected" else 0
            markers = [f"ADMISSION_CRASH cut={cut} boundary={boundary}",
                       f"ADMISSION_PREQUEUE expected={submitted} submitted={submitted}"]
        elif family == "group":
            markers = [f"GROUP_CRASH kind={role} cut={cut} boundary={boundary}", "GROUP_PRE_HANDOFF members=2 outputs_empty=1"]
            recovered = ["GROUP_RECOVER old_handoff_retried=0 healthy_delivery=1"]
        elif family == "review":
            submitted = 3 if cut == "queue_rejected" else 1
            markers = [f"REVIEW_CRASH cut={cut} decision={role} boundary={boundary}",
                       f"REVIEW_PREQUEUE expected={submitted} submitted={submitted}"]
            if cut.startswith("handoff_"):
                markers.append("REVIEW_HANDOFF id=handoff outputs_null=1")
            recovered = [f"REVIEW_RECOVER cut={cut} decision={role} old_effect_retried=0 healthy_effect=1 healthy_delivery=1"]
        else:
            markers = [f"REPORT_CRASH cut={cut} boundary={boundary}", "REPORT_PREPUBLISH delivery_null=1"]
            recovered = ["REPORT_RECOVER old_report_retried=0 healthy_delivery=1"]
    run("crash", 86, markers)
    run("inspect")
    if family == "admission":
        if cut != "before_write":
            run("reject", markers=[f"ADMISSION_REJECT cut={cut} duplicate=EALREADY unchanged=1"])
        run("healthy")
        run("verify")
    elif family in BOUNDARIES:
        if family == "report":
            inspect_report(role, work, cut)
        run("recover", markers=recovered)
        run("verify")
        if family == "report":
            inspect_report(role, work, cut)
    elif family == "inbox":
        run("transition_error")
        if cut not in ("after_applied", "before_delivery"):
            for stage in ("owner_error", "owner_foreign", "owner_state_error"):
                run(stage)
        run("recover")
        run("sticky")
    else:
        run("denied")
        if cut != ("before_claim" if family == "inspect" else "before_planned"):
            run("mismatch")
            if family == "inspect":
                run("stale")
        run("recover")
        run("replay")


def main():
    worker, family, root, *params = sys.argv[1:]
    root = Path(root)
    root.mkdir(parents=True, exist_ok=True)
    work = Path(tempfile.mkdtemp(prefix=family + "-", suffix=" with spaces", dir=root))
    try:
        if family == "job":
            job_case(worker, work, *params)
        elif family == "sqlite_owner":
            sqlite_owner(worker, work, *params)
        elif family == "report_cli":
            report_cli(worker, work)
        else:
            timeout = {"report": 20, "group": 15, "review": 15, "sqlite": 15}.get(family, 10)
            def run(stage, expected=0, markers=()):
                args = params[:2] if family == "sqlite" else params[:1] if family == "report" else params
                proc = subprocess.run([worker, stage, *args, work], capture_output=True, timeout=timeout)
                output = (proc.stdout + proc.stderr).decode(errors="replace")
                if proc.returncode != expected or any(m not in output for m in markers):
                    raise RuntimeError(f"{stage} returned {proc.returncode}, expected {expected} and {markers}\\n{output}")
                return output
            if family == "sqlite":
                sqlite_case(run, work, params[0], params[1], params[2] if len(params) > 2 else None)
            else:
                recovery_case(run, family, params[0], params[1] if len(params) > 1 else "", work)
    except BaseException:
        print(f"Evidence retained in {work}", file=sys.stderr)
        raise
    shutil.rmtree(work)


if __name__ == "__main__":
    main()
