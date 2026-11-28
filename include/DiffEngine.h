#ifndef DIFFENGINE_H
#define DIFFENGINE_H

#include <map>
#include <string>

#include "Repository.h"

class DiffEngine {
public:
    static void diffSnapshots(Repository& repo,
                              const std::map<std::string, std::string>& oldFiles,
                              const std::map<std::string, std::string>& newFiles);
    static void diffWorktree(Repository& repo,
                             const std::map<std::string, std::string>& oldFiles);
};

#endif  // DIFFENGINE_H