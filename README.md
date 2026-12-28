# Less Typing with Silk...
<p align="center">
<img src="silk.png"  alt="Silk" style="width:20%; height:auto;"/>
</p>

## Description

Silk is a powerful and practical front end to various Slackware package management
tools, namely slackpkg, sbopkg, slapt-get and slapt-src.
It implements the most common commands and simplifies the operation
of multiple programs by unifying their syntax and execution. The idea is to
handle all just as 'packages', regardless of whether they are distributed as binary
or source, and manage them through a simple and fast user interface.
Its **power** comes from how it handles missing libraries, dependencies and notifications,
allowing users to properly maintain a Slackware installation.

Silk is a single program with two faces:

* **`silk`** without arguments opens the graphical interface.
* **`silk command ...`** with arguments works in the terminal only.

You do not need to be root to run Silk.

## Graphical interface

* **Updates** - checks every enabled tool and lists the available upgrades;
  tick the ones you want and press *Upgrade selected*. An update whose
  ChangeLog marks a security fix has a small yellow triangle with an exclamation
  mark between its check box and its name.
* **Search & Install** - searches all enabled tools; tick and *Install selected*.
* **Installed** - lists the installed packages (with a filter); tick and
  *Remove selected*.

Only one Silk window runs at a time for each user: starting a second one (for
example from the menu while Silk is in the tray) brings up the running Silk's
window and quits; at login it quits without a word. The terminal commands are
not affected.

The window runs as your user. The first time a package manager is needed, Silk
asks once (through polkit) for the administrator password and starts a small
root helper that only accepts a fixed set of actions. After each operation Silk
checks the installed packages and reports anything that did not complete.

Before it starts (an update check, installing, upgrading or removing), Silk
looks for a package tool already at work outside Silk: slackpkg, sbopkg,
slapt-get, slapt-src, installpkg, upgradepkg, removepkg or pkgtool, and a lock
file slackpkg left behind. Two tools changing packages at once can leave the
package database inconsistent, so Silk lists them and asks: *Cancel* (the
default) or *Run anyway*. A background check waits and tries again an hour
later.

*File > Install package managers* installs slackpkg (Slackware's package for
15.0 or -current) and sbopkg (its release package from GitHub), each checked
against a checksum built into Silk, and slapt-get and slapt-src (built from
SlackBuilds.org with sbopkg). The first time Silk starts, it offers to install
slackpkg and sbopkg when they are missing.

With *Show an icon in the system tray* (Preferences, F2), Silk keeps an icon in
the tray of KDE Plasma or XFCE: the logo, with a red tuxedo when updates are
available. Its menu opens Silk, checks for updates in the background or quits;
closing the window only hides it. Silk can also check for updates automatically
every 1 to 40 hours and start at login (in the tray). Background checks need no
password: a second polkit action lets the user at the computer start a reduced
helper (`silk --helper-check`) that only refreshes the package lists and lists
updates. This works when Silk is installed in `/usr` with its polkit policy.

When slackpkg+ is installed, Silk shows it next to slackpkg (status bar and
*Help > About*), reads the repository it adds to slackpkg's lists, and lets you
edit `/etc/slackpkg/slackpkgplus.conf` in *File > Tool configuration*.
Silk was tested with Eric Hameleers' (alienbob) fork of slackpkg+, versions
1.8.2 and 1.8.4 (<https://slackware.nl/slackpkgplus/>).

*File > Missing libraries* lists installed programs and libraries that need a
shared library nothing on the system provides (for example after a library was
upgraded to a new version), with what would fix each one: the Slackware package
to install (from slackpkg's file lists) or the package to rebuild. Silk also
runs this check after every install, upgrade or removal and warns in the log.
The same scan shows, in the package information's *Needed by* tab, which
installed packages use a package's shared libraries (this covers Slackware's own
packages, which declare no dependencies), and in its *Needs* tab which packages
provide the libraries a package uses, next to the dependencies it declares.
Silk warns before removing a package whose libraries are in use.

The package information of an update has a *Changelog* tab: the ChangeLog
entries newer than the installed version, with security fixes marked. Silk reads
the ChangeLogs the tools download when they refresh: slackpkg's (and slackpkg+'s
repositories), slapt-get's and sbopkg's. slapt-src keeps no ChangeLog, so its
updates show none; SlackBuilds.org's ChangeLog marks no security fixes.

The tools that are used, their order and their colours, the log font size,
dark mode and the language are set in *File > Preferences*.

