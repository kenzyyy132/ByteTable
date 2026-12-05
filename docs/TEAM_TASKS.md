# Team tasks (M1, M2, M3)

Each member does this work on their **own GitHub account, on their own branch, with their own
commits**, and opens a pull request into `main`. Nobody commits on someone else's behalf.

## Getting started (everyone)

1. Accept the collaborator invitation for the private repository (e-mail or github.com → Notifications).
2. Clone and build (Ubuntu or WSL, packages listed in README "Prerequisites"):
   ```bash
   git clone https://github.com/kenzyyy132/ByteTable.git && cd ByteTable
   make && make test        # expect 0 warnings, 177/177 unit, 24/24 integration
   ```
3. Work on a branch: `git switch -c m1-csv-tests` (use your own name), commit, `git push -u origin HEAD`,
   then open a pull request on GitHub. Ask a teammate to review it; merge only after review.
4. Every bug you fix gets a regression test in the same pull request.
5. After studying each module, add your own questions and answers to `docs/VIVA_PREPARATION.md`.

## M1: CSV and validation

- Run `make test` on your own machine; add the date, machine and result to `docs/TEST_RESULTS.md`.
- Add CSV edge-case tests (in `tests/test_csv.c` or `tests/integration.sh`): 256 and 257 columns
  through the CLI, a very long line, fields that contain only quotes.
- Review `src/csv.c` and `src/validate.c`: open a pull request (or GitHub review comments) with
  what you checked and anything unclear.

## M2: binary format and memory safety

- Run `valgrind --leak-check=full ./build/run_tests` and record the result in `docs/TEST_RESULTS.md`.
- Add a fuzz-style reader test: flip each byte of a valid .btbl file in turn; the reader must
  return an error or a valid table, never crash (run it under `make sanitize` too).
- Review `src/btbl_writer.c`, `src/btbl_reader.c` and `src/io_util.c` in a pull request.

## M3: GUI and release checks

- Do the hand checks in `docs/MANUAL_GUI_CHECKLIST.md`: file dialogs, drag and drop, mouse resizing,
  maximize/restore, Tab focus, and the rows marked AUTO. Write PASS / FAIL with what you saw.
- Do a clean-clone build on your own machine and record it in `docs/TEST_RESULTS.md`.
- Review `gui/` in a pull request.
