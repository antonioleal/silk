# TODO

## Features

- [x] **Changelog and security fixes for pending updates.** Show why a package
  has an update, not only that it has one. Slackware's `ChangeLog.txt` marks
  security fixes with `(* Security fix *)`.
  - Done: a yellow triangle with an exclamation mark before the name in the
    Updates list, a Changelog tab in the package information, and
    `silk changelog <package>`. The tray icon stays red for any update.
- [x] **Warn when another package tool is running.** If `slackpkg`, `sbopkg` or
  `installpkg` is already running (slackpkg leaves a lock file in `/var/lock`),
  warn or refuse before starting a job. Two tools working at once can leave the
  package database inconsistent.
  - Done: before a batch Silk lists the tools running outside it and stale
    slackpkg locks, and asks Cancel / Run anyway; background checks wait an
    hour; the terminal commands stop unless `--force`.
- [x] **Mirror status.** Show when the mirror was last refreshed, and warn if it
  is stale or unreachable, instead of only reporting a failed check.
  - Done: a line at the right of the status bar ("Data refreshed 2 hours ago", or
    "Mirror status: N warnings" in amber) with each tool's mirror, refresh time
    and newest ChangeLog date in its tooltip. Warns about unreachable mirrors
    (from the refresh output), data older than 7 days, and a Slackware mirror
    behind another source of the same release. No network: only what the
    tools downloaded.
- [x] **Only one Silk at a time.** When Silk is started while another Silk
  is already running, show a warning and quit. Today nothing prevents two
  (for example the tray one started at login and a second from the menu).
  - Done: one Silk window per user (a lock file next to the activity log,
    released by the kernel when Silk ends, even after a crash). A second one
    warns and quits; at login it quits quietly. Terminal commands are not
    affected.
- [x] **Parallel builds (MAKEFLAGS) in Preferences.** A File > Preferences
  setting for the number of parallel build jobs (`MAKEFLAGS=-jN`) used when
  sbopkg or slapt-src build packages, overriding both the system environment
  and the tool's `.conf` file.
  - Notes: the root helper starts commands with a clean environment and only
    accepts proxy variables from the GUI (`allowedEnv` in `src/helper.cpp`), so
    MAKEFLAGS must be added there, with its value checked (`-j` and a number
    only). `/etc/sbopkg/sbopkg.conf` exports its own `MAKEFLAGS` (here `-j17`)
    after the environment is read, so overriding the `.conf` value needs more
    than an environment variable. We never override MAKEFLAGS that are
    set in a .conf file.
  - Done: Preferences > Building, "Parallel build jobs (MAKEFLAGS=-jN)",
    saved as `MakeJobs`. The GUI sends it to the helper (which accepts only
    `-jN`, N 1-256); the terminal mode sets it as root or passes it to sudo. A
    `.conf` value wins (sbopkg reads its file after the environment).
- [x] **Taller activity bar.** The blue block that moves back and forth while a
  job runs (the gauge left of the status text, above the activity log) is too
  thin; make it a little taller.
  - Done: the bar is 12 px tall (Breeze draws it 6 px).
- [x] **Ordered build.** When several SlackBuilds are selected (e.g. A needs B,
  B needs C and D), build them in dependency order, not in the list's order.
  - Done: `buildOrder` (slackbuilds.h) sorts the selected packages together
    with the dependencies Silk adds, so each comes after everything it needs,
    also through packages not selected (A, B, C, D -> C, D, B, A). Unrelated
    packages keep the list's order; circles do not hang. The confirmation
    lists them in build order, and each SlackBuild tool builds them in one
    job. Tools still run one after the other in the Preferences order.
