// Silk - the main window: its declaration, shared by the files of the
// graphical interface (frame.cpp and the others in src/gui/ define its
// methods), with the jobs it queues for the helper.
#pragma once

#include "guiutil.h"
#include "pkglist.h"
#include "changelog.h"
#include "helperclient.h"
#include "parsers.h"

#include <wx/wx.h>
#include <wx/notebook.h>
#include <wx/srchctrl.h>
#include <wx/weakref.h>
#include <set>
#ifdef __WXGTK__
#include <gtk/gtk.h>
#endif

#include <ctime>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace silk::gui {

// What package information windows show besides the package itself: the
// installed packages, the dependencies and the shared libraries, as they
// were when the window was opened. Shared by a window and the ones opened
// from it, and kept while any of them is open.
struct PkgInfoSource {
    silk::InstalledMap installed;
    silk::ReverseIndex index;
    LibIndexPtr libs;
};
using PkgInfoSourcePtr = std::shared_ptr<const PkgInfoSource>;
class PkgInfoDialog;

// One request for the helper: a tool's action with its arguments, plus
// what to do with the result. Jobs are queued in SilkFrame::m_queue and run
// one at a time (RunNext); onDone is called with the finished job, its
// output and exit code; onDropped when it never ran or was cut short
// (authentication refused, helper lost, batch cancelled), with code
// kJobNotRun.
constexpr int kJobNotRun = 126;
struct Job {
    Job(ToolId t, std::string a = {}, std::vector<std::string> v = {})
        : tool(t), action(std::move(a)), args(std::move(v)) {}
    ToolId tool;
    std::string action;
    std::vector<std::string> args;
    bool keepOutput = false;
    bool modifiesSystem = false;
    // Output too long to show (a whole repository listing): kept for the
    // parser, summarized in the log; only lines about installed packages go
    // to the activity log.
    bool quiet = false;
    std::function<void(Job&)> onDone;
    std::function<void(Job&)> onDropped;
    std::vector<std::string> output;
    std::vector<PkgRow> rows;             // rows this job acts on
    int code = 0;
    time_t started = 0;
};

// The main window: the tabs (Slackware, Updates, Search, Installed), the
// log below them, the menus and the status bar. It owns the helper
// connection and the job queue, and checks after every batch that what the
// tools said they did really happened.
class SilkTray;

class SilkFrame : public wxFrame {
public:
    SilkFrame();

    // ---- the tray icon (SilkTray) calls these
    // Shows the main window (from the tray) and brings it to the front.
    void ShowFromTray();
    // Tray menu "Check for updates": a background check now.
    void TrayCheck();
    // Tray menu "Quit": ends Silk (asks first if a package manager is running).
    void QuitFromTray();
    // True while the tray icon is shown.
    bool TrayActive() const { return m_tray != nullptr; }
    // True while jobs are running.
    bool Busy() const { return m_busy; }

    // Ctrl + mouse wheel over the log: one point larger (step > 0) or smaller.
    void ZoomLog(int step) {
        SetLogFontSize(g_monoSize + step);
        SetStatusText(wxString::Format(wxPLURAL("Log font size: %d point", "Log font size: %d points", g_monoSize), g_monoSize));
    }
#ifdef __WXGTK__
    // True when a GTK widget is the log or inside it.
    bool IsLogWidget(GtkWidget* w) const {
        return m_logGtk && (w == m_logGtk || gtk_widget_is_ancestor(w, m_logGtk));
    }
    GtkWidget* m_logGtk = nullptr;