Silk speaks English, German, Spanish, French, Italian and Portuguese
(Portugal): *System default* follows the desktop's language, or choose one in
Preferences. The help pages are in the same language; the terminal mode follows
`LANG`.

**Some screenshots**

* The core Slackware packages:
<p align="center">
<img src="media/Window_Slackware_Packages.png"  alt="Slackware_Packages" style="width:100%; height:auto;"/>
</p>

* The search window:
<p align="center">
<img src="media/Window_Search.png"  alt="Search" style="width:80%; height:auto;"/>
</p>


* The package information dialog (right-click on package name):
<p align="center">
<img src="media/Window_Package_Information.png"  alt="Package_Information" style="width:80%; height:auto;"/>
</p>


* The help window (here on missing libraries):

<p align="center">
<img src="media/Window_Missing_Libraries.png"  alt="Help_Missing_Libraries" style="width:100%; height:auto;"/>
</p>


## Terminal mode


    silk u         --> update and upgrade installed programs and SlackBuilds
    silk s 'name'  --> search for a package or SlackBuild 'name'
    silk i 'name'  --> install 'name'
    silk r 'name'  --> remove 'name'

Usage: `silk command [options] [programs]`

| command        | action                                                       |
|----------------|--------------------------------------------------------------|
| `u`, `update`  | retrieve package and SlackBuild metadata, upgrade the system |
| `s`, `search`  | search packages and SlackBuilds                              |
| `b`, `build`   | download packages / build SlackBuilds                        |
| `i`, `install` | install packages / build and install SlackBuilds             |
| `c`, `clean`   | clean caches                                                 |
| `r`, `remove`  | remove packages with removepkg, once (warns when others use their libraries); with `-[1-4]` through those tools |
| `l`, `list`    | list packages                                                |
| `info`         | show details of installed packages (`-f` also lists files)   |
| `libs`         | list programs needing a missing library (`-p` also plugins)  |
| `changelog`    | show the ChangeLog entries newer than the installed version, marking security fixes |

| option   | meaning                                                          |
|----------|------------------------------------------------------------------|
| `-y`     | do not prompt (install, upgrade, clean, remove), assume yes      |
| `--force` | run even while another package tool is at work (otherwise Silk stops) |
| `-[1-4]` | select which tools run and in which order, e.g. `silk u -31`     |
| `--help` | show the help, including the current numbering of the tools     |

The tools run in the terminal, so their own questions can be answered as usual.
When Silk is started by a normal user the commands are run through `sudo`, so
please add your user to sudoers.

* The terminal help:

<p align="center">
<img src="media/Window_Terminal.png"  alt="Terminal" style="width:80%; height:auto;"/>
</p>

## Settings

The settings are stored in `~/.config/silk.conf` and are shared by both modes:

    [Tools]
    Order=slackpkg,sbopkg,slapt-get,slapt-src
    [Tools/slackpkg]
    Enabled=1
    Colour=#1565C0
    ...

By default every installed tool is enabled. The enabled tools are numbered
1-4 in their order; these are the numbers used by the `-[1-4]` option.

*Parallel build jobs* (Preferences, `MakeJobs=` in `[Options]`) sets
`MAKEFLAGS=-jN` for the SlackBuilds sbopkg and slapt-src build, in both modes
(the terminal mode passes it to sudo as `MAKEFLAGS=-jN`). A MAKEFLAGS set in a
tool's own configuration file, such as `/etc/sbopkg/sbopkg.conf`, always wins.

## Activity log

Silk keeps a detailed log of what it does, to help find out what happened
when something goes wrong: the system and tool versions at start, your
actions (searches, what you chose to install or remove, your answers), every
command run, its output and exit code, and the checks afterwards.

It is written to `~/.local/state/silk/silk.log` (or `$XDG_STATE_HOME/silk/`),
readable only by you. When it grows beyond 4 MB it is renamed `silk.log.1`
(older ones become `.2` ... `.5`, the oldest is dropped).

## Building

Silk is written in C++ with wxWidgets. You need cmake, a C++17 compiler,
wxWidgets 3.2 or newer and polkit. To build it and run the tests please type:

    ./build.sh

The program is then `build/silk`.

## Packaging

`slackbuild/` holds a SlackBuild that makes a Slackware package from this
source tree (nothing is downloaded; the version comes from `CMakeLists.txt`).
Run it as root from the source directory:

    ./slackbuild/silk.SlackBuild

The package lands in `/tmp` (`OUTPUT=` changes that). It needs cmake, a C++17
compiler, zlib and wxWidgets 3.2 or newer (the wxWidgets SlackBuild; wxGTK3 is too old).