- [x] **Hold or ignore an update.** Today a package can only be kept back by
  editing each tool's blacklist in Tool configuration (F3). Right-click an
  update, "Don't update this package", writes the right entry for its tool
  (slackpkg's `blacklist`, slapt-get's `EXCLUDE=`, sbopkg's blacklist); a
  "Held" filter lists them and releases them again.
  To re-analyse: Right-Click is already used. How it could be done.
  - Done: buttons instead of the right-click (which keeps opening the package
    information), on the Slackware, Updates, Search and Installed tabs. "Hold selected"
    adds the ticked packages to Silk's own list (`~/.config/silk-held`, by
    name, any tool, slapt-src and installed packages included): Silk no
    longer offers or upgrades them. A row of slackpkg, slapt-get or sbopkg
    also goes into that tool's list (a Slackware tab row into both
    slackpkg's and slapt-get's), through the helper with a backup
    (slackpkg: a line with the name; slapt-get: `^name$` in `EXCLUDE=`;
    sbopkg: `^name-[^-]*-[^-]*-[^-]*$`, since sbopkg's `grep -v` would also
    hide names containing a plain name), so the terminal follows it too.
    "Held..." lists every held package and where (also plain names already
    in the tools' lists) and releases the ticked ones from all lists.
    Terminal mode `update` leaves them out of sbopkg's upgrade and warns that
    the other tools upgrade all they offer. `holds.h`, with tests.
- [x] **Disk space check before a batch.** Nothing checks free space today.
  Before a batch starts, warn when the space where the packages go or where
  SlackBuilds are built (e.g. `/tmp/SBo`) is low, so a long build does not
  fail after an hour because the disk filled up.
  - Done: before a batch (window: Install/Upgrade selected, before the
    confirmation; terminal: update, install, build), Silk checks the file
    systems the tools write to, from their configuration files: downloads
    (slackpkg `TEMP`, slapt-get `WORKINGDIR`), build directories (sbopkg
    `TMP`, slapt-src `BUILDDIR`), sbopkg's sources and packages, `/tmp` for
    slapt-src's packages, and `/`. Each file system once; 5 GB advised where
    SlackBuilds are built, 1 GB elsewhere (free space as root). The window
    asks Cancel / Start anyway; the terminal asks, `-y`/`--force` go on, no
    terminal stops. `caches.h` (`batchDirs`, `lowSpace`), with tests.
- [x] **Unused SlackBuild dependencies.** When a SlackBuild package is removed,
  offer the SlackBuild packages that were only there for it. Slackware
  records neither dependencies nor why a package was installed, so this
  works from the removal, not from the whole system.
  - Candidates: the removed package's dependencies from REQUIRES (slapt-src
    or sbopkg data, directly and through others) that are installed with the
    `_SBo` tag (never Slackware's own), that no other installed package
    requires (reverse lookup, `revdeps.h`), and whose shared libraries no
    other installed program uses (the removal's library check). Repeated
    down the tree: removing X may free Y.
  - Shown in the confirmation as unticked lines, e.g. `libfoo  (sbopkg, no
    longer needed)`: nothing extra is removed unless ticked.
  - Limits (in the help): build-time-only dependencies are not told apart
    (needed again at the next upgrade); `%README%` optional ones are never
    offered; a dependency may also be used directly (hence unticked).
  - Done: `revdeps.h`
    `unusedDependencies()` follows REQUIRES (slapt-src's cache or sbopkg's
    repository) from the removed packages, keeps installed `_SBo` ones, and
    drops, until nothing changes, those another installed package requires
    (any data in the index) or whose libraries an installed program uses
    (`libraryUsers`); a library used by another candidate counts as needed
    by it. Confirmation: unticked italic lines; a ticked one needed by an
    unticked one stays ("Kept: ...", `unusedToRemove()`). Terminal `silk r`
    lists them and the command to remove them, removes nothing extra.
- [ ] **Package History.** Present a list of package history by time. What
    was installed and when. Maybe what was removed and is no longer
    in the system?

## Code health

- [x] **Split `src/gui.cpp`** (about half the program). Move the merge dialog,
  package-info dialog, tray, job queue and preferences into their own files.
  - Done: the graphical interface is in `src/gui/`: the main window in
    `frame.h`/`frame.cpp`, its tabs, job queue and installing/removing in
    `frame_pages.cpp`, `frame_jobs.cpp` and `frame_apply.cpp`, each dialog in
    its own file, the shared helpers in `guiutil.h`/`.cpp` and the package
    lists in `pkglist.h`/`.cpp`.
- [x] **Tests for the root helper's checks.** Today only the parsers are tested.
  Cover the allowed actions (`buildPlan`), `isCheckAction`, the `.new` path
  validation and `allowedEnv`.
  - Done: every accepted action with its exact command, argument counts and
    limits, refused tools/actions/package names, `write-config` and
    `config-merge` arguments, `clean-cache` names, the check-only requests
    (and that they never install), the ENV names and MAKEFLAGS values. The
    `.new` file checks (regular file, no symbolic link in the path or as the
    current file) are now `isPlainNewFile`, tested in a private directory.
- [x] **Private temporary files.** The merge, edit and config-check temporary
  files are created in `/tmp` (with mkstemp). Use `$XDG_RUNTIME_DIR` when it is
  set.
  - Done: `TempFile` (common.h) writes them in `$XDG_RUNTIME_DIR` when it is a
    real directory owned by the user and closed to others, otherwise in
    `/tmp`, and removes them when done. Used by the four places that had
    their own mkstemp code.
- [x] **Automatic build and tests on GitHub (CI).** A GitHub Actions workflow
  that builds Silk and runs `silk-tests` on every push, so a broken build or a
  failing test shows before a package is built. Needs a Slackware container,
  or a generic Linux image with wxWidgets 3.2.
  - Done: `.github/workflows/build.yml`, on every push and pull request (and
    by hand): Ubuntu 24.04 with wxWidgets 3.2 from its packages (Slackware
    15.0 has no wxWidgets), CMake build, then `ctest`. The tests were checked
    to pass with the Slackware files and tools hidden.
- [ ] **When the next sbopkg (after 0.38.3) is released: check it with Silk.**
  Checked on 2026-12-28 against sbopkg's git master (42 commits since 0.38.3,
  none released yet):
  - What Silk runs is not affected: `-c` only names the package in its
    "Note: repo version of NAME not obtainable" line (the parser ignores the
    line); `-g` is unchanged; `-B -e continue -i` asks nothing new (the new
    "Skip installed?" question is only in the dialog menu); `-r` now exits 1
    when it cannot sync (Silk reports a failed refresh); new options only
    (`-a`, `-w`, `-W`); blacklist, `SRCDIR`, `TMP` and `OUTPUT` unchanged.
  - What breaks: `sbopkg.conf` replaces `LOGFILE` with a required `LOGDIR`,
    and sbopkg stops on every command while `LOGFILE` is set or `LOGDIR` is
    missing ("obsolete configuration variable(s) found"). An existing
    `sbopkg.conf` always differs from the new one, so the upgrade leaves
    `sbopkg.conf.new` and sbopkg fails (update checks, search, builds) until
    the two are merged. Silk's merge does not fix it by default: that change
    defaults to "Keep mine" (checked with Silk's merge code); only "Take new"
    works ("Keep both" keeps `LOGFILE`).
  - Then: test the released version (update check, search, build, refresh)
    and see whether `LOGFILE` is still refused. If it is, choose between a
    note in Silk when sbopkg prints that message (pointing to File >
    Configuration files and "Take new"), a better merge default, or nothing.
    Add the version to Silk's tested versions, and re-pin the sbopkg package
    that Install package managers downloads (URL and SHA-256 in
    `src/helper.cpp`).
- [ ] **When the next slapt-get (after 0.11.11) is released: check it with
  Silk.** Checked on 2026-12-28 against slapt-get's git master (63 commits
  since 0.11.11, already numbered 0.11.12, not released):
  - What Silk runs and reads is not affected: `--upgrade --simulate` ("is to
    be upgraded to version"), `--search` and the lists (`name-version
    [inst=yes|no]: description`), `--install --simulate` (transaction
    output) and the `package_data` file are unchanged. The new `--verbose`
    option prints `name=... version=... inst=... excluded=... desc=...`, only
    when asked for; Silk does not use it. `--update`, `--clean`, installs and
    removals changed only inside (installpkg/upgradepkg/removepkg run by
    fork/exec, absolute paths).
  - What changes: a package matching `EXCLUDE=` in `slapt-getrc` can no
    longer be installed by name ("No such package: X", exit 1) unless
    `--ignore-excludes` is given; 0.11.11 installed it. Such a package still
    shows in Search (`--search` does not filter excludes); installing it
    fails at the dependency check, which Silk already shows as a problem in
    the confirmation and the log. The user has to release the hold first.
  - Minor: downloads now give up after 30 s without a connection or
    response, below 100 bytes/s for 60 s, or after more than 2 redirects (a
    very slow mirror shows as a failed refresh or download); malformed
    package list entries, absolute or `..` locations and bad priorities are
    rejected with a message; checksums only come from `CHECKSUMS.md5`.
  - Then: test the released version (update check, search, install with
    dependencies, remove, refresh, clean caches) and add it to Silk's tested
    versions (`testedVersions()` in `src/parsers.cpp`). Decide whether Search
    should mark slapt-get rows that `EXCLUDE=` blocks (Silk would have to
    match the patterns itself, against keeping results as the tool gives
    them), or leave it to the error message.
- [ ] **When the next slapt-src (after 0.3.9) is released: check it with
  Silk.** It will come with the next slapt-get: slapt-src's git master is
  numbered 0.3.10 and needs libslapt 0.11.12. Checked on 2026-12-28 (36
  commits since 0.3.9, not released):
  - What Silk runs and reads is not affected: `--list` and `--search`
    (`name:version - description`) and `-t --install` (`INSTALL: name`) print
    the same; `--update`, `-y [-n] --install`, `--clean`, and the terminal
    mode's `--upgrade-all` and `--build` take the same options. The
    `slackbuilds_data` cache Silk reads (series, dependencies) is written in
    the same format.
  - Changes Silk does not notice: more than one action on a command line is
    refused ("Specify only one action"; Silk always passes one); error
    messages go to stderr instead of stdout (Silk captures both); the
    SlackBuild runs by fork/exec, and only the variables slapt-src sets itself
    (TMP, OUTPUT, PKGTYPE, TAG, ARCH, VERSION) are unset afterwards, so
    `MAKEFLAGS` from Silk still reaches the build; `--clean` removes the build
    directories itself instead of `rm -rf`; `--update` refuses to replace the
    cache with an incomplete list; the default `SOURCE` is https.
  - `slapt-srcrc` is now read only from the start of each line, as Silk
    already reads it (a commented-out `#SOURCE=` used to count for
    slapt-src). The two now agree.
  - Then: test the released version (refresh, search, build and install with
    dependencies, a skipped dependency (`-n`), clean caches) and add it to
    Silk's tested versions (`testedVersions()` in `src/parsers.cpp`).

## Reach

- [x] **Translations.** Make the interface text translatable with gettext
  (`_()`). There are none yet, so all text is English only.
  - Languages: English, Portuguese (Portugal, `pt`), French (`fr`), German
    (`de`), Italian (`it`) and Spanish (`es`).
  - Language choice: File > Preferences, "Language:" with "System default"
    (follow the locale) first, then the languages in alphabetical order, each
    named in its own language: Deutsch, English, Español, Français, Italiano,
    Português (only those with a `silk.mo`, English always). Saved in
    `silk.conf` (`Language=pt`, empty for the system default). Takes effect
    at the next start (wx loads the language once); Preferences says so and
    may offer "Restart now" (the running Silk quits and starts the new one,
    after the queue is idle). The tray follows it; the terminal mode follows
    `LANG`. The activity log, tool output and settings stay English.
  - Steps: first the interface (GUI, messages from the core, terminal mode);
    the help pages ("Using Silk") are a second step and stay English until
    then.
  - Done (step 1): the window, dialogs, tray, core messages and terminal mode
    in de, es, fr, it and pt (`po/*.po`, built to `silk.mo` by CMake with
    `msgfmt --check`; `cmake --build build --target pot` updates
    `po/silk.pot` and merges it into them). The core uses `silk::tr()`,
    `trn()` and `fmt()` (`src/i18n.h`), which the GUI routes through
    wxWidgets. The activity log keeps the text the panel shows (translated);
    tool output, commands and session lines stay English. GTK's stock
    buttons (OK, Cancel, Close, Up...) get wxWidgets' words, so they follow
    the chosen language, not the system's. No "Restart now" button: the note
    beside the choice says it applies at the next start.
- [x] **Translate the help pages.** "Using Silk" (`src/helptext.cpp`) in the
  same five languages, one set of pages per language, English when there is
  none.
  - Done: `src/helptext_<language>.cpp`, one per language; the help window
    shows the pages of the language Silk's catalog was loaded in, and its
    index widens to the longest title. Button and menu names are the
    catalogs' words. A test checks that every translation has English's
    topics, the same markup and the same `<tt>` texts: an English page whose
    markup changes fails the tests until the translations follow (a change
    of wording alone is not caught).
- [x] **Screenshots in dark mode.** Remake the README screenshots
  (`media/Window_*.png`) with Silk's dark mode, those that can be made without
  root: Slackware packages, Package information, Missing libraries, Terminal.
  The Search window needs a search, which runs as root.
  - Done: the four remade in dark mode (Breeze Dark window frames and
    Konsole), same views and sizes as before; the Slackware window now shows
    the Hold buttons, and the terminal lists all four tools.
    `Window_Search.png` stays light.
