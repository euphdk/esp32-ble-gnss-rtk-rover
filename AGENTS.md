# AGENTS.md — ESP32 BLE RTK rover

## Project Overview

This project is PlatformIO and Arduino firmware for an ESP32 BLE GNSS RTK rover that works with SW Maps:

- The ESP32 forwards the receiver's NMEA and binary output to the phone over a BLE UART service.
- The ESP32 forwards the phone's RTCM corrections to the receiver UART without changes.
- The optional 128×64 SSD1306 OLED, or the built-in 72×40 OLED on one ESP32-C3 board, shows fix quality, UTC date and time, GST accuracy, correction staleness, and BLE connection notifications.
- The receiver computes the RTK solution. The current firmware does not change the receiver's position data. A feature can change it under the Stream Integrity rule.

The default target is the Seeed Studio XIAO ESP32-C6 with a Quectel LC29H(DA) and the OLED (`xiao-esp32-c6-lc29h-da-oled`).
ESP32-C3 SuperMini, ESP32-C3 with built-in 0.42-inch OLED (`esp32-c3-042-lc29h-da-oled`), and ESP32-S3 targets, and u-blox ZED-F9P receiver targets, remain supported. `platformio.ini` defines all environments.

Source layout:

- `src/main.cpp` — Arduino setup and loop, BLE GATT server, UART bridge, and FreeRTOS notify task.
- `src/nmea.cpp`, `include/nmea.h` — NMEA checksum, GGA, GST, and RMC parsing.
- `include/` — Hardware-independent logic as header code: BLE batching, RTCM buffering, receiver configuration, rover status, BLE name, and configuration constants.
- `src/oled.cpp`, `include/oled.h` — OLED output, compiled only with `ENABLE_OLED`.
- `test/host/` — Host tests for the hardware-independent logic.

## Architecture and Behavior Documentation

Read the relevant document in `docs/` before changing behavior, and update the documentation in the same change:

- `README.md` — Default hardware, wiring summary, build and upload, and SW Maps use.
- `docs/hardware.md` — Carrier photos, Grove Base ports, UART and I2C wiring, and alternative ESP32-S3 and ZED-F9P hardware.
- `docs/display.md` — OLED wiring, status labels, and failure behavior.
- `docs/receivers.md` — LC29H(DA) startup commands, GST, and ZED-F9P setup.
- `docs/ble-protocol.md` — GATT UUIDs, packet format, buffering, and retries.
- `docs/troubleshooting.md` — SW Maps connection setup, serial diagnostics, validation, and limitations.
- `docs/battery-power.md` — Grove Base battery supply, C3 charger and regulator plan, and safety checks.
- `docs/development.md` — All build environments, serial ports, and host tests.
- `docs/tilt-sensor.md` — Research only, not implemented: tilt sensor options, tilt message format for apps, and open decisions.
- `TODO.md` — Open receiver work, such as LC29H(DA) GST firmware.

## Commands

Run verification after every change:

```sh
make test                      # Compile and run the host tests (test/host/run.sh) with -Wall -Wextra -Werror
make build                     # Build the default environment (xiao-esp32-c6-lc29h-da-oled)
make build ENV=<env>           # Build another PlatformIO environment
make upload PORT=<port>        # Upload to a connected board (hardware check only)
make monitor PORT=<port>       # Open the serial console at 115200 baud (hardware check only)
```

`make test` needs a C++17 compiler. `make build` needs PlatformIO Core.
The host tests do not compile or emulate the ESP32 BLE stack or the OLED hardware.
If a change affects other environments, build each affected environment. Examples are changes to `platformio.ini`, pins, receiver selection, OLED code, and BLE code.
Uploads, the serial monitor, and checks with a receiver, the OLED, SW Maps, or NTRIP corrections need hardware. Only do these when the user connects the hardware and agrees. Otherwise, record them as pending.

## Engineering Rules

