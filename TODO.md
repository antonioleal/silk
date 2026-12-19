# TODO

## SlackBuild for publishing

`slackbuild/` builds a package from the local source tree. For
SlackBuilds.org (`system/silk`, an update of 1.0.5) a separate SlackBuild
that downloads the release tarball is still to be written: DOWNLOAD and
MD5SUM in the .info, checked with sbolint and sbopkglint (from the
sbo-maintainer-tools SlackBuild), then submitted.

## Dark mode: button icons too dark

In dark mode the icons of the OK / Cancel buttons (and probably other stock
buttons) are too dark to see well. They likely come from the icon theme
(breeze) chosen for a light background; check whether GTK picks the
symbolic/dark icon variant when Silk switches to dark mode.
