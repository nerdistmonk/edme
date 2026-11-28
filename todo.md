# edme TODO

Handoff notes. Current release: 9.4 (`ec1b7f1c`, pushed to `origin/master`).

## Open items

- [ ] **Commit message for `b0c524f2` is incomplete.** It covers the background-job hang fix in `src/files.c`, but not the PID-reset and `noreturn` changes in `src/prototypes.h`. Pushed history was left untouched. Fix only if the user asks for a history rewrite.
- [ ] **Pipe-hang fix needs a real-terminal check.** Commit `13e10c2f` closes the sender's read end in `execute_command()` (`src/files.c`, ~1012-1016). It was verified only with a pty harness. Manual check: pipe a 40,000-line file into `true` from the Execute menu (M-\ toggles pipe mode). Expect "Piping failed", the buffer restored, and edme still responsive.

## Known limits (accepted, not planned)

- [ ] **`waitpid` has no EINTR retry.** The SIGTSTP handler is installed without `SA_RESTART`, so a suspend during a wait can interrupt it. The retry (`77cc558e`) was reverted (`14bc0e62`) at the user's request. Revisit if a stuck or zombie child is reported.
- [ ] **Reproduced ^C zombie is not representative.** It appeared only when SIGINT went to edme's PID alone. Real keyboard ^C signals the whole foreground process group and works.
- [ ] **No automated test suite in the repo.** The `regress.py` referenced in earlier notes is not on this machine. Testing has been manual or via ad hoc pty harnesses.

## Notes

- Build and release: run `./build_release` from the project root. It builds the `edme` target into `build/`.
- Key bindings are in `doc/sample.edmerc`. They are embedded as defaults in `CMakeLists.txt`.
- Commit and push only on explicit instruction (see CLAUDE.md).
