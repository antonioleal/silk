// Silk - configuration files installed as ".new" by package scripts
// (the config() function in doinst.sh keeps the user's file and installs the
// package's version next to it). Plain C++, shared by GUI, terminal and helper.
#pragma once

#include <ctime>
#include <string>
#include <vector>

namespace silk {

// A .new configuration file left by a package, and the file it would replace.
struct NewConfig {
    std::string path;      // /etc/foo.conf.new
    std::string current;   // /etc/foo.conf
    bool currentExists = false;
    time_t installed = 0;   // change time: when the package put it there
};

// Same places and exclusions as "slackpkg new-config": account files and the
// network configuration are never offered (they need manual merging).
bool isNewConfigPath(const std::string& path);

// .new files on the system, optionally only those installed at or after
// newerThan. Directories the user cannot read are skipped.
std::vector<NewConfig> findNewConfigs(time_t newerThan = 0);

} // namespace silk
