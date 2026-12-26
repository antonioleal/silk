# TODO

## Features

- [x] **Changelog and security fixes for pending updates.** Show why a package
  has an update, not only that it has one. Slackware's `ChangeLog.txt` marks
  security fixes with `(* Security fix *)`.
  - Done: a yellow triangle with an exclamation mark before the name in the
    Updates list, a Changelog tab in the package information, and
    `silk changelog <package>`. The tray icon stays red for any update.
- [ ] **Warn when another package tool is running.** If `slackpkg`, `sbopkg` or
  `installpkg` is already running (slackpkg leaves a lock file in `/var/lock`),
  warn or refuse before starting a job. Two tools working at once can leave the
  package database inconsistent.
- [ ] **Dry-run summary for every tool.** slapt-get jobs get a simulation step;
  slackpkg and sbopkg jobs should also show a "this will do X" summary before
  they run.
- [ ] **Mirror status.** Show when the mirror was last refreshed, and warn if it
  is stale or unreachable, instead of only reporting a failed check.
- [x] **Taller activity bar.** The blue block that moves back and forth while a
  job runs (the gauge left of the status text, above the activity log) is too
  thin; make it a little taller.
  - Done: the bar is 12 px tall (Breeze draws it 6 px).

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