- **Simplicity & Control Flow:** Write top-to-bottom code with named phases and early returns. Keep call sites thin and share small helpers instead of duplicating logic.
- **No Speculative Code:** Every field, parameter, constant, and return value must have a producer and a consumer in the same change. Do not add build flags, environments, or configuration options without a user.
- **Stream Integrity:** The current firmware forwards receiver output and RTCM corrections byte for byte, and parses a copy for status and display. This is the default, not a fixed limit. A feature can add, change, or remove data in either stream when it needs to. Examples are an extra NMEA sentence or a tilt-compensated position. Make each change on purpose. Insert or replace data only at complete sentence or message boundaries. Keep NMEA checksums valid, and do not break binary receiver messages. Keep related fields consistent, for example the GST accuracy for a changed position. Record the change and its reason in `docs/ble-protocol.md` or the feature document.
- **Boundary Validation:** Validate external input once where it enters: receiver UART data, BLE writes, and build flags. Unsupported build flag values must fail compilation.
- **Receiver Commands:** Send only receiver commands that vendor documentation or a hardware test verifies. Do not guess commands. Record each command and its source in `docs/receivers.md`.
- **Concurrency & Real Time:** Protect state that BLE callbacks, FreeRTOS tasks, and `loop()` share with `sharedMux`. Keep critical sections and BLE callbacks short. Do not block, log, or use heap allocation in a BLE callback. Use unsigned subtraction for `millis()` intervals so that wraparound is safe.
- **Memory:** Use fixed-size buffers and check bounds and short writes. Do not use heap allocation in the data path. Check flash and RAM use on the 4 MB targets after a change that adds code or data.
- **Resource Lifecycle:** `setup()` creates the UART, BLE, and OLED resources once. Whoever creates a resource owns it.
- **Testing:** Put logic in hardware-independent code in `include/` or `src/nmea.cpp`, and test it with the host tests. A template parameter or interface at a hardware boundary is permitted. Examples of boundaries are the UART, the BLE sender, I2C, and the clock. A test can replace such a boundary with a hand-written fake. Production code must supply the real implementation. Do not add a default argument or an optional parameter that only tests change. Do not add functional code that exists only for tests. Examples are a test-only method, member, hook, flag, or branch. If a test needs such code, change the test. A fake must obey the contract of the real implementation, for example a UART that makes short writes or a BLE sender that rejects a notification. Do not change production code to accept a result that only a fake can return.
- **Target Parity:** A change to shared behavior must work on all environments in `platformio.ini`. Record a difference between boards or receivers, and its reason, in `docs/development.md` or `docs/hardware.md`.
- **Documentation Style:** Use ASD-STE100 Simplified Technical English (`ste-writing` skill) for prose and documentation.

## Agents

The project agents are in `.opencode/agents/`:

- `@manager` is a primary agent. It controls an issue, or a parent issue and its sub-issues, from the worktrees to the merged PRs and the cleanup. It delegates to the other agents and owns Git and GitHub.
- `@planner` makes an implementation plan in the shape of the work-item template. It is read-only.
- The builders implement the change, write and run the tests, and report the verification. They do not commit, push, or change issues and PRs. Choose the builder by complexity:
  - `@builder-low` (Haiku): mechanical changes with no behavior change, such as renames, moves, path updates, and text corrections.
  - `@builder-mid` (Sonnet): LOW or MEDIUM complexity in one area.
  - `@builder-high` (Opus): HIGH complexity, such as changes across modules or board targets, FreeRTOS concurrency, BLE lifecycle, or BLE, NMEA, and RTCM protocol contracts.
- `@reviewer` reviews a change against its issue and the Engineering Rules with the `code-review` skill. It is read-only.
- `@researcher` finds evidence from specifications, documentation, source code, and the web. It is read-only.

The primary agent controls the work and owns all Git and GitHub operations.
Delegate when a specialist is better for the work. Do not delegate trivial work only to follow a process.
Use `@planner` for unclear scope, design decisions, or work that has many steps.
Send `@reviewer` the worktree, the base commit, the issue, and the builder's verification report.
Keep the review scope the same as the change.

Subagents do not ask the user questions. They return questions, decisions, and blockers to the primary agent.
The primary agent resolves them within the task scope, or asks the user with the question tool.
Do not ask the user to confirm routine next steps.

Git rules:

- Commit, push, and open PRs only in the Issue-to-PR Workflow below.
- In other work, do not run Git mutations. After a change, give a suggested commit message for the uncommitted changes.

