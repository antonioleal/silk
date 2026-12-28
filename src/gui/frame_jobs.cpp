// Silk - the job queue: running the package managers through the helper one
// job at a time, reading their output, and checking after each batch that
// what they said they did really happened.
#include "frame.h"

#include "activitylog.h"
#include "config.h"
#include "libcheck.h"
#include "mirrorstatus.h"
#include "newconfig.h"
#include "helper.h"

#include <map>
#include <set>

namespace silk::gui {

// ------------------------------------------------------------ jobs

void SilkFrame::RunConfigJob(const std::string& action, const std::vector<std::string>& paths, ConfigDone done) {
    Job j(ToolId::Pkgtools, action, paths);
    j.keepOutput = true;
    j.onDone = [done](Job& j) {
        if (done) done(j.code, j.output);
    };
    j.onDropped = j.onDone;   // the dialog that asked must not wait for ever
    Enqueue(std::move(j));
}

void SilkFrame::DropJobs(bool alsoCurrent) {
    std::vector<Job> dropped;
    if (alsoCurrent && m_current) dropped.push_back(std::move(*m_current));
    if (alsoCurrent) m_current.reset();
    for (auto& j : m_queue) dropped.push_back(std::move(j));
    m_queue.clear();
    for (auto& j : dropped)
        if (j.onDropped) {
            j.code = kJobNotRun;
            j.onDropped(j);
        }
}

void SilkFrame::DropToolJobs(ToolId tool) {
    std::deque<Job> kept;
    std::vector<Job> dropped;
    for (auto& j : m_queue)
        if (j.tool == tool) dropped.push_back(std::move(j));
        else kept.push_back(std::move(j));
    m_queue.swap(kept);
    for (auto& j : dropped)
        if (j.onDropped) {
            j.code = kJobNotRun;
            j.onDropped(j);
        }
}

void SilkFrame::Enqueue(Job job) {
    m_queue.push_back(std::move(job));
    RunNext();
}

void SilkFrame::RunNext() {
    if (m_current) return;
    if (m_queue.empty()) {
        if (m_busy) BatchFinished();
        return;
    }
    SetBusy(true);
    const Job& next = m_queue.front();
    const bool checkJob = silk::isCheckAction(silk::toolName(next.tool), next.action, next.args);
    if (m_helper && m_helperCheckOnly && !checkJob) {   // the check-only helper cannot do this one
        m_helper.reset();
        m_helperReady = false;
        m_helperCheckOnly = false;
    }
    if (!m_helper) {
        const bool checkOnly = checkJob && m_checkRunning && m_checkBackground && geteuid() != 0;
        m_helper = std::make_unique<HelperClient>(
            this, [this](const std::string& l) { OnHelperLine(l); }, [this] { OnHelperExit(); });
        std::string err;
        if (!m_helper->Start(err, checkOnly)) {
            Log(U(err) + "\n", LogError);
            m_helper.reset();
            DropJobs(false);
            if (m_checkRunning) m_checkError = true;
            BatchFinished();
            return;
        }
        m_helperCheckOnly = checkOnly;
        if (checkOnly) {
            SetJobText(_("Starting the update check..."));
            Log(_("Starting the update checker (it only refreshes and lists updates; no password needed)...") + "\n",
                LogInfo);
        } else {
            SetJobText(_("Waiting for authentication..."));
            Log(_("Requesting administrator privileges...") + "\n", LogInfo);
        }
        return;
    }
    if (!m_helperReady) return;

    m_current = std::make_unique<Job>(std::move(m_queue.front()));
    m_queue.pop_front();
    m_current->started = time(nullptr);
    std::vector<std::string> fields = {"RUN", silk::toolName(m_current->tool), m_current->action};
    fields.insert(fields.end(), m_current->args.begin(), m_current->args.end());
    {
        std::string req = std::string(silk::toolName(m_current->tool)) + " " + m_current->action;
        if (m_current->action == "write-config" && m_current->args.size() == 2)
            req += " " + m_current->args[0] + " (" + std::to_string(m_current->args[1].size() / 2) + " bytes)";
        else
            for (const auto& a : m_current->args) req += " " + a;
        silk::activity::write("REQUEST", req);
    }
    // TRANSLATORS: a tool and its command, e.g. "Running sbopkg upgrade..."
    SetJobText(wxString::Format(_("Running %s %s..."), silk::toolName(m_current->tool),
                                         U(m_current->action)));
    if (!m_helper->Send(fields)) {
        Log(_("Lost connection to the helper.") + "\n", LogError);
        m_helper.reset();
        m_helperReady = false;
        DropJobs(true);
        BatchFinished();
    }
}

void SilkFrame::OnHelperLine(const std::string& line) {
    if (line.size() < 2 || line[1] != '\t') {   // e.g. a pkexec error message
        Log(U(silk::stripAnsi(line)) + "\n", LogInfo);
        return;
    }
    char tag = line[0];
    std::string text = line.substr(2);
    switch (tag) {
    case 'R': {
        m_helperReady = true;
        Log((m_helperCheckOnly ? _("Update checker ready.") : _("Administrator privileges granted.")) + "\n", LogInfo);
        static const char* proxies[] = {"http_proxy", "https_proxy", "ftp_proxy", "no_proxy",
                                        "HTTP_PROXY", "HTTPS_PROXY", "FTP_PROXY", "NO_PROXY"};
        for (const char* p : proxies) {
            wxString v;
            if (wxGetEnv(p, &v) && !v.empty()) m_helper->Send({"ENV", p, S(v)});
        }
        if (m_makeJobs > 0) {   // Preferences > Building (a tool's own .conf still wins)
            m_helper->Send({"ENV", "MAKEFLAGS", silk::makeflagsFor(m_makeJobs)});
        }
        RunNext();
        break;
    }
    case 'C':
        Log("Silk> " + U(text) + "\n", LogCommand, m_current ? m_current->tool : ToolId::Pkgtools);
        break;
    case 'O': {
        std::string clean = silk::stripAnsi(text);
        if (m_current && m_current->keepOutput) m_current->output.push_back(clean);
        if (m_current && m_current->quiet) {   // summarized when the job ends
            // "name:version - description": keep the lines of installed packages
            size_t colon = clean.find(':');
            if (colon != std::string::npos && m_installedMap.count(clean.substr(0, colon)))
                silk::activity::write("OUT", clean);
            break;
        }
        Log(U(clean) + "\n", LogOutput);
        break;
    }
    case 'P': {
        wxString p = U(silk::trim(silk::stripAnsi(text)));
        if (p.length() > 90) p = p.Left(90) + "...";
        if (m_current) SetJobText(wxString::Format("%s: %s", silk::toolName(m_current->tool), p));
        break;
    }
    case 'D':   // file contents for the GUI only: kept with the job, never logged
        if (m_current) m_current->output.push_back(std::string("\x01") + "DATA " + text);
        break;
    case 'X':
        FinishJob(atoi(text.c_str()));
        break;
    default:
        break;
    }
}

void SilkFrame::FinishJob(int code) {
    if (!m_current) return;
    std::unique_ptr<Job> job = std::move(m_current);
    job->code = code;
    silk::activity::write("EXIT", std::string(silk::toolName(job->tool)) + " " + job->action + " -> exit code " +
                                      std::to_string(code));
    if (job->quiet)
        Log(wxString::Format(wxPLURAL("(%zu line of output; only those about installed packages are kept in the "
                                      "activity log)",
                                      "(%zu lines of output; only those about installed packages are kept in the "
                                      "activity log)",
                                      job->output.size()),
                             job->output.size()) +
                "\n",
            LogInfo);
    // slackpkg exits with 20 when there is nothing to upgrade/install
    bool nothingToDo = (job->tool == ToolId::Slackpkg && code == 20) || (job->action == "config-diff" && code == 1);
    if (m_checkRunning && code != 0 && !nothingToDo) {
        m_checkError = true;
        m_checkFailedTools.insert(job->tool);
    }
    if (code != 0 && !job->modifiesSystem && !nothingToDo)
        Log(wxString::Format(_("(%s %s exited with code %d)"), silk::toolName(job->tool), U(job->action), code) + "\n",
            LogInfo);
    if (job->onDone) job->onDone(*job);
    if (job->tool == ToolId::Slackpkg)
        for (const auto& l : job->output)
            if (l.find("You need the GPG key") != std::string::npos) {
                m_batchNotes.push_back(_("slackpkg cannot check package signatures because the Slackware GPG "
                                         "key is not installed. Run 'slackpkg update gpg' as root once."));
                break;
            }
    // slackpkg 16 does nothing (and exits 0) while slackpkg.conf is older than it
    if (job->tool == ToolId::Slackpkg)
        for (const auto& l : job->output)
            if (l.find("Your slackpkg.conf is outdated") != std::string::npos) {
                if (m_checkRunning) {
                    m_checkError = true;
                    m_checkFailedTools.insert(job->tool);
                }
                m_batchNotes.push_back(_("slackpkg did nothing: its slackpkg.conf is outdated. Merge "
                                         "/etc/slackpkg/slackpkg.conf.new into it (File > Configuration files (.new)); "
                                         "if there is no .new file, compare it with the one in the slackpkg package."));
                break;
            }
    if (job->modifiesSystem) {
        m_installedDirty = true;
        PostInstallChecks(*job);
    }
    if (m_cancelRequested) DropJobs(false);
    RunNext();
}

void SilkFrame::OnHelperExit() {
    bool wasReady = m_helperReady, checker = m_helperCheckOnly;
    m_helper.reset();
    m_helperReady = false;
    m_helperCheckOnly = false;
    if (m_checkRunning) m_checkError = true;
    if (!wasReady && checker)
        Log(_("The update checker could not start: polkit refused it (is Silk's polkit policy installed?)") + "\n",
            LogError);
    else if (!wasReady)
        Log(_("Could not obtain administrator privileges (authentication cancelled or failed).") + "\n", LogError);
    else if (m_current)
        Log(_("The helper process terminated unexpectedly.") + "\n", LogError);
    DropJobs(true);
    BatchFinished();
}

void SilkFrame::BatchFinished() {
    SetBusy(false);
    m_cancelRequested = false;
    if (m_installedDirty) {
        m_installedDirty = false;
        ReloadInstalled();
        VerifyApplied();
        RefreshLibIndex(true);
        // Drop updates that are now installed, whichever tool offered them.
        m_updates->Transform([this](PkgRow& r) {
            auto it = m_installedMap.find(r.name);
            r.installed = it == m_installedMap.end() ? "" : silk::versionOf(it->second);
            return !silk::isSatisfied(r, m_installedMap);
        });
        m_search->Transform([this](PkgRow& r) {
            auto it = m_installedMap.find(r.name);
            r.installed = it == m_installedMap.end() ? "" : silk::versionOf(it->second);
            if (silk::isSatisfied(r, m_installedMap)) r.checked = false;
            return true;
        });
    }
    if (!m_batchNotes.empty()) {
        wxString all;
        std::set<wxString> said;   // each job of a tool may report the same thing
        for (const auto& n : m_batchNotes)
            if (said.insert(n).second) all += n + "\n\n";
        m_batchNotes.clear();
        Log(all, LogError);
        if (IsShown()) MessageBox(all, _("Silk - attention needed"), wxOK | wxICON_WARNING, this);
    }
    if (m_newConfigsPending) {
        m_newConfigsPending = false;
        Log(_("New configuration files (.new) were installed.") + "\n", LogInfo);
        if (MessageBox(_("The packages installed new versions of configuration files you have changed "
                           "(.new files).\nReview them now?"),
                         _("Configuration files"), wxYES_NO | wxICON_QUESTION, this) == wxYES)
            CallAfter([this] { ReviewNewConfigs(); });
    }
    if (m_checkRunning) {
        m_checkRunning = false;
        m_checkBackground = false;
        m_checked = true;
        m_checkFailed = m_checkError;
        UpdateCounts();   // names the tools that could not check
        m_lastAutoCheck = time(nullptr);   // the next automatic check counts from here
        SaveConfig();
        // what the refreshes did not report themselves: an outdated mirror
        std::vector<silk::MirrorInfo> mirrors;
        for (ToolId t : ActiveTools())
            for (auto& m : silk::readMirrors(t)) mirrors.push_back(std::move(m));
        for (const auto& w : silk::mirrorWarnings(mirrors, time(nullptr))) Log(U(w) + "\n", LogWarning);
        UpdateMirrorStatus();
    }
    if (m_helperCheckOnly) {   // the check-only helper is not kept between checks
        m_helper.reset();
        m_helperReady = false;
        m_helperCheckOnly = false;
    }
    UpdateTray();
}

void SilkFrame::RefreshLibIndex(bool warn) {
    m_libIndexFresh = false;
    int gen = ++m_libIndexGen;
    BuildLibIndexInBackground(m_async, [this, warn, gen](LibIndexPtr index) {
        if (gen == m_libIndexGen) {
            m_libIndex = index;
            m_libIndexFresh = true;
        }
        if (!warn) return;
        std::map<std::string, std::vector<const silk::MissingLib*>> byPackage;
        for (const auto& m : index->check.missing)
            if (!m.plugin) byPackage[m.package].push_back(&m);
        if (byPackage.empty()) return;
        wxString text = _("Missing libraries: these programs or libraries will not start or load:") + "\n";
        for (const auto& kv : byPackage) {
            std::set<std::string> fixes;
            for (const auto* m : kv.second) fixes.insert(silk::fixText(*m));
            wxString libs;
            for (const auto* m : kv.second) libs += (libs.empty() ? "" : ", ") +
                                                      // TRANSLATORS: a program and a shared library it needs
                                                      wxString::Format(_("%s needs %s"), U(m->file), U(m->library));
            text += "  " + U(kv.first) + ": " + libs + "\n";
            for (const auto& f : fixes) text += "    -> " + U(f) + "\n";
        }
        text += _("See File > Missing libraries.") + "\n";
        Log(text, LogWarning);
    });
}

void SilkFrame::SetJobText(const wxString& text) {
    if (text == m_jobText->GetLabel()) return;
    m_jobText->SetLabel(text);
    m_jobText->SetToolTip(text == _("Ready") ? wxString() : text);
}

LibIndexPtr SilkFrame::LibIndexNow() {
    if (!m_libIndexFresh || !m_libIndex) {
        wxBusyCursor busy;
        m_libIndex = std::make_shared<silk::LibIndex>(silk::buildLibIndex());
        m_libIndexFresh = true;
        ++m_libIndexGen;   // a rescan still running is no newer than this
    }
    return m_libIndex;
}

// Check against /var/lib/pkgtools/packages that every requested operation
// really happened (tools may exit 0 after a failed build, or non-zero when
// there was nothing to do).
void SilkFrame::VerifyApplied() {
    if (m_applied.empty()) return;
    wxString failed, shown;   // all the failures, and the first ones for the message box
    const int maxShown = 20;
    int nFailed = 0;
    for (const auto& r : m_applied) {
        bool ok;
        if (r.op == "remove") {
            ok = !wxFileExists("/var/lib/pkgtools/packages/" + U(r.id));
        } else if (r.op == "rebuild" || r.op == "reinstall") {   // its package record must be newer than the batch start
            auto it = m_installedMap.find(r.name);
            struct stat st;
            ok = it != m_installedMap.end() &&
                 stat(("/var/lib/pkgtools/packages/" + it->second).c_str(), &st) == 0 &&
                 st.st_mtime >= m_batchStart - 1;
        } else {
            ok = silk::isSatisfied(r, m_installedMap);
        }
        if (!ok) {
            wxString line = wxString::Format("\n  %s %s (%s)", U(r.op), U(r.name),
                                             r.tool == ToolId::Pkgtools ? "removepkg" : silk::toolName(r.tool));
            failed += line;
            if (++nFailed <= maxShown) shown += line;
        }
    }
    if (nFailed) {
        wxString head = wxString::Format(wxPLURAL("%d operation did not complete:", "%d operations did not complete:",
                                                  nFailed),
                                         nFailed);
        if (nFailed > maxShown) {
            // a long list would not fit on the screen: all of it goes to the log
            Log(head + failed + "\n", LogError);
            shown += "\n  " + wxString::Format(wxPLURAL("... and %d more (see the log)", "... and %d more (see the log)",
                                                         nFailed - maxShown),
                                                nFailed - maxShown);
        }
        m_batchNotes.push_back(head + shown + "\n" + _("See the log for the tool's messages."));
    } else
        Log(wxString::Format(wxPLURAL("Verified: the operation completed.", "Verified: all %zu operations completed.",
                                      m_applied.size()),
                             m_applied.size()) +
                "\n",
            LogInfo);
    m_applied.clear();
}

void SilkFrame::PostInstallChecks(const Job& job) {
    if (job.action == "remove") return;
    bool kernel = false;
    for (const auto& l : job.output)
        if (l.find("kernel image was updated") != std::string::npos) kernel = true;
    // A kernel package asked for counts only when its package record is
    // new: a refused or failed job changed nothing.
    silk::InstalledMap now;
    for (const auto& a : job.args) {
        if (kernel || a.rfind("kernel-", 0) != 0) continue;
        if (now.empty()) now = silk::readInstalled();
        auto it = now.find(a);
        struct stat st;
        if (it != now.end() && stat(("/var/lib/pkgtools/packages/" + it->second).c_str(), &st) == 0 &&
            st.st_mtime >= job.started - 1)
            kernel = true;
    }
    if (kernel)
        m_batchNotes.push_back(_("A kernel package was upgraded. Update your initrd and boot loader "
                                 "(e.g. geninitrd, lilo/eliloconfig or grub-mkconfig) before rebooting."));

    // .new configuration files installed by this job (reviewed when the batch ends)
    if (!silk::findNewConfigs(job.started - 1).empty()) m_newConfigsPending = true;
}

} // namespace silk::gui