    // The log's vertical scroll position changed. It moved up while the text
    // and the visible height stayed the same: the user scrolled up, so new
    // output no longer pulls the view to the end. Back at the end, it does
    // again. Text growing, the oldest text being cut, Clear and a taller
    // window move it too, but never that way.
    void OnLogMoved(GtkAdjustment* a) {
        if (m_logUpdating) return;   // Freeze shows an empty view for a moment
        const double value = gtk_adjustment_get_value(a), upper = gtk_adjustment_get_upper(a),
                     page = gtk_adjustment_get_page_size(a);
        if (value < m_logValue && upper >= m_logUpper && page == m_logPage) m_logFollow = false;
        else if (value + page >= upper - 1) m_logFollow = true;
        m_logValue = value;
        m_logUpper = upper;
        m_logPage = page;
    }
    double m_logValue = 0, m_logUpper = 0, m_logPage = 0;
#endif
    // New log output scrolls to the end (false while the user reads further up).
    bool m_logFollow = true;
    bool m_logUpdating = false;   // Silk itself is changing the log text or styles

    // ---- used by the dialogs

    // True while a batch of jobs is running (the dialogs then wait).
    bool IsBusyNow() const { return m_busy; }
    // Called when a configuration-file job ends: its exit code and output.
    using ConfigDone = std::function<void(int code, const std::vector<std::string>& output)>;
    // Queues a pkgtools job (config-diff, config-merge, write-config, ...) on
    // the given paths; done is called with its result.
    void RunConfigJob(const std::string& action, const std::vector<std::string>& paths, ConfigDone done);
    // File > Review .new files: opens the dialog listing them.
    void ReviewNewConfigs();
    // File > Clean caches: opens the dialog.
    void CleanCaches();
    // File > Tool configuration: opens the editor of the tools' config files.
    void EditToolConfig();
    // File > Install package managers: slackpkg (Slackware's package), sbopkg
    // (its release package), and slapt-get and slapt-src (built from
    // SlackBuilds.org with sbopkg).
    void ChooseToolsToInstall();
    void InstallTools(bool slackpkg, bool sbopkg, bool slaptGet, bool slaptSrc);
    // First run (no silk.conf yet): offers to install slackpkg and sbopkg when
    // they are missing.
    void OfferMissingTools();
    // Help > Using Silk (F1): shows the help window, created on first use.
    void ShowHelp();
    // Help > About Silk: the version, the package managers found, the licence.
    void ShowAbout();
    // True when the tool is enabled in the Preferences (installed or not).
    bool ToolEnabled(ToolId id) const;
    // The tool's place in the order of Preferences (0 = first; after all
    // others when it is not listed).
    size_t ToolRank(ToolId id) const;
    // The colour of a tool in the lists and the log (wxNullColour if none).
    wxColour ColourFor(ToolId id) const;
    // Opens the package information window for an installed package (or
    // raises the one already open). Several can be open at once, and they do
    // not block the main window. owner: a modal dialog it is opened from (the
    // dependency tree); above it only a modal window takes input, so the
    // window is then shown modal, on top of owner. Without owner it belongs to
    // the main window and is not modal.
    void ShowPackageInfo(const PkgRow& row, wxWindow* owner = nullptr);
    // Opens the window for the package name, with the data in source. With
    // from (the window where the package was clicked), the new one is placed
    // a little below and right of it, the same size and on the same tab (and
    // modal on top of it when it is modal); without it, centred on the main
    // window, on tab (if given), modal on top of owner when given.
    void OpenPackageInfo(const std::string& name, const PkgRow* row, PkgInfoSourcePtr source,
                         PkgInfoDialog* from, const wxString& tab = wxString(), const wxRect& where = wxRect(),
                         wxWindow* owner = nullptr);
    std::vector<wxWeakRef<wxDialog>> m_infoWindows;   // the ones open (PkgInfoDialog; null once closed)
    // Opens the package information windows again (after dark mode changed).
    void ReopenInfoWindows();
    // File > Missing libraries: opens the window (not modal), or raises it.
    void ShowMissingLibs();
    wxWeakRef<wxDialog> m_libsWindow;   // null when not open

private:
    // ---- configuration
    // Reads silk.conf into m_tools, m_refreshDefault and the log font size.
    void LoadConfig();
    // Writes the current settings back to silk.conf.
    void SaveConfig();
    // The enabled tools that are installed, in order. An enabled tool that
    // is missing is mentioned in the log once per session.
    std::vector<ToolId> ActiveTools();
    std::set<ToolId> m_missingNoted;   // enabled tools found missing, already mentioned
    bool m_firstRun = false;           // silk.conf did not exist when Silk started