In the Issue-to-PR Workflow, the primary agent does steps 1–4 and 9–13.
`@manager` also merges the PR under Manager Merge Authority and does the Post-Merge Cleanup.
A builder does steps 5–8 in the task worktree.
Before step 9, use `@reviewer` for changes that are not trivial.

## Work Tracking

Use GitHub issues and PRs to track planned work, progress, and verification. Keep design decisions and behavior in `docs/`.

- Use the [work item template](.github/ISSUE_TEMPLATE/work-item.md) for new issues. Record the goal, scope, design links, expected files or components, dependencies, and acceptance criteria. For substantial work, group tasks by parent issue or milestone. Record complexity when it helps plan the work.
- Assign one or more labels to each new issue, for example `bug`, `enhancement`, `documentation`, or `accessibility`. Use only labels that exist in the repository. Run `gh label list` to see them. Use `gh issue create --label <name>`, or `gh issue edit <issue> --add-label <name>` for an existing issue. If no label applies, ask the user before you create a new label.
- Use the [PR template](.github/pull_request_template.md), even when you supply the body through the CLI. Link the issue and record scope changes, design decisions, and dated verification results. List failed, skipped, and pending checks separately.
- Record progress and blockers on the issue or its linked draft PR. Use `Closes #<issue>` for a PR that completes the issue. If work remains or required checks have not passed, keep the issue open and use `Refs #<issue>`.

## GitHub Issue-to-PR Workflow

An issue-fix request, such as "Fix issue #34", triggers the complete workflow below by default.
The user does not need to request a pull request separately.
This request authorizes a task branch, commits, a push to that branch, and PR creation.
Do not ask for separate approval unless the user sets a restriction.
Explicit restrictions, such as "do not commit", "local changes only", or "no PR", override this default.
For requests that do not ask for an issue fix or this workflow, do not assume permission to commit or push.
Create the task branch before editing files. Do not leave a completed issue fix uncommitted unless the user requests it.
Link the task branch to the issue immediately to show that work has started.
Commit and push the task branch as work progresses. Record progress on the issue before a PR exists.
Open a draft PR only after the implementation is complete and local checks give you confidence that CI will pass.
Do not open a placeholder PR. Keep the PR in draft until required checks pass and the final diff review is complete.
Wait for verification to finish before the final handoff. If a step is blocked, report the blocker and the remaining steps.

1. Load the `gh-cli` skill. Read the issue with `gh issue view` and check for an existing task PR.
   Check linked branches with `gh issue develop <issue> --list` to avoid duplicate work.
2. Check `git status`, recent commits, and `git worktree list`. Identify existing user changes and active task worktrees.
3. Fetch the newest `main` from `origin` before creating the task branch.
   Run `git fetch origin refs/heads/main:refs/remotes/origin/main`, then `git rev-parse refs/remotes/origin/main`.
   Record the returned commit as the task's base.
   If the fetch fails, stop and report the blocker. Do not use a stale local branch or cached remote reference.
4. Create a separate worktree and a new branch from that exact base commit.
   Use a unique branch and path for each task, including an agent or session suffix.
   For example: `git worktree add -b fix/33-gst-freshness-agent-a ../esp32-ble-gnss-rtk-rover-33-agent-a <base-commit>`.
   Verify that the new worktree's `HEAD` matches the recorded base before editing files.
   Before editing, create the matching remote branch and link it to the issue.
   Use `gh api graphql` with GitHub's `createLinkedBranch` mutation.
   Set `issueId` to the issue's node ID, `name` to the task branch, and `oid` to the recorded base commit.
   This creates the linked branch without a file change or an empty commit.
   Verify the link with `gh issue develop <issue> --list`.
   Confirm that the branch appears in the issue's Development section. Report the branch and issue URL.
   If branch creation or linking fails, stop and report the blocker before implementation.
   Do not use the current checkout or local `main` as the starting point.
   Do not reuse another agent's branch or worktree.
   Run all task edits, tests, staging, and commits in the task worktree.
   Leave the original checkout and other worktrees unchanged.
5. Read the relevant design documents and code. Treat review findings and proposed fixes as claims to verify.
6. Reproduce a defect with a failing regression test before fixing it.
7. Make the smallest complete fix. Update tests and behavior documentation in the same change.
8. Run focused tests, then `make test`, `make build`, and `git diff --check`.
   Build each other PlatformIO environment that the change affects with `make build ENV=<env>`.
   Report hardware checks as skipped or pending, not passed. Check the results against the issue's acceptance criteria.
   CI runs `make test` again on the PR, and builds each environment in `platformio.ini`.
