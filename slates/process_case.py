"""Run a recovery fixture in fresh processes and retain failed cases for inspection."""
import hashlib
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
    if not (work / "host.db").exists() or (work / "draft.db").exists():
        raise ValueError("unexpected stores after configuration failure")


def recovery_case(run, family, cut, role):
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
        run("recover", markers=recovered)
        run("verify")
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
        if family == "report_cli":
            report_cli(worker, work)
        else:
            timeout = {"report": 20, "group": 15, "review": 15, "sqlite": 15}.get(family, 10)
            def run(stage, expected=0, markers=()):
                args = params[:2] if family == "sqlite" else params
                proc = subprocess.run([worker, stage, *args, work], capture_output=True, timeout=timeout)
                output = (proc.stdout + proc.stderr).decode(errors="replace")
                if proc.returncode != expected or any(m not in output for m in markers):
                    raise RuntimeError(f"{stage} returned {proc.returncode}, expected {expected} and {markers}\\n{output}")
                return output
            if family == "sqlite":
                sqlite_case(run, work, params[0], params[1], params[2] if len(params) > 2 else None)
            else:
                recovery_case(run, family, params[0], params[1] if len(params) > 1 else "")
    except BaseException:
        print(f"Evidence retained in {work}", file=sys.stderr)
        raise
    shutil.rmtree(work)


if __name__ == "__main__":
    main()