    // ---- tray icon and automatic update checks (Preferences)
    SilkTray* m_tray = nullptr;        // the tray icon, while it is shown
    bool m_trayOn = false;             // Preferences: show the tray icon
    bool m_autoCheck = false;          // Preferences: check for updates automatically
    int m_autoHours = 24;              // ... every so many hours
    int m_makeJobs = 0;                // MAKEFLAGS=-jN for builds; 0 = not set by Silk
    std::string m_language;            // the interface language chosen ("pt", ...); empty = the system's
    long long m_lastAutoCheck = 0;     // when updates were last checked (seconds since 1970)
    time_t m_startTime = 0;            // when Silk started
    time_t m_lastAutoAttempt = 0;      // when an automatic check last could not start
    int m_autoTicks = 0;               // timer ticks since the last look at the interval
    bool m_quitting = false;           // File > Quit or tray Quit: closing ends Silk
    bool m_checkRunning = false;       // the running batch checks for updates
    bool m_checkBackground = false;    // ... in the background (tray or automatic)
    bool m_checkError = false;         // ... and something in it failed
    std::set<ToolId> m_checkFailedTools;   // tools that could not check (the Updates list lacks them)
    bool m_checked = false;            // updates were checked in this session
    bool m_checkFailed = false;        // the last check failed
    bool m_helperCheckOnly = false;    // the running helper is the check-only one
    bool m_checkerNoted = false;       // "the checker cannot run" was logged
    bool m_otherToolsNoted = false;    // "another package tool is at work" was logged (background checks)
    // Shows, updates or removes the tray icon: red when the Updates list has
    // rows, with a tooltip saying how many or what is going on.
    void UpdateTray();
    // The tray library falls back to an old-style (XEmbed) icon when Silk
    // starts before the desktop's tray (at login) and does not notice the
    // tray appearing later; it shows both icons once Silk changes the icon.
    // So Silk watches for the tray ("StatusNotifierHostRegistered") and then
    // makes its icon again, which removes the fallback icon.
    unsigned m_trayHostWatch = 0;      // the D-Bus signal subscription, 0 when none
    GDBusConnection* m_sessionBus = nullptr;
    void WatchTrayHost();
    void RecreateTray();
    // Removes the tray icon now (see the definition for why not later).
    void DropTray();
    // Checks for updates: refreshes (always in the background, else as the
    // Updates tab says) and lists upgrades and new packages of every active
    // tool into the Updates list. In the background it does not switch tabs,
    // shows no message boxes, and uses the check-only helper (no password)
    // unless the full helper already runs. Returns false when it did not start.
    bool StartUpdateCheck(bool background);
    // Before a batch: whether another package tool is at work outside Silk
    // (or slackpkg left a lock). Asks Cancel / Run anyway; a background
    // check is skipped with a log line instead. Returns whether to go on.
    bool OtherToolsAllowed(bool background);
    // Called every minute: starts an automatic check when it is due.
    void AutoCheckTick();
    // True when a background check can get root without a password: the
    // full helper already runs, Silk runs as root, or polkit has Silk's
    // check action for this program. Otherwise why says what is missing.
    bool CanCheckInBackground(wxString& why);
    wxDialog* m_help = nullptr;        // Help > Using Silk, created on first use
    // Status bar: the enabled tools with their numbers, "(not installed)"
    // for missing ones. Also brings the mirror status up to date.
    void UpdateStatusBar();
    // ---- mirror status (mirrorstatus.h), in the status bar's right field
    // When the active tools' data was refreshed, or how many warnings there
    // are about their mirrors (amber); each tool's mirrors, dates and the
    // warnings in its tooltip. A click writes the same to the log.
    void UpdateMirrorStatus();
    void PlaceMirrorStatus();   // keeps the label in the right field
    void LogMirrorStatus();
    wxString m_mirrorDetails;                // each mirror's lines, as in the tooltip
    std::vector<wxString> m_mirrorWarnings;
    wxStaticText* m_mirrorInfo = nullptr;
    std::vector<std::string> m_refreshProblems;   // what went wrong in the last check's refreshes