9. Inspect the final diff. Stage only task files and leave unrelated user changes unchanged.
   Commit the changes. Use a one-line, lowercase Conventional Commit message without a scope.
   For example: `fix: keep gst accuracy fresh after ble reconnect`.
10. Fetch `origin/main` again before the final push.
    If it has advanced, merge the fetched commit into the task branch and repeat verification before the push.
    Resolve conflicts without removing another task's changes.
    If the correct resolution is unclear, stop and ask the user.
11. Push only the task branch.
    If a PR exists, update it instead of opening another one.
    If no PR exists, open a draft after implementation is complete and local checks indicate that CI will pass.
    Use `gh pr create --draft --base main --head <task-branch>`.
    If local checks do not give you that confidence, record the blocker on the issue and wait to open the PR.
    Use the PR template. Include the issue link, a short change summary, verification results, and any verification limits.
    Verify the PR base, head, and draft status. Report its URL.
    The CI workflow (`.github/workflows/ci.yml`) is the required check on the PR.
12. Mark the PR ready with `gh pr ready <number>` only after required checks pass and the final diff review is complete.
    If a required check fails or is blocked, keep the PR in draft and report the blocker.
13. Verify the PR base, head, file list, and ready status.
    Report the PR URL, commit, test results, task worktree path, and remaining local changes.

### Manager Merge Authority

When `@manager` runs this workflow, it can merge the task PR without separate approval.
An explicit user restriction, such as "do not merge", overrides this permission.
Other agents must not merge a PR without explicit authorization.

`@manager` merges a PR only when all of these conditions are true:

- The PR head contains the newest `origin/main`, and the CI workflow passed on that head. The CI log shows that the host tests and the environment builds ran. CI does not run for a PR that changes only documentation (`**.md`, `docs/**`, `.opencode/**`). For such a PR, `git diff --check` must pass on that head instead.
- The checks ran the tests that the change affects. A check that skipped or ignored these tests does not count.
- Each hardware check in the acceptance criteria has a result from the user. A pending hardware check blocks the merge.
- `@reviewer` approved the final change. A trivial change does not need a review.
- The PR body records the verification, the skipped checks, and the design decisions.
- The PR is ready for review (step 12).

Use `gh pr merge <number> --merge`. Do not use `--admin`, and do not bypass a failed or pending check.
After the merge, verify that the PR is merged and that the linked issue is closed.
If a condition is not true, keep the PR open and report the blocker.

### Post-Merge Cleanup

When the user writes `merged` for the current task, treat it as authorization to clean up that task.
When `@manager` merges a task PR, the merge authorizes the cleanup of that task.
Do not ask for a separate cleanup request.

1. Verify that the task PR is merged. Check the task worktree for uncommitted and untracked files.
   If the PR is not merged or the worktree contains user changes, stop and report the blocker.
2. Fetch `origin/main` and verify that it contains the task changes.
   Squash merges can change commit IDs. Compare the merged changes before deleting a branch that Git reports as unmerged.
3. Move the session to the original checkout before removing the task worktree.
4. Remove only the current task worktree and its local and remote branches.
   Skip a branch if it is already deleted. Do not change other task worktrees or branches.
5. Report the cleanup result and any remaining blocker.

### Parallel Agent Safety

- Each independent task must have its own worktree and branch. Worktrees isolate files and indexes, but share Git references.
- Never switch, reset, stash, clean, or delete another agent's worktree or branch.
- Do not share build output directories, temporary files, or test binaries between tasks.
- Only one task can upload to or monitor a board at a time. Do not use a serial port that another task uses.
- Check for an existing issue assignment or task PR before starting duplicate work. Coordinate overlapping tasks before editing.
- Keep the task worktree for review until cleanup is authorized. The user's `merged` message, or a merge by `@manager`, authorizes the post-merge cleanup above.

Do not force-push, rewrite history, or discard user changes without explicit authorization.
Do not merge a PR without explicit authorization, except as `@manager` under Manager Merge Authority.
