// Silk - the GUI's side of the root helper: starts "pkexec silk --helper"
// (or the helper directly when Silk already runs as root) and exchanges the
// protocol lines described in helper.h with it.
#pragma once

#include <functional>
#include <memory>
#include <string>
#include <sys/types.h>
#include <thread>
#include <vector>

class wxEvtHandler;

// One running helper. A background thread reads what the helper sends; each
// line, and the helper's end, is handed to the callbacks on the GUI thread
// (through the owner's event queue), so they may use the GUI freely.
// Destroying the object closes the helper's input: the helper then stops
// whatever it runs and exits.
class HelperClient {
public:
    using LineFn = std::function<void(const std::string&)>;   // one protocol line
    using ExitFn = std::function<void()>;                     // the helper has ended

    // owner: the window whose event queue runs the callbacks.
    HelperClient(wxEvtHandler* owner, LineFn onLine, ExitFn onExit);
    ~HelperClient();

    // Starts the helper (pkexec asks for the password). With checkOnly, the
    // check-only helper ("--helper-check", no password; see helper.h).
    // Returns false, with the reason in error, when it cannot be started at
    // all; a refused password shows up later as the helper ending before
    // "R ready".
    bool Start(std::string& error, bool checkOnly = false);

    // Sends one request: the fields are joined with TABs (TABs, line feeds
    // and carriage returns inside a field become spaces). Returns false when
    // the helper is no longer there.
    bool Send(const std::vector<std::string>& fields);

    struct Shared;   // state shared with the reader thread

private:
    std::shared_ptr<Shared> m_sh;
    std::thread m_reader;
    int m_in = -1;
    pid_t m_pid = -1;
};