    // ---- UI: each Make...Page builds one tab and returns it
    wxPanel* MakeUpdatesPage(wxWindow* parent);
    wxPanel* MakeSearchPage(wxWindow* parent);
    wxPanel* MakeInstalledPage(wxWindow* parent);
    wxPanel* MakeDistroPage(wxWindow* parent);
    // Fills the Slackware tab from the release data and the installed packages.
    void BuildDistroRows();
    // The tool that installs Slackware's own packages: slackpkg or
    // slapt-get, whichever comes first among the enabled and installed
    // tools; Pkgtools when neither.
    ToolId DistroInstaller() const;
    // A row of "Select all" / "Select none" buttons for list, with the tab's
    // action button on the right (disabled while busy).
    wxSizer* MakeSelectButtons(wxWindow* parent, PkgList* list, wxButton* action);
    // Enables or disables the actions and the Cancel button while jobs run.
    void SetBusy(bool busy);
    // Refreshes the "N packages, M selected" labels of every tab.
    void UpdateCounts();

    // ---- actions
    // Updates tab: (optionally refreshes and) asks every active tool for
    // upgrades and new packages, filling the list.
    void OnCheckUpdates();
    // Search tab: searches the term with every active tool.
    void OnSearch();
    // The action button of a tab (Install/Upgrade/Remove): collects the
    // ticked rows, works out the dependencies, asks for confirmation and
    // queues the jobs. verb names the action in the dialogs.
    void OnApply(PkgList* list, const wxString& verb);
    // Before a batch: warns when a file system the tools write to (downloads,
    // build directories, /) has less free space than advised (caches.h), and
    // asks whether to start anyway. Returns whether to go on.
    bool SpaceAllowed(const std::vector<ToolId>& tools);
    // Held packages (holds.h), on the Slackware, Updates, Search and Installed tabs:
    // "Hold selected" adds the ticked packages to Silk's own list (any tool,
    // installed packages too) and, for a row of a tool that keeps one, to
    // that tool's list (written through the helper, write-config) so the
    // tool leaves it out in the terminal too; on the Slackware tab, to both
    // slackpkg's and slapt-get's (those enabled). "Held..." lists the held
    // packages and releases the chosen ones from every list.
    void OnHoldSelected(PkgList* list);
    void OnShowHeld();
    // Puts the two buttons into a tab's button row (from MakeSelectButtons),
    // left of its action button.
    void AddHoldButtons(wxWindow* parent, wxSizer* buttons, PkgList* list);
    // rows without the packages in Silk's list (logged), for the Updates tab
    std::vector<PkgRow> WithoutHeld(std::vector<PkgRow> rows, ToolId tool);
    // Writes new contents of the tools' hold lists (tool -> contents), one
    // job per file; what tells the log what was done ("Held", "Released"),
    // names lists the packages per tool, and done runs for each file written.
    void WriteHolds(const std::map<ToolId, std::string>& contents, const wxString& what,
                    const std::map<ToolId, std::vector<std::string>>& names,
                    std::function<void(ToolId)> done);
    // Simulations run as the user (no root needed) before the confirmation:
    // what slapt-src would also build, and what slapt-get would also
    // install, upgrade or remove. problem receives the tool's message when
    // it cannot resolve the request.
    std::vector<std::string> SlaptSrcDependencies(const std::vector<std::string>& names, std::string& problem);
    silk::SlaptGetSimulation SlaptGetSimulate(const std::vector<std::string>& names, std::string& problem);
    // Rereads the installed packages and the series; refills the Installed
    // and Slackware tabs.
    void ReloadInstalled();
    // The Cancel button: clears the queue and interrupts the running job
    // (asking first when it is changing the system).
    void OnCancel();
    // Edit > Preferences: shows the dialog and applies and saves the result.
    void OnPreferences();
    // Sets the font size (6-24 points) of the log and the other monospace
    // text, restyling what is already shown.
    void SetLogFontSize(int points);
    // Warns in the log about enabled tools whose installed version is not
    // one Silk was tested with.
    void WarnToolVersions();
    // Writes the system, the enabled tools and their versions to the
    // activity log at the start of the session.
    void LogSession();
    // Closing the window: asks first if a job runs, saves the settings and
    // stops the helper.
    void OnClose(wxCloseEvent& e);

