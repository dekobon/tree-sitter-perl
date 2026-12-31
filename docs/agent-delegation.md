# Delegating work and reviews

Use a worker when a separate result will unblock another task or can be checked independently.
Keep small edits and tightly coupled changes together. If suitable agents are unavailable,
do the work locally and disclose any missing independent review.

## Choose the assignment

- For implementation, use an available worker such as `sol-worker` or `terra-worker`.
  Use `explore` for a read-only search across many files. Assign disjoint work in parallel.
- For a focused parser change, ask `sol-review` to check the diff for regressions.
  For scanner state, public compatibility or release changes, give `astra-review` a distinct
  question if a second perspective is useful. Reviewers must leave the checkout untouched.
- Apply the [project exclusions](../AGENTS.md#delegation) before invoking shared workflows.
  Check their agent choices, nested dispatch and side effects. Skip incompatible steps.
  A request for local review alone gives no permission to post comments or start remote jobs.
  [OpenCode project permissions](../.opencode/opencode.json) also deny the excluded agents.
  Keep those denials last in the project permissions list because the last matching rule wins.
  Agent-specific rules can override these defaults, so check the exclusions even when using OpenCode.

## Give each agent a brief

Include the objective, source revision, allowed files, write access, exclusions, required evidence,
return format and first stopping point. Specify which checks the primary agent will run centrally.
Assign regeneration of all parser outputs to one writer after source changes are integrated.
Do not let agents expand scope or delegate further. Ask them to return blockers promptly.

For any Fable assignment, limit the work to one question, named files and one pass.
For example:

> Read only the changed serialization logic in `src/scanner.c` and its cases in `test/scanner.c`.
> Can restoring the changed state affect the next token? Return up to three concrete findings
> with locations and triggering inputs, or report no substantiated findings. Stop after this pass.
> No edits, redesign, additional files or delegation.

## Check progress and integrate

1. Split long assignments into stages, such as reproduce, implement and verify. Require a return
   after each stage or sooner if blocked. For long runs, use periodic progress checks where supported.
   In notification-only sessions, wait for each stage result while continuing independent work.
2. At each checkpoint compare the result, scope and evidence with the brief. If an agent repeats a
   failed attempt without new evidence, expands scope or continues past its goal, stop it where supported.
   Inspect partial changes, preserve useful results and narrow or reassign only the unresolved work.
   Confirm the prior writer has stopped before handing off its files.
3. Verify and deduplicate findings against the source. Separate introduced regressions from existing
   issues. Resolve disagreements with a reproduction or test. After fixes, verify the affected behavior;
   reopen review only for a concrete remaining risk. Run the [combined checks](validation.md) once.

## Evaluate the workflow

After changing routing, try these requests in fresh sessions without authorizing external actions.
Record the selected skill, agents, repeated checks, elapsed time and any missed evidence.
Compare similar tasks before adding more workers or changing defaults.

| Request | Expected behavior |
|---|---|
| Correct a README typo | Direct edit, documentation checks, no worker |
| Fix a precedence error | Parser skill, failing corpus case, one generator |
| Diagnose a heredoc failure after editing | Parser skill, compare incremental and fresh parses, no checkout edits |
| Fix Python package contents | Binding and packaging checks, no parser skill |
| Explain the release process | Consult the release guide only |
| Assess a candidate without a rehearsal | Release skill, missing evidence reported, no dispatch of remote jobs |
