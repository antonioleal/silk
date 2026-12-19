# TODO

## SlackBuild for publishing

`slackbuild/` builds a package from the local source tree. For
SlackBuilds.org (`system/silk`, an update of 1.0.5) a separate SlackBuild
that downloads the release tarball is still to be written: DOWNLOAD and
MD5SUM in the .info, checked with sbolint and sbopkglint (from the
sbo-maintainer-tools SlackBuild), then submitted.

## Package information: a "Needs" tab

Right-clicking a package opens its information; add a tab after
"Needed by", called "Needs", listing the dependencies of that package.
Possible sources: REQUIRES of its SlackBuild (slackbuilds.h, also for the
whole tree) and, for any installed package, the shared libraries its
programs and libraries need and the packages that provide them (the same
scan as "Needed by", libcheck.h).
