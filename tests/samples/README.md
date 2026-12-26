# Real output samples

Each directory holds real output of one package manager version, as Silk
receives it, named `<tool>-<version>`. The tests (`silk-tests`) run every
`.txt` file through the matching parser and compare the result with the
`.expect` file next to it. The kind of output comes from the file name:

| File name               | Command                                        |
|-------------------------|------------------------------------------------|
| `search-<term>.txt`     | the tool's search                              |
| `upgrades.txt`, `upgrades-*.txt` | the update check (slapt-get, slackpkg) |
| `newpkgs.txt`, `newpkgs-*.txt` | the new packages check (slackpkg install-new) |
| `updates.txt`, `updates-*.txt` | sbopkg -c                         |
| `simulate-<name>.txt`   | simulated install of `<name>` (slapt-get, slapt-src) |
| `changelog.txt`, `changelog-*.txt` | an excerpt of a ChangeLog.txt the tool downloads (Slackware's, slackpkg+'s, SlackBuilds.org's) |

The 0.11.11 / 0.3.9 / 0.38.3 / 15.0.10 samples come from the Slackware 15.0
system Silk was developed on (sbopkg's progress bar lines are left out).
The slackpkg 16.0.1 samples come from Slackware -current (December 2026),
taken from Silk's activity log.

## Supporting a new version

1. Silk warns that a tool's version was not tested. Use it; its output is
   recorded in the activity log (`~/.local/state/silk/silk.log`).
2. Make `tests/samples/<tool>-<new version>/` with the same kinds of files,
   taken from the log or from running the commands.
3. Run `build/silk-tests --write-expect` to create the `.expect` files, and
   check them (git diff): they must list what the tool really offered.
4. If a parser fails on the new output, change it so that **all** sample
   directories pass, old and new.
5. Add the version to `testedVersions()` in `src/parsers.cpp`.
