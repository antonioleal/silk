// Silk - entry point. One executable:
//   silk                      graphical interface
//   silk <command> [...]      terminal mode (see silk --help)
//   silk --helper             privileged helper, started by the GUI via pkexec
#include "cli.h"
#include "helper.h"

#include <wx/init.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

int main(int argc, char** argv) {
    if (argc == 2 && std::strcmp(argv[1], "--helper") == 0) return silk::runHelper();
    if (argc > 1) return silk::runCli(argc, argv);

    const char* x11 = std::getenv("DISPLAY");
    const char* wayland = std::getenv("WAYLAND_DISPLAY");
    if ((!x11 || !*x11) && (!wayland || !*wayland)) {
        std::fprintf(stderr, "silk: no graphical display available.\n"
                             "Use the terminal mode instead, see 'silk --help'.\n");
        return 1;
    }
    return wxEntry(argc, argv);
}
