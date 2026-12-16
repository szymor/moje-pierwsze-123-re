# What all tasks share

Labels and addresses as in [shell.md](shell.md). Base class 0x43bd50; load 0x43bea0; draw 0x43c240; mouse 0x43dae0.
The rules of each task are code of its own and are traced task by task (M4, M5).

## Progress (`ZADANIA.CFG`, 0x475c40, one value per task)

0 never opened, 1 opened (set on loading), 2 finished. No code stores more. Finishing sets 2 and goes to phase 999
**[disasm]**; 0 → 1 and the saved file **[oracle]**.

## Recordings that do not exist

A missing or empty `SEQ` is not an error: the figure keeps its last pose while the sound plays **[oracle]** (end of task 23,
mode B); in task 4 for `Z4DSL1` and `8n` too. All names in the EXE without a file **[data]**; some are never used: `DZ14L7`, `DZ20L9`,
`DZ22L2`, `DZ23L8`, `Z14_13C`, `Z14_13G5`, `Z14_13GA`, `Z18DLS2`, `Z18DLS5`, `Z19_8G`, `Z19DLS2`, `Z19DLS5`, `Z20_21`,
`Z20_8E`, `Z21_8C`, `Z21DLS2/4/8`, `Z22_8C`, `Z22DLS2/4/8`, `Z23DLS2/4/8`, `Z25DLS4`, `Z25LS226`. Two recordings are missing as well: `Z20DLS1` and `Z22L0`.

## Phase and step

A task is a state machine: phase at +0x38, step at +0x3c, examined on each drawing. Steps wait for 0x43d2f0, which says
that speech has ended, the animation has ended, and no full redraw is pending. Shared phases, all negative except one:

| Phase | What | Started by |
|---|---|---|
| −1 | Speak (animation and WAV), then return to the saved phase and step with the previous animation | 0x43d840 |
| −10 | The same, without putting the previous animation back | 0x43d610; with `DLICZn` 0x43d700, with `DENDn` 0x43d7a0 |
| −2 | Introduce buttons 1 and 2: each blinks (8 drawings on, 8 off) while its recording plays, then both are on | the task |
| −20 | Introduce button 3 the same way (tasks 21 and 22) | 0x43d4b0 |
| −3 | Play a list of 16-byte records: animation, WAV, first frame, last frame; ended by (0, 0, −1, −1) | the task |
| 999 | Finished: 30 s later, return to the menu by itself | the task |

For −1 the previous animation is kept as a pointer to its name (+0x4c). A speech has its name in one place, +0x50, so when one
speech follows another with no animation between, the two names are the same and the figure stays in the last pose of
the second **[disasm, oracle]** (task 16 after `DZ16L2`).

Phases 0 and up belong to the task. All buttons are off while −1 and −10 run and get their state back after.
Blinking counts drawings, so its speed depends on the computer; the port draws 60 times a second (plan, R12).

## Tool bar

| Command | Offset | In most tasks | In task 1 |
|---|---|---|---|
| 0x159 | +0x5e8 | Mode A (+0x600 = 1) | Comments spoken after three mistakes and after 60 s |
| 0x15a | +0x5ec | Mode B (+0x600 = 0) | Without them; the 30 s reminder repeats |
| 0x15b | +0x5f0 | Say the instruction again | `DZ1L1` or `DZ1L3` |
| 0x15c | +0x5f4 | Start this try again | |
| 0x15d | +0x5f8 | New numbers | 11 to 14 fruits ([Z01](../tasks/Z01.md)) |
| 0x15e | +0x5fc | Back to the last menu | |

Tasks 9 and 10 hide buttons 1 and 2. Resources 345–350, recordings `DLPP1`–`DLPP6`. Other pictures and recordings for
the first two, with the same commands: 0x180 and 0x181 in task 18, 0x177 and 0x178 in 19, 0x183 and 0x184 in 20. Tasks 21–24 have
pictures 0x179–0x17f and `DLP21_1`–`DLP21_6`; their third button means "ready" (21, 22) or is hidden (23, 24), and the fourth is never on.

Tasks 21–24 go on without end: nothing in them sets progress to 2 **[disasm]**, so they can never count as finished.

What the modes mean differs per task **[disasm, oracle]**: comments on mistakes (1), how the things are laid out (2, 3), choosing
the written number against counting (4, 5, 7), in any order against along a line (6), counting all against after ten were
taken away (8).

## Time and mouse

- One timer, 1 s. It counts at +0x604. In most tasks: at 30 s of the playing phase a first reminder, at 60 s a second one
  (mode A). Mouse messages set the count to 0. Tasks 7, 12, 13, 20 and 21–24 differ; in 12 and 13 the reminders can
  never come.
- A **right click stops** the current speech and its animation (except in phase −3), which lets the task go on at once
  (0x43dae0). Task 2 went from step 102 to 200 that way **[oracle]**.
- Esc leaves at any time. Command 0x15e and Esc return to the stop the task was opened from **[oracle]**.

## Drawing

The task's picture is 640×480 including the tool bar; the moving figure is one `SEQ` at (+0x2c, +0x30). Figures and
objects are drawn over the background picture; order per task.

There are two lists. Pictures of the first (+0x18) are drawn into the still scene, only on a full redraw (0x4246e0); those of
the second (+0xc: buttons, covers, arrows) on every drawing, before the figure (0x4245a0).
