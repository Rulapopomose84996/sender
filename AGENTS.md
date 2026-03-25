# AGENTS.md

## Purpose

This repository contains an AF_XDP radar IQ sender demo and its supporting documentation.

Agents working in this repo should optimize for:

- correctness before speed
- reproducible verification
- clear current-vs-archived documentation boundaries
- minimal, targeted changes that preserve the existing project direction

## Current Project Focus

The single-port phase is already closed as an archived stage.

The current active direction is:

- three-port concurrent sending
- target `6 Gbps` per port
- real links to a server on the far end
- sender-side performance testing first

If code, docs, or plans conflict with the current active direction, prefer:

1. [`docs/当前状态总览.md`](/home/klein/WorkSpace/sender/docs/当前状态总览.md)
2. [`task_plan.md`](/home/klein/WorkSpace/sender/task_plan.md)
3. verified runtime evidence and baseline docs

## Source Of Truth

Use this document hierarchy when updating or interpreting project state:

1. `docs/当前状态总览.md`
Current status, active phase, next-step execution entry.

2. `docs/runtime.md`
Build and runtime instructions, command patterns, operational boundaries.

3. `docs/baselines/*.md`
Host facts, evidence, measured results, and environment-specific constraints.

4. `docs/归档/*.md`
Archived designs, archived plans, historical summaries, and superseded decision context.

5. `README.md`
Navigation only. It should stay concise and should not become the evidence store.

## Documentation Rules

- Keep current-state documents small, direct, and action-oriented.
- Do not let archived plans or archived designs continue acting as active execution docs.
- Unless the user gives an explicit and direct instruction to do so, do not refactor, consolidate, rename, move, or delete documents under `/home/klein/WorkSpace/sender/docs/`.
- The only exception to the previous rule is `/home/klein/WorkSpace/sender/docs/归档/`, where archive maintenance is allowed when it is explicitly relevant.
- If a document is outdated, superseded, or explicitly marked `Archived` or `archived`, summarize its still-useful conclusions and move or consolidate it into `/home/klein/WorkSpace/sender/docs/归档/` as soon as practical.
- After archiving, update active entry docs so they point to the right replacement instead of leaving ambiguous references.
- Do not duplicate long evidence blocks across multiple current docs. Put facts/evidence in baseline or archive docs, then link to them.
- `README.md` should remain a navigation entry, not a running project diary.
- `docs/runtime.md` should explain how to run, not decide whether a milestone is complete.
- `docs/当前状态总览.md` is the primary place for phase status, current risks, and the next execution target.

## Planning Rules

- For multi-step work, keep `task_plan.md`, `findings.md`, and `progress.md` aligned with the active phase.
- When a phase is closed, compress planning files instead of letting stale history dominate the top of the file.
- New work should not continue appending into an obviously finished plan without re-framing the goal.
- Preserve useful historical context by summarizing it into archive docs rather than keeping planning files bloated.

## Implementation Rules

- Prefer small, reviewable changes over broad refactors.
- Preserve the existing single-port path unless the task explicitly replaces it.
- Keep new runtime behavior observable through explicit logs, counters, or docs.
- Avoid introducing fallback behavior that hides failures unless the task explicitly calls for it.
- Do not silently change performance claims, measurement wording, or status labels without updating the matching docs.

## Verification Rules

- Do not claim completion without fresh verification evidence.
- Run the narrowest meaningful verification for the change, and report what was actually run.
- For doc-only changes, at minimum verify formatting integrity and cross-file consistency.
- For behavior changes, verify with the relevant build/test/runtime command before claiming success.
- If something could not be verified, say that directly.

## Safety Rules

- Never revert user work unless explicitly asked.
- Treat uncommitted changes in the worktree as intentional unless proven otherwise.
- If you encounter conflicting edits in active files, stop and reconcile carefully instead of overwriting them blindly.
- Keep destructive git operations off-limits unless the user explicitly requests them.

## Preferred Workflow

1. Read the current status docs before making assumptions.
2. Check whether the target file is active or archived.
3. Make the smallest change that resolves the task.
4. Update adjacent docs if the change alters status, runtime, or evidence wording.
5. Verify the result.
6. Report outcome, verification, and any remaining gap.

## Archive Trigger Checklist

Archive or summarize into `docs/归档/` when any of these are true:

- the document is marked `Archived` or `archived`
- the document describes a phase that is already closed
- the document has been superseded by a newer status/plan/design doc
- the document is still useful for history, but no longer useful as the current execution entry
- the document causes confusion between "what is current" and "what already happened"

## Writing Style

- Prefer concise, high-signal Chinese documentation for project status and execution guidance.
- Keep technical terms, commands, file paths, and counters exact.
- Make phase boundaries explicit.
- When summarizing archived material, preserve key decisions, key evidence, and why the phase ended.