    // ---- jobs / helper
    // Adds a job to the queue and starts it if nothing runs.
    void Enqueue(Job job);
    // Starts the next queued job, starting the helper first when needed;
    // ends the batch when the queue is empty.
    void RunNext();
    // One line from the helper (see helper.h): ready, command, output,
    // progress, data or exit code.
    void OnHelperLine(const std::string& line);
    // The helper has ended: before "ready" means authentication failed;
    // otherwise the running job is finished as failed.
    void OnHelperExit();
    // The running job has ended with the exit code: calls its onDone and
    // runs the next one.
    void FinishJob(int code);
    // Empties the queue (and drops the running job too when alsoCurrent),
    // calling onDropped of each job, so a dialog waiting for one goes on.
    void DropJobs(bool alsoCurrent);
    // Removes one tool's jobs from the queue (not the current one).
    void DropToolJobs(ToolId tool);
    // The queue is empty: rereads what is installed, verifies the batch
    // (VerifyApplied), updates the lists and shows the notes.
    void BatchFinished();
    // After an install or upgrade: notes about a kernel update (initrd,
    // boot loader) and new .new configuration files.
    void PostInstallChecks(const Job& job);

    // ---- log
    // Adds text to the log panel in the style of its kind (and the tool's
    // colour for commands), and writes it to the activity log. The text is
    // shown at the next timer tick (FlushLog).
    void Log(const wxString& text, int kind, ToolId tool = ToolId::Pkgtools);
    // Appends the pending log text to the panel and scrolls to the end;
    // keeps the panel below about 2 million characters.
    void FlushLog();
    void AppendLogInPlace(const wxString& text);
    // Every 100 milliseconds: moves the progress bar while busy and
    // flushes the log.
    void OnTimer(wxTimerEvent&);

    enum LogKind { LogOutput, LogCommand, LogInfo, LogError, LogWarning };

    bool m_refreshDefault = true;   // "refresh first" from the settings
    bool m_darkMode = false;        // Preferences > Dark mode
    std::vector<ToolCfg> m_tools;   // the four managers, in execution order

    // the tabs and their controls
    wxNotebook* m_book = nullptr;
    wxWindow* m_updatesPage = nullptr;
    PkgList* m_updates = nullptr;
    PkgList* m_search = nullptr;
    PkgList* m_installed = nullptr;
    PkgList* m_distro = nullptr;
    wxChoice* m_seriesChoice = nullptr;
    // The Installed tab's filters: a Slackware series, or a SlackBuilds.org
    // category (choosing one sets the other back to All).
    wxChoice* m_installedSeries = nullptr;
    wxChoice* m_installedCategory = nullptr;
    wxCheckBox* m_onlyMissing = nullptr;
    wxSearchCtrl* m_distroFilter = nullptr;
    wxStaticText* m_distroInfo = nullptr;
    wxStaticText* m_distroNote = nullptr;
    wxCheckBox* m_refreshFirst = nullptr;
    wxSearchCtrl* m_searchBox = nullptr;
    wxSearchCtrl* m_filterBox = nullptr;
    wxStaticText* m_updatesInfo = nullptr;
    wxStaticText* m_searchInfo = nullptr;
    wxStaticText* m_installedInfo = nullptr;
    std::vector<wxWindow*> m_actionWidgets;   // disabled while busy
    // the log and the progress line below it
    wxTextCtrl* m_log = nullptr;
    wxGauge* m_gauge = nullptr;
    wxStaticText* m_jobText = nullptr;
    void SetJobText(const wxString& text);   // the label, and the whole line as its tooltip
    wxButton* m_cancel = nullptr;
    wxTimer m_timer;

