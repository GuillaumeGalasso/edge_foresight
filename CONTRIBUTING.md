# Contributing

## Coding rules

- C11 for the core, no dynamic allocation, no recursion, fixed-width types, explicit error returns.
- One header per port; no global mutable state outside `app` and `health`.
- Static analysis in CI (SYS-CON-020); SPDX header in every file (SYS-CON-015).

## Workflow

- One branch per change (`feat/…`, `fix/…`, `docs/…`, `ci/…`), merged by squash through a pull request.
- Commit messages follow Conventional Commits.
- The CI must be green before merge.
