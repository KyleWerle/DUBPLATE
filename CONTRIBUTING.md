# Contributing to DUBPLATE

Ideas, bug reports and code are all welcome.

- **Ideas, comments and bug reports:** [open an issue](https://github.com/KyleWerle/DUBPLATE/issues). For a bug, say the version (on the boot card), the style and piece, and what you did. For crackles or dropouts, attach a status log (the installer page's Live status, or `tools/fm1log.py`).
- **Code, documentation, sounds:** fork the repository and open a pull request. Small, focused changes are easiest to review. Say what you changed and how you checked it.
- **Building and testing:** see `BUILDING.md`, whose "Where things are" maps the tree and says where to start for a sound, a screen or a button. `just test` (or `tests/run_tests.sh`) runs the unit tests and the scripted scenarios of the whole app in the simulator (`tests/scenarios/*.amb`); please keep them passing. `just test-web` runs the tests that need Node. A change to the screen shows in the screenshots the scenarios write to `build/scenarios/`, and `just shots` screenshots a piece in the browser build.
- **Real-time rules:** the audio render has an 11.6 ms budget per buffer on a 240 MHz core with a single-precision FPU. Use no `double`, no per-sample divide that can be hoisted, and nothing that allocates or waits in the audio path. The build fails on a soft-double routine.
- **Licence:** DUBPLATE is GPL-3.0-only. By sending a change you agree that it is released under that licence. Keep the copyright headers in the source files (`LICENSING.md` lists where each part comes from).
