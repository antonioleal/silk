# TODO

## Features

- [ ] **Changelog and security fixes for pending updates.** Show why a package
  has an update, not only that it has one. Slackware's `ChangeLog.txt` marks
  security fixes with `(* Security fix *)`.
  - Show the changelog entry when an update is selected.
  - Add a "security" mark in the Updates list.
  - Optionally turn the tray icon red only for security fixes.
- [ ] **Warn when another package tool is running.** If `slackpkg`, `sbopkg` or
  `installpkg` is already running (slackpkg leaves a lock file in `/var/lock`),
  warn or refuse before starting a job. Two tools working at once can leave the
  package database inconsistent.
- [ ] **Dry-run summary for every tool.** slapt-get jobs get a simulation step;
  slackpkg and sbopkg jobs should also show a "this will do X" summary before
  they run.
- [ ] **Mirror status.** Show when the mirror was last refreshed, and warn if it
  is stale or unreachable, instead of only reporting a failed check.

## Code health

- [ ] **Split `src/gui.cpp`** (about half the program). Move the merge dialog,
  package-info dialog, tray, job queue and preferences into their own files.
- [ ] **Tests for the root helper's checks.** Today only the parsers are tested.
  Cover the allowed actions (`buildPlan`), `isCheckAction`, the `.new` path
  validation and `allowedEnv`.
- [ ] **Private temporary files.** The merge, edit and config-check temporary
  files are created in `/tmp` (with mkstemp). Use `$XDG_RUNTIME_DIR` when it is
  set.

## Reach

- [ ] **Translations.** Make the interface text translatable with gettext
  (`_()`). There are none yet, so all text is English only.
