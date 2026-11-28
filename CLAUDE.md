# ox

A C23 framework for 2D games. The design is in `docs/DESIGN.md`. Read it
before you change the architecture, and do not edit it unless the user asks.

## Commands

- `rake setup`: point git at `.githooks`. Run once per clone.
- `rake build`, `rake test`: debug build and tests.
- `rake sanitize`: tests under ASan and UBSan.
- `rake format`, `rake format:check`: clang-format.
- `rake lint`: clang-tidy, warnings are errors. It runs `lint:sources` and
  `lint:fixtures`.
- `rake lint:fixtures`: clang-tidy on each `test/fixtures/lint_fail/` file,
  with one result line for each file.
- `rake test:tools`: the minitest tests of the Ruby tools in `tools/test/`.
- `rake check`: all of the above. The commit hook and the Stop hook run it.
- `rake test:staged`: debug build, then only the suites of the staged files.
  `tools/hooks/test_selection.rb` maps each file to a suite. A file with no
  suite selects all tests.
- `build/debug/test/ox_test --list`: the names of the tests.
  `build/debug/test/ox_test <suite>|<suite>.<test>...`: run only these tests.
  `ctest --preset debug -R '^types\.'` does the same through CTest.

## Layout

- `include/`: public headers. `src/`: library code. `test/`: tests.
- `test/test_helper.h`, `test/test_helper.c`: the test helper (ADR 0014).
  `OX_TEST(name) { ... }` registers a test in a file of the `ox_test` target.
  `OX_CHECK`, `OX_CHECK_EQ` and `OX_CHECK_STR_EQ` record a failure, and the
  test continues. Each test is one CTest test, with a timeout of 10 s.
- `test/**/<module>_test.c`: the tests of one module. The path mirrors
  `include/`: `include/ox.h` maps to `test/ox_test.c`, and
  `include/ox/types.h` maps to `test/ox/types_test.c`. A suite is the tests of
  one file. Its name is the file name without `_test.c`, and the full name of
  a test is `<suite>.<test>`.
- `test/fixtures/`: fixtures. A fixture is an input with a known expected
  result, such as a file that must not compile. It is never per-test setup
  state.
- `test/fixtures/compile_fail/`: files that must not compile. A CTest builds
  each one and checks for the expected diagnostic. clang-tidy skips them.
- `test/fixtures/lint_fail/`: files that must not pass lint. `rake lint` runs
  clang-tidy on each one and checks for exactly one `custom-scalar-types`
  error.
- `test/fixtures/lint_pass/`: system macros and system headers that lint must
  accept.
- `test/fixtures/lint_system/`: a fake system header for the lint fixtures.
- `test/fixtures/test_helper/`: programs for the `test_helper.*` CTest tests,
  and their expected output in `expected/`.
- `tools/hooks/`: Ruby helpers shared by `.githooks/` and `.claude/hooks/`.
- `tools/test/`: minitest tests of `tools/`. The paths mirror `tools/`.

## Hooks

- `.githooks/pre-commit`: blocks `TODO-UPDATE-COMMENT` markers and unformatted
  staged C. When code or build files are staged, it refuses unstaged or
  untracked code. Then it runs `rake test:staged`, which stops at the first
  failure, and then `rake check`.
- `.claude/hooks/format.rb` (PostToolUse): formats each C file you edit.
- `.claude/hooks/verify.rb` (Stop, SubagentStop): runs `rake check` when code or
  build files are dirty and their content changed since the last pass.
- `.claude/hooks/git_guard.rb` (PreToolUse): denies destructive git commands and
  `--no-verify`; asks before `git commit` and `git push`.

## CI

- `.github/workflows/ci.yml` tests GCC 15 and 16, Clang 20 and 23, Apple Clang,
  clang-cl 20 and 23, and Emscripten. The reasons are in `docs/adr/0001`.
- The lint job pins clang-format and clang-tidy 23. Use the same major version
  on your computer, or the format check fails in CI.
- Run `actionlint` after you change a workflow.

## Communication

- Write all replies, docs, commit messages, and PR text in ASD-STE100
  Simplified Technical English: short sentences, one instruction per sentence,
  active voice, one meaning per word.
- Keep replies compact. Give the result first. Do not repeat the request or
  narrate steps.

## Rules

- Write tests first. Each change is verified by `rake check` before it is done.
- Use the types in `include/ox/types.h` (`docs/adr/0002`). `rake lint` rejects
  `int`, `size_t`, `uint32_t` and the other C names. `char`, `bool` and `void`
  are permitted.
- Never bypass hooks.

## Agent skills

### Issue tracker

GitHub Issues on pusewicz/ox, through the `gh` CLI. See
`docs/agents/issue-tracker.md`.

### Triage labels

The five default labels: needs-triage, needs-info, ready-for-agent,
ready-for-human, wontfix. See `docs/agents/triage-labels.md`.

### Domain docs

Single-context: `GLOSSARY.md` and `docs/adr/` at the repo root. See
`docs/agents/domain.md`.
