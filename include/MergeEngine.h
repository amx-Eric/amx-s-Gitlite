#ifndef MERGEENGINE_H
#define MERGEENGINE_H

#include <map>
#include <set>
#include <string>

#include "Repository.h"

struct MergeOutcome {
    std::map<std::string, std::string> files;
    std::map<std::string, std::string> writes;
    std::set<std::string> deletes;
    bool conflict = false;
};

class MergeEngine {
public:
    // Breadth-first search from theirs over all parent edges; the first commit
    // that is also an ancestor of ours is the split point.
    static std::string findSplitPoint(Repository& repo,
                                      const std::string& ours,
                                      const std::string& theirs);

    // Compute the merged snapshot and the exact worktree actions needed.
    // Nothing is written here; the caller checks for untracked files first.
    static MergeOutcome plan(Repository& repo,
                             const std::string& base,
                             const std::string& ours,
                             const std::string& theirs);
};

#endif  // MERGEENGINE_H