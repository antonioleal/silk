// The help text in English. Keep it in step with the program: when a feature
// changes, change its topic here and in the translations (helptext_<language>.cpp;
// the tests check that they keep the same topics, markup and <tt> texts).
#include "helptext.h"

namespace silk {

namespace {

const std::vector<HelpTopic>& englishTopics() {
    static const std::vector<HelpTopic> topics = {
        {"Overview", R"(
<h2>Using Silk</h2>
<p>Silk is a front end to the Slackware package managers <b>slapt-get</b>,
<b>slapt-src</b>, <b>sbopkg</b> and <b>slackpkg</b>. It runs the enabled ones for you,
shows their results in lists, and lets you tick what to upgrade, install or remove.</p>
<ul>
<li>Started without arguments, Silk opens this window. With arguments
(<tt>silk u</tt>, <tt>silk s name</tt> ...) it works in the terminal only; see
<i>Terminal mode</i>.</li>
<li>The window runs as your user. The first time a package manager has to run, Silk
asks once for the administrator password and starts a small helper that runs as
root and only accepts a fixed set of actions.</li>
<li>After every install, upgrade or removal Silk checks the installed packages
itself and tells you if something did not complete.</li>
<li>Everything Silk does is recorded in the activity log; see
<i>Activity log and problems</i>.</li>
</ul>
<p>Choose a topic on the left.</p>
)"},
        {"Slackware tab", R"(
<h2>Slackware</h2>
<p>Every package of the Slackware release: the core series, <i>extra</i>,
<i>pasture</i> and <i>testing</i>, with the newest version from <i>patches</i>.</p>
<ul>
<li><b>Series</b>: show one series only.</li>
<li><b>Only packages not installed</b> (ticked by default): hide what is installed and
up to date. Untick it to see the whole release.</li>
<li><b>Filter</b>: show only names or descriptions containing the text.</li>
<li>The Status column says <i>not installed</i>, <i>installed</i> or <i>older version
installed</i>.</li>
<li><b>Install selected</b> uses slackpkg or slapt-get, whichever comes first among the
enabled tools; the note above the list tells which. A package installed in the version
listed is reinstalled (untick <b>Only packages not installed</b> to see it).</li>
<li><b>Hold selected</b> and <b>Held...</b>: keep packages from being upgraded, as on
the <i>Updates tab</i>. A package is held in Silk's list and in both slackpkg's
<tt>blacklist</tt> and slapt-get's <tt>EXCLUDE=</tt> (those enabled), whichever installs it.</li>
</ul>
<p>The list comes from the package lists slackpkg (or slapt-get) downloads. If the tab
says it was not found, check for updates once with one of them enabled.</p>
)"},
        {"Updates tab", R"(
<h2>Updates</h2>
<p>Silk opens on this tab.</p>
<ul>
<li><b>Check for updates</b> asks every enabled package manager, in the order set in
Preferences, which installed packages have newer versions.</li>
<li><b>Refresh repository data first</b>: download the tools' package lists before
checking (recommended; untick it to check quickly against the lists you have).</li>
<li>At the right of the status bar: <b>Data refreshed 2 hours ago</b> (the oldest refresh of the enabled tools),
or <b>Mirror status: 1 warning</b> in amber. Hold the mouse over it to see each tool's
mirror, when its data was refreshed and the date of its newest ChangeLog entry, and the
warnings: a mirror a refresh could not reach, data not refreshed for 7 days or more, or
a Slackware mirror that is behind (its newest ChangeLog entry is older than another
source of the same release has, e.g. slapt-get's OFFICIAL source, although it was
refreshed more than a day later). Click it to write the same to the log. The warnings also go to the log after each check.
Silk contacts no server for this: it reads what the tools downloaded. sbopkg keeps
the server's file times, so its refresh time is known only once Silk has refreshed
it.</li>
<li>Each row is one update offered by one tool, coloured by tool. The same package can
appear twice when two tools offer it; upgrade it with one of them and the other row
disappears.</li>
<li>Tick the ones you want and press <b>Upgrade selected</b>. Silk asks first; see
<i>Installing, upgrading, removing</i>.</li>
<li>A small yellow triangle with an exclamation mark between the check box and the name:
the package's ChangeLog marks a change
since the installed version as a security fix (<tt>(* Security fix *)</tt>). The count
above the list says how many there are. Right-click the row to read the changes in the
<b>Changelog</b> tab (see <i>Package information</i>).</li>
<li><b>Hold selected</b> keeps the ticked packages back: Silk adds them to its own list
(<tt>~/.config/silk-held</tt>) and no longer offers or upgrades them, whatever the tool,
slapt-src included. A row of slackpkg, slapt-get or sbopkg is also added to that tool's own
list (slackpkg's <tt>/etc/slackpkg/blacklist</tt>, slapt-get's <tt>EXCLUDE=</tt> in
<tt>slapt-getrc</tt>, sbopkg's <tt>/etc/sbopkg/blacklist</tt>), so the tool leaves it out
in the terminal too. <b>Held...</b> lists the held packages and where each is held; tick
the ones to release (from every list) and check for updates again to see them. Patterns
in the tools' lists (e.g. <tt>kernel-.*</tt>) are edited in <i>File &gt; Tool
configuration</i>. Both buttons are also on the <i>Slackware</i>, <i>Search &amp;
Install</i> and <i>Installed</i> tabs.</li>
</ul>
<p>The ChangeLogs are those the tools download when they refresh: slackpkg's (and
slackpkg+'s repositories), slapt-get's and sbopkg's. slapt-src keeps none, so its
updates have no changelog. SlackBuilds.org's ChangeLog marks no security fixes, so
sbopkg's updates are never marked.</p>
<p>The <b>Series / Category</b> column shows the Slackware series (a, ap, kde, ...) of
Slackware's own packages, and the SlackBuilds.org category (audio, games, system, ...)
of SlackBuilds: the rows of sbopkg and slapt-src, and installed packages built by an SBo
script (build tag <tt>_SBo</tt>). The categories come from sbopkg's and slapt-src's
copies of the repository. Other packages have neither. The Search &amp; Install and
Installed tabs have the same column.</p>
<p>The <b>Description</b> column shows the package's short description, as in the
Slackware and Search &amp; Install tabs. A package that is new rather than an upgrade
(slackpkg's new packages) has an empty <b>Installed</b> column.</p>
)"},
        {"Search & Install tab", R"(
<h2>Search &amp; Install</h2>
<ul>
<li>Type a name (letters, digits and <tt>. _ + -</tt>) and press <b>Enter</b> or
<b>Search</b>. Every enabled package manager is searched.</li>
<li>Rows show the tool, the version offered, the installed version (if any) and a
description. For SlackBuilds the version offered is given in full, with architecture,
build and tag (e.g. <tt>1.5.5-x86_64-1_SBo</tt>), as the installed one is, so the two
can be compared.</li>
<li>Tick packages and press <b>Install selected</b>. Packages ticked in earlier searches
stay in the list, ticked, so one installation can gather several searches. A package that is installed
already is upgraded when a newer version is offered; one from slackpkg or slapt-get
installed in the same version is reinstalled (<tt>slackpkg reinstall</tt>,
<tt>slapt-get --install --reinstall</tt>).</li>
<li><b>Hold selected</b> and <b>Held...</b>: keep packages from being upgraded, as on
the <i>Updates tab</i>.</li>
</ul>
<p>A package from SlackBuilds.org can usually be built with slapt-src or with sbopkg:
the Tool column tells which row is which.</p>
)"},
        {"Installed tab", R"(
<h2>Installed</h2>
<ul>
<li>All installed packages, with version, origin (Slackware, SlackBuilds.org, ...),
series or category (see <i>Updates tab</i>) and description. The description is the
one the package itself carries, so your own builds have theirs too.</li>
<li><b>Series</b>: show one Slackware series only. <b>Category</b>: show one
SlackBuilds.org category only, or <i>(other)</i>: the packages that have neither a
series nor a category, such as third-party packages and your own builds. Choosing a
value in one sets the other back to <i>All</i>.</li>
<li><b>Filter</b>: type part of a name, description, origin, series or category
(e.g. <tt>kde</tt>, <tt>games</tt>, <tt>editor</tt>).</li>
<li><b>Reload</b>: read the list again (Silk also does this after every change).</li>
<li>Tick packages and press <b>Remove selected</b>. Silk warns when other installed
packages need what you are removing.</li>
<li><b>Hold selected</b> and <b>Held...</b>: keep packages from being upgraded, as on
the <i>Updates tab</i>. Installed packages are held in Silk's own list, whatever tool
installed them.</li>
</ul>
)"},
        {"Lists: mouse and keys", R"(
<h2>Working with the lists</h2>
<table border="1" cellpadding="4" cellspacing="0">
<tr><td><b>Click a check box</b></td><td>tick or untick the package</td></tr>
<tr><td><b>Double-click a row</b></td><td>tick or untick it (in the lists of the main window;
in the lists of the package information and Missing libraries windows it opens the
package's information)</td></tr>
<tr><td><b>Space</b> or <b>Enter</b></td><td>tick the selected rows (select several with
Shift + arrow keys or Shift + click); if they are all ticked, untick them</td></tr>
<tr><td><b>Shift + click</b></td><td>tick (or untick) every row from the last one you
clicked to this one</td></tr>
<tr><td><b>Right-click a package</b>, or the <b>Menu</b> key (Shift + F10)</td><td>open its
information (see <i>Package information</i>); this works in every list of packages</td></tr>
<tr><td><b>Click a column title</b></td><td>sort by that column; click again to reverse</td></tr>
<tr><td><b>Select all / Select none</b></td><td>tick every row the filters show, or untick every
ticked row</td></tr>
<tr><td><b>Ctrl + A</b></td><td>tick every row the filters show, as <b>Select all</b> does, and highlight
them (Space then unticks them all)</td></tr>
<tr><td><b>Ctrl + Shift + A</b></td><td>untick every ticked row, as <b>Select none</b> does</td></tr>
<tr><td><b>Alt + 1</b> ... <b>Alt + 4</b></td><td>show the Slackware, Updates, Search &amp; Install
or Installed tab</td></tr>
</table>
<p>A ticked package always stays in the list, whatever the filter, the Series or Category
choice or the search: tick packages, change the filter (or search again), tick more, and
act on all of them at once. A package you untick that the filters would hide stays in
view until they change.</p>
<p>The colours of the rows tell which package manager offered them; they are set in
Preferences.</p>
)"},
        {"Installing, upgrading, removing", R"(
<h2>Before and after a change</h2>
<p>Pressing <b>Install</b>, <b>Upgrade</b> or <b>Remove selected</b> opens a
confirmation listing the packages. Nothing happens until you answer <b>Yes</b>.
Right-click a package in the list (or press the Menu key) for its information; that
window stays on top until you close it.</p>
<p>Before that, Silk checks the free disk space where the tools will write: their
download directories, the SlackBuild build directories (sbopkg's <tt>TMP</tt>, e.g.
<tt>/tmp/SBo</tt>, and slapt-src's <tt>BUILDDIR</tt>), sbopkg's sources and built
packages, and <tt>/</tt>, where packages are installed. When a file system has less
than 5 GB free and SlackBuilds are built on it, or less than 1 GB otherwise, Silk
says which and asks: <b>Cancel</b> (free some space, e.g. with <i>File &gt; Clean
caches</i>) or <b>Start anyway</b> (fine when the packages are small).</p>
<ul>
<li><i>Packages in italics</i> are added by the tools: dependencies that will also be
installed or built, or other packages slapt-get upgrades on the way. Silk finds them
by asking the tools first (slapt-get and slapt-src) or by reading the SlackBuild
requirements itself (sbopkg, which does not handle dependencies).</li>
<li>Warnings in orange: packages slapt-get would <b>remove</b> because of conflicts,
problems reported by the tools, and, when removing, installed packages that need what
you remove: those that declare it (SlackBuilds, slapt-get packages) and those whose
programs or libraries use its shared libraries, which also covers Slackware's own
packages. A library that another installed package also provides does not count.</li>
<li>Missing SlackBuild dependencies (sbopkg, slapt-src) have a tick box and are ticked:
untick one to <b>skip</b> it, e.g. when another package already provides what it
gives (<tt>nodejs24-bin</tt> instead of <tt>nodejs22</tt>). Silk shows in orange what
will not be built; the build may fail without it. slapt-src is then told not to look
for dependencies (<tt>-n</tt>), and Silk gives it the ones still ticked.</li>
<li>SlackBuilds (sbopkg, slapt-src) are listed and built in <b>dependency order</b>:
each one after the packages it needs among those being built, also through others
(if A needs B and B needs C and D, selecting A, B, C and D builds C, D, B, A).
Packages that do not depend on each other keep the list's order.</li>
<li>When removing, SlackBuild packages that <b>only what you remove needs</b> are listed
in italics, <b>unticked</b>, e.g. <i>gtest (no longer needed, needed by: 2geom)</i>: tick
one to remove it too. Silk follows the SlackBuild requirements (<tt>REQUIRES</tt>) of
what you remove, directly and through others, and offers the installed
<tt>_SBo</tt> packages that nothing else installed requires and whose shared libraries
no other installed program uses. Slackware's own packages are never offered. If you
tick one that another listed package needs while that one stays, Silk keeps it and
says so in orange. Limits: Slackware does not record why a package was installed, so
a dependency you also use yourself, or that is only needed to build (needed again at
the next upgrade), may be offered; Python or Perl modules a script imports are not
seen; optional dependencies (<tt>%README%</tt>) are never followed. That is why they
start unticked.</li>
<li><b>Dependency tree...</b> (for SlackBuilds) shows all dependencies bottom-up: each
package after the ones it needs, which is the build order. Missing ones are ticked:
untick one to skip it. Tick installed ones to <b>rebuild</b> them as well.
Right-click a package (or press the Menu key) for its information, as in the
confirmation.</li>
</ul>
<h2>Another package tool at work</h2>
<p>Before an update check, an installation, an upgrade or a removal, Silk looks for
a package tool already running outside Silk (slackpkg, sbopkg, slapt-get, slapt-src,
installpkg, upgradepkg, removepkg, pkgtool) and for a lock file slackpkg left behind
in <tt>/var/lock</tt>. Two tools changing packages at once can leave the package
database inconsistent, so Silk lists them and asks: <b>Cancel</b> (the default) or
<b>Run anyway</b>. Searches and read-only commands of the tools do not count. A
background check waits and tries again an hour later. slackpkg does not run while its
lock file exists; if no slackpkg is running, remove the file as root.</p>
<p>While a package manager runs, the log at the bottom shows its output and
<b>Cancel</b> stops it (Silk warns that interrupting an installation can leave a
package half installed).</p>
<p>When slackpkg itself is among the upgrades, Silk upgrades it first, on its own, and
refreshes its package data before the others: a new slackpkg may keep its data
differently. If it brings a new slackpkg.conf (or slackpkgplus.conf), its other packages
wait: merge the .new file, then check for updates again.</p>
<p>Afterwards Silk checks the installed packages: the log says <i>Verified: all ...
operation(s) completed</i>, or a message lists what did not complete. If a kernel was
upgraded or new configuration files (.new) were installed, Silk tells you.</p>
)"},
        {"Package information", R"(
<h2>Package information</h2>
<p><b>Right-click</b> an installed package in any list, or select it and press the
<b>Menu</b> key (Shift + F10). Each package opens in a window of its own, which does not
block the main window. It shows the package's version, architecture, build and origin,
install date, size, series or category and where it was installed from, and these
tabs:</p>
<ul>
<li><b>Description</b>: links can be clicked.</li>
<li><b>Files</b>: every file of the package; type in the filter to find one.</li>
<li><b>Install script</b>: the package's doinst.sh, when it has one.</li>
<li><b>History</b>: earlier versions, when each was installed, and when it was
upgraded or removed.</li>
<li><b>Changelog</b>: the ChangeLog entries newer than the installed version, newest
first, with security fixes marked; links can be clicked. It shows for an update, and for
any package with newer entries in its ChangeLog (Slackware's, slackpkg+'s or
SlackBuilds.org's, by its build tag).</li>
<li><b>Needed by</b>: the packages that depend on this one. Two sources: what
SlackBuilds and third-party packages declare (directly or through others), and, marked
<i>shared library</i>, the installed packages whose programs or libraries use this
package's shared libraries. Slackware's own packages declare no dependencies, so for
them the second kind is what counts. By default only installed packages (those are
affected if you remove it); untick <i>Only installed packages</i> to see all the
declared ones in the repositories.</li>
<li><b>Needs</b>: the other way, what this package needs, in two parts.
<i>Declared dependencies</i>: what its SlackBuild (REQUIRES) or slapt-get package
declares, directly or through others; those not installed are greyed (slapt-get's
alternatives, <i>a | b</i>, are all listed, so one of them may be). <i>Shared
libraries</i>: the installed packages that provide the libraries its programs and
libraries use, and, first and in orange, any library nothing provides, with what would
fix it.</li>
</ul>
<p>In <b>Needed by</b> and <b>Needs</b>, right-click an installed package (or double-click
it, or select it and press Enter) to open its information in a new window, on the same
tab, a little below and to the right. Several windows can be open at once, and the main
window can still be used; a package already open is brought to the front instead.
<b>Close</b> or Escape closes one window. A window shows the packages as they were when
it was opened. Click a column heading to sort by it; click it again to reverse the
order.</p>
)"},
        {"Log and progress", R"(
<h2>The log at the bottom</h2>
<ul>
<li>Shows each command (in the tool's colour) and its output, Silk's notes in grey,
warnings in orange and errors in red.</li>
<li>The text next to the progress bar shows what is running, including download and
build progress.</li>
<li><b>Cancel</b> stops the running package manager; <b>Clear log</b> empties the panel
(the activity log keeps everything).</li>
<li><b>Ctrl + mouse wheel</b> over the log changes its font size (also in
Preferences).</li>
<li>Drag the bar between the lists and the log to give either more room.</li>
</ul>
)"},
        {"File > Preferences", R"(
<h2>Preferences (F2)</h2>
<ul>
<li><b>Package managers</b>: tick the ones to use; select one and use the <b>Up</b> and
<b>Down</b> buttons to set the order in which they run. Tools that are not installed are marked; the status bar
marks enabled tools that are missing.</li>
<li><b>Colours</b>: the colour of each tool in the lists and the log;
<b>Default colours</b> restores them.</li>
<li><b>Log</b>: the font size of the log (6 to 24 points).</li>
<li><b>Dark mode</b>: light text on a dark background, using the dark variant of the GTK
theme (when the theme has one) and of the icon theme, so that icons stay visible. The
default tool colours change with it; colours you chose stay.</li>
<li><b>Language</b>: the language of the window, its messages and the tray: <b>System
default</b> follows the desktop's language (English when Silk has no translation for
it), or choose Deutsch, English, Español, Français, Italiano or Português. It applies
when Silk starts again. These help pages follow it too; the terminal mode follows
<tt>LANG</tt>.</li>
<li><b>System tray and login</b>: the tray icon, automatic update checks and starting
Silk at login (see <i>System tray</i>).</li>
<li><b>Building</b>: <b>Parallel build jobs</b> sets <tt>MAKEFLAGS=-jN</tt> for the
SlackBuilds that sbopkg and slapt-src build (up to 256; the dialog says how many
processors the computer has), here and in the terminal mode. Unticked, Silk leaves
MAKEFLAGS alone. A MAKEFLAGS set in a tool's own configuration file always wins:
sbopkg reads <tt>/etc/sbopkg/sbopkg.conf</tt> after the environment.</li>
</ul>
<p>The enabled tools are numbered in this order; the terminal mode's
<tt>-1</tt> ... <tt>-4</tt> options use these numbers. The settings are stored in
<tt>~/.config/silk.conf</tt>.</p>
)"},
        {"File > Tool configuration", R"(
<h2>Tool configuration (F3)</h2>
<p>Edit the package managers' configuration files in /etc: slackpkg.conf, mirrors
and its blacklist, and, when slackpkg+ is installed, slackpkgplus.conf (its extra
repositories and their priorities); sbopkg.conf and its blacklist; slapt-getrc;
slapt-srcrc. Only the files of the tools enabled in Preferences are listed, in the
order of the tools there.</p>
<ul>
<li>Choose a file on the left (each in its tool's colour, as set in Preferences) and edit it
on the right.</li>
<li><b>Save...</b> shows your changes (removed lines red, added green) and any
problem found: no or several slackpkg mirrors enabled, a missing SOURCE line, a shell
syntax error. Nothing is written until you answer Yes.</li>
<li>The previous version is kept as <tt>&lt;file&gt;.silk.bak</tt>; the file ends up
owned by root and not writable by other users.</li>
<li><b>Revert</b> discards your changes. <b>Fix ownership</b> appears active when a
file is not owned by root or can be written by others, and corrects that without
changing the contents.</li>
</ul>
)"},
        {"File > Install package managers", R"(
<h2>Install package managers (F4)</h2>
<p>Installs the package managers Silk works with that are not on the system yet.</p>
<ul>
<li><b>slackpkg</b>: Slackware's own package, for Slackware 15.0 or -current, is
downloaded from mirrors.slackware.com and installed only if it matches the checksum
built into Silk. Then enable one mirror in /etc/slackpkg/mirrors (File &gt; Tool
configuration) and run <tt>slackpkg update gpg</tt> as root once.</li>
<li><b>sbopkg</b>: its release package is downloaded from github.com/sbopkg and
installed only if it matches the checksum built into Silk.</li>
<li><b>slapt-get</b> and <b>slapt-src</b>: built and installed with sbopkg from their
SlackBuilds.org SlackBuilds. slapt-src needs slapt-get, and both need sbopkg, so
choosing one ticks what it needs.</li>
<li>Silk lists the steps and asks before it starts. Each step must work before the
next one runs. An installed manager is enabled in Preferences.</li>
<li>A new slapt-get needs a package source: check SOURCE= in slapt-getrc (File &gt;
Tool configuration).</li>
</ul>
<p>The first time Silk starts, it offers to install slackpkg and sbopkg when they
are missing.</p>
)"},
        {"File > Clean caches", R"(
<h2>Clean caches (F5)</h2>
<p>Downloaded packages and sources, and build directories, are only needed again to
reinstall or rebuild. The list shows each one with its location and size; the ones of
enabled tools that contain something are ticked.</p>
<ul>
<li><b>Clean selected</b> asks first, cleans, and tells how much space was freed.</li>
<li><b>Refresh sizes</b> measures again.</li>
</ul>
<p>slapt-get and slapt-src use their own clean command (keeping their package lists).
For sbopkg's built packages in /tmp, only <tt>*_SBo</tt> packages are deleted, never
anything else in /tmp.</p>
)"},
        {"File > Configuration files (.new)", R"(
<h2>Configuration files (.new) (F6)</h2>
<p>When a package brings a new version of a configuration file you changed, your file
is kept and the new one is installed next to it as <tt>&lt;file&gt;.new</tt>. After
such an install Silk offers to review them; this window lists them any time.</p>
<ul>
<li><b>Show differences</b> (or double-click): your lines in red, the new ones in
green.</li>
<li><b>Merge...</b>: for each change choose <i>Keep mine</i>, <i>Take new</i> or
<i>Keep both</i>; the <b>Result</b> tab shows the merged file and can still be edited.
Saving keeps your file as <tt>&lt;file&gt;.orig</tt> and removes the .new file. Files
only root can read are read with administrator privileges after asking.</li>
<li><b>Use new file</b>: the new version replaces yours (kept as
<tt>&lt;file&gt;.orig</tt>).</li>
<li><b>Delete new file</b>: keep yours and discard the new one.</li>
</ul>
<p>Files you leave alone stay pending. As with slackpkg, the account files (passwd,
shadow, group, gshadow) and the network configuration are never offered.</p>
<p>Before using or deleting the new version of a package manager's own settings
(slackpkg.conf, mirrors, slackpkgplus.conf, the blacklists, sbopkg.conf, slapt-getrc,
slapt-srcrc), Silk warns: a new mirrors file usually has no mirror enabled, and slackpkg
16 does not run with an outdated slackpkg.conf. <b>Merge...</b> keeps your settings.</p>
)"},
        {"File > Missing libraries", R"(
<h2>Missing libraries (F7)</h2>
<p>Lists the installed programs and libraries that need a shared library nothing on the
system provides, so they fail to start or to load. This happens when a library is
upgraded to a new version (programs built against the old one must be rebuilt) or when
a package is removed. Slackware's own packages do not record their dependencies; this
check finds the missing ones from the programs themselves.</p>
<p><b>What to do</b> says how to fix each one:</p>
<ul>
<li><b>install</b> a package: a Slackware package that is not installed has the
library (from slackpkg's file lists, downloaded by <tt>slackpkg update</tt>);</li>
<li><b>upgrade or reinstall</b> a package: it is installed, but in a version without
the library;</li>
<li><b>rebuild</b> the package: a newer version of the library is installed; rebuild
it, e.g. from the Search tab or the dependency tree;</li>
<li><b>not in Slackware</b>: it may come from a SlackBuild.</li>
</ul>
<p>Plugins and modules (files outside the program and library directories) only fail
when they are used, and bundled programs in <tt>/opt</tt> often have some for optional
features; they are hidden unless <b>Show plugins and modules</b> is ticked. Click a
column heading to sort by it; click it again to reverse the order. Right-click a package
(or double-click it, or select it and press Enter) to open its information. The window
does not block the main window.</p>
<p>After every install, upgrade or removal Silk runs this check by itself and warns in
the log about programs and libraries that need a missing library. The same scan tells
which installed packages use each package's libraries and which packages each one's
libraries come from: the <b>Needed by</b> and <b>Needs</b> tabs of the package information and the warning before a removal come from it. In the terminal,
<tt>silk libs</tt> does this check, and <tt>silk r</tt> warns and asks before removing a
package whose libraries are in use. Only shared libraries
are checked: programs that scripts call, Perl or Python modules and data files are
not.</p>
)"},
        {"Help menu", R"(
<h2>Help</h2>
<ul>
<li><b>Using Silk</b> (F1): this help.</li>
<li><b>About Silk</b>: version, the package managers found and the versions Silk was
tested with, credits and license.</li>
</ul>
<p>If a package manager is a different version from the one Silk was tested with, the
log says so when Silk starts: its output might have changed.</p>
)"},
        {"System tray", R"(
<h2>System tray</h2>
<p>With <b>Show an icon in the system tray</b> (Preferences), Silk keeps an icon in the
desktop's tray (KDE Plasma, XFCE): the logo while there are no updates, the logo with a
red tuxedo when the Updates list has updates.</p>
<ul>
<li>Its menu says how many updates there are and how many are security fixes (or that
a check is running or failed),
and has <b>Open Silk</b>, <b>Check for updates</b> (in the background: the window
does not open) and <b>Quit</b>.</li>
<li>Closing the main window only hides it; Silk goes on in the tray. <b>Quit</b> in
the tray menu, or File &gt; Quit (Ctrl+Q), ends it.</li>
<li><b>Check for updates automatically, every N hours</b> (1 to 40): Silk refreshes the
repository data and lists the updates of every enabled tool, as <b>Check for
updates</b> does, without opening the window. It counts from the last check, also
after a restart, and waits two minutes after Silk starts. It skips a turn while Silk
is busy or while you have ticked rows in the Updates list.</li>
<li>Background checks need no password: polkit lets the user at the computer start
a reduced helper that can only refresh the package lists and list updates, never
install, remove or change files. This needs Silk installed in /usr with its polkit
policy; otherwise the log says why the check cannot run. Installing or upgrading
still asks for the password.</li>
<li><b>Start Silk at login</b> adds Silk to the desktop's autostart
(<tt>~/.config/autostart/silk.desktop</tt>). With the tray icon, Silk starts in the
tray; without it, the main window opens.</li>
<li>Where the desktop has no system tray, the option is greyed out.</li>
<li>Only one Silk runs at a time: starting Silk again (from the menu, say) brings up
the running Silk's window, whether it is in the tray, minimized or behind other
windows, and the new one quits. Started at login while another Silk runs, it quits
without a word.</li>
</ul>
)"},
        {"Terminal mode", R"(
<h2>Terminal mode</h2>
<p>With arguments, Silk works in the terminal only:
<tt>silk command [options] [programs]</tt>. The tools run in the terminal (through
sudo when you are not root), so their own questions can be answered as usual.</p>
<table border="1" cellpadding="4" cellspacing="0">
<tr><td><tt>u</tt>, <tt>update</tt></td><td>update the package lists and upgrade the system</td></tr>
<tr><td><tt>s</tt>, <tt>search</tt></td><td>search packages and SlackBuilds</td></tr>
<tr><td><tt>b</tt>, <tt>build</tt></td><td>download packages / build SlackBuilds</td></tr>
<tr><td><tt>i</tt>, <tt>install</tt></td><td>install packages / build and install SlackBuilds</td></tr>
<tr><td><tt>c</tt>, <tt>clean</tt></td><td>clean caches (shows their size and asks)</td></tr>
<tr><td><tt>r</tt>, <tt>remove</tt></td><td>remove packages with removepkg, once; with
<tt>-[1-4]</tt>, through those tools</td></tr>
<tr><td><tt>l</tt>, <tt>list</tt></td><td>list packages</td></tr>
<tr><td><tt>info</tt></td><td>details of installed packages (no root needed)</td></tr>
<tr><td><tt>libs</tt></td><td>programs and libraries that need a missing shared library, and
what would fix it (no root needed; <tt>-p</tt> also plugins)</td></tr>
<tr><td><tt>changelog</tt></td><td>the ChangeLog entries newer than the installed version,
marking security fixes (no root needed; from the tools' last refresh)</td></tr>
</table>
<p>Options: <tt>-y</tt> do not ask; <tt>--force</tt> run even while another package
tool is at work (otherwise Silk lists it and stops); <tt>-1</tt> ... <tt>-4</tt> which tools to run and in
which order (e.g. <tt>silk u -31</tt>); <tt>-f</tt> or <tt>--files</tt> with info, also
list the files; <tt>-p</tt> or <tt>--plugins</tt> with libs, also plugins and modules;
<tt>-h</tt> or <tt>--help</tt> shows all of this and the current numbering of the tools;
<tt>--version</tt> shows the version.</p>
<p><tt>remove</tt> also lists the SlackBuild packages only the removed ones needed (as
the window does) and the command to remove them; they stay installed.</p>
<p>Before <tt>update</tt>, <tt>install</tt> and <tt>build</tt>, Silk checks the free
disk space as the window does and asks whether to start when it is low; <tt>-y</tt> or
<tt>--force</tt> start after the warning, and without a terminal to ask it stops.</p>
<p>Held packages: <tt>update</tt> leaves the packages held in Silk's own list out of
sbopkg's upgrade. slackpkg, slapt-get and slapt-src upgrade all they offer there (Silk
says so when packages are held); slackpkg, slapt-get and sbopkg follow their own lists,
which <b>Hold selected</b> also fills.</p>
)"},
        {"Activity log and problems", R"(
<h2>Activity log</h2>
<p>Silk records what it does in <tt>~/.local/state/silk/silk.log</tt>: the versions of
the system and the tools when it starts, your actions and answers, every command, its
output and exit code, and the checks afterwards. Only you can read it. When it grows
beyond 4 MB it is renamed <tt>silk.log.1</tt> (up to <tt>.5</tt>; the oldest is
dropped).</p>
<p><b>If something goes wrong</b>, note roughly when it happened: the log shows exactly
what was done and what the tools answered. Start Silk as your normal user (not as
root), so that the log is the one in your home directory.</p>
)"},
    };
    return topics;
}

} // namespace

const std::vector<HelpTopic>& helpTopics(const std::string& language) {
    const std::string lang = language.substr(0, language.find_first_of("_.@"));
    if (lang == "de") return helpTopicsDe();
    if (lang == "es") return helpTopicsEs();
    if (lang == "fr") return helpTopicsFr();
    if (lang == "it") return helpTopicsIt();
    if (lang == "pt") return helpTopicsPt();
    return englishTopics();
}

} // namespace silk