    // Log text waiting for FlushLog. Consecutive pieces with the same kind
    // and tool (the same style) are joined into one segment.
    struct LogSeg {
        int kind;
        ToolId tool;
        wxString text;
    };
    std::vector<LogSeg> m_pendingLog;
    // The text in the log panel, by style: where each run starts and ends.
    // Kept to restyle it when the colours change (RestyleLog).
    struct LogSpan {
        long start, end;
        int kind;
        ToolId tool;
    };
    std::vector<LogSpan> m_logSpans;
    // The style of log text of a kind (and tool, for commands).
    wxTextAttr LogAttr(int kind, ToolId tool) const;
    // Gives the text already in the log the current colours (after dark
    // mode or a tool colour changed).
    void RestyleLog();

    silk::InstalledMap m_installedMap;   // what is installed now
    silk::ChangeLogCache m_changeLogs;   // read again at each update check (the refresh downloads them)
    silk::SeriesMap m_series;   // Slackware series of the official packages
    // Short descriptions of the Slackware packages (from the package list of
    // the Slackware tab), for slackpkg's search, which gives none.
    std::map<std::string, std::string> m_slackDescriptions;
    // The series of a row, only for Slackware's own packages.
    std::string SeriesOf(const PkgRow& r) const;
    // The SlackBuilds.org category of a row ("games", "system"), only for
    // SlackBuilds: rows of sbopkg and slapt-src, and packages built by an
    // SBo script (build tag _SBo).
    std::string CategoryOf(const PkgRow& r) const;
    // What the "Series / Category" column shows: the series, or else the
    // category.
    std::string GroupOf(const PkgRow& r) const;
    // Fill r.description as the Slackware tab shows it, from the package
    // lists when the tool gave none (sbopkg, slackpkg, upgrade lists).
    void FillDescription(PkgRow& r) const;
    // The origin shown in the Installed tab: originOf(build), except that a
    // plain numeric build of a package Slackware does not ship is unknown
    // (empty), as is a build without a number.
    std::string OriginOf(const std::string& name, const std::string& build) const;
    std::deque<Job> m_queue;               // jobs waiting to run
    std::unique_ptr<Job> m_current;        // the running job
    std::unique_ptr<HelperClient> m_helper;
    bool m_helperReady = false;            // the helper said "R ready"
    bool m_busy = false;                   // a batch is running
    bool m_newConfigsPending = false;   // an install left new .new files
    bool m_installedDirty = false;      // a job changed the installed packages
    bool m_cancelRequested = false;
    std::vector<wxString> m_batchNotes;   // shown when the batch ends
    std::vector<PkgRow> m_applied;   // rows acted on in this batch, verified at the end
    time_t m_batchStart = 0;          // when the current batch was confirmed
    // Checks against the package database that every operation of the batch
    // really happened, and reports the ones that did not.
    void VerifyApplied();
    // Rescans the installed programs and libraries in the background (at
    // startup and after every batch that changed packages) and keeps the
    // result for the "Needed by" tab and the removal warning. With warn,
    // programs and libraries (not plugins) that need a missing library are
    // reported in the log.
    void RefreshLibIndex(bool warn);
    // The library index, up to date: the kept one, or (while a rescan is
    // still running) a new scan done now, with a busy cursor.
    LibIndexPtr LibIndexNow();
    LibIndexPtr m_libIndex;
    bool m_libIndexFresh = false;   // m_libIndex matches the installed packages
    int m_libIndexGen = 0;          // counts rescans; only the latest one counts
    std::shared_ptr<AsyncTarget> m_async;   // background results for this window
};

} // namespace silk::gui
