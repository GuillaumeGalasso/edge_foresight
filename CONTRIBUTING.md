# Contributing

## Coding rules

- C++20 for the application firmware, embedded subset (ADR-0007): no exceptions, no RTTI, no dynamic allocation, no recursion, errors returned as values.
- C for code contributed upstream to Zephyr, following the Zephyr coding guidelines.
- MISRA C++:2023 as a reference for the coding rules, without formal compliance.
- One header per port; no global mutable state outside `app` and `health`.
- Static analysis in CI (SYS-CON-020); SPDX header in every file (SYS-CON-015).

## Workflow

- One branch per change (`feat/…`, `fix/…`, `docs/…`, `ci/…`), merged by squash through a pull request.
- Commit messages follow Conventional Commits.
- The CI must be green before merge.
