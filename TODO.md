# TODO

## SlackBuild for publishing

`slackbuild/` builds a package from the local source tree. For
SlackBuilds.org (`system/silk`, an update of 1.0.5) a separate SlackBuild
that downloads the release tarball is still to be written: DOWNLOAD and
MD5SUM in the .info, checked with sbolint and sbopkglint (from the
sbo-maintainer-tools SlackBuild), then submitted.

## C++20 keyword `requires`

`SlackBuild::requires` (`src/slackbuilds.h`) is fine in C++17 but is a
keyword in C++20; GCC warns about it (-Wc++20-compat). Rename the member
(e.g. `deps`) in `src/` and `tests/`.

## Note on wxWidgets' optional libraries

wxWidgets links libmspack and gnome-vfs when they are present at its build
time. If they are removed later, linking Silk fails with "libmspack.so.0 /
libgnomevfs-2.so.0 ... not found" and undefined `mspack_*` references. Add a
note to `slackbuild/README`: install libmspack and gnome-vfs (SBo), or
rebuild wxWidgets without them.
