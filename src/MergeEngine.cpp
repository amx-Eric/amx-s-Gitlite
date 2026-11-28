#include "../include/MergeEngine.h"

#include <deque>
#include <set>

std::string MergeEngine::findSplitPoint(Repository& repo,
                                        const std::string& ours,
                                        const std::string& theirs) {
    std::set<std::string> oursAncestors;
    std::deque<std::string> stack;
    stack.push_back(ours);
    while (!stack.empty()) {
        std::string id = stack.back();
        stack.pop_back();
        if (id.empty() || oursAncestors.count(id)) {
            continue;
        }
        Commit commit;
        if (!repo.loadCommit(id, commit)) {
            continue;
        }
        oursAncestors.insert(id);
        for (const std::string& parent : commit.parents) {
            stack.push_back(parent);
        }
    }

    std::set<std::string> seen;
    std::deque<std::string> queue;
    queue.push_back(theirs);
    while (!queue.empty()) {
        std::string id = queue.front();
        queue.pop_front();
        if (id.empty() || seen.count(id)) {
            continue;
        }
        if (oursAncestors.count(id)) {
            return id;
        }
        seen.insert(id);
        Commit commit;
        if (!repo.loadCommit(id, commit)) {
            continue;
        }
        for (const std::string& parent : commit.parents) {
            queue.push_back(parent);
        }
    }
    return std::string();
}

namespace {

void appendConflictSide(std::string& out, const std::string& contents) {
    out += contents;
    if (!contents.empty() && contents.back() != '\n') {
        out += '\n';
    }
}

}  // namespace

MergeOutcome MergeEngine::plan(Repository& repo,
                               const std::string& base,
                               const std::string& ours,
                               const std::string& theirs) {
    Commit baseCommit;
    Commit oursCommit;
    Commit theirsCommit;
    repo.loadCommit(base, baseCommit);
    repo.loadCommit(ours, oursCommit);
    repo.loadCommit(theirs, theirsCommit);

    const auto& baseFiles = baseCommit.files;
    const auto& oursFiles = oursCommit.files;
    const auto& theirsFiles = theirsCommit.files;

    std::set<std::string> names;
    for (const auto& entry : baseFiles) names.insert(entry.first);
    for (const auto& entry : oursFiles) names.insert(entry.first);
    for (const auto& entry : theirsFiles) names.insert(entry.first);

    MergeOutcome result;
    for (const std::string& name : names) {
        bool baseHas = baseFiles.count(name) != 0;
        bool oursHas = oursFiles.count(name) != 0;
        bool theirsHas = theirsFiles.count(name) != 0;

        std::string baseId = baseHas ? baseFiles.at(name) : std::string();
        std::string oursId = oursHas ? oursFiles.at(name) : std::string();
        std::string theirsId = theirsHas ? theirsFiles.at(name) : std::string();

        if (!oursHas && !theirsHas) {
            continue;
        }
        if (oursHas && theirsHas && oursId == theirsId) {
            result.files[name] = oursId;
            continue;
        }

        bool oursSame = (oursHas == baseHas) && (!oursHas || oursId == baseId);
        bool theirsSame = (theirsHas == baseHas) && (!theirsHas || theirsId == baseId);

        bool conflict = false;
        bool resultPresent = false;
        std::string resultId;

        if (oursSame && theirsSame) {
            resultPresent = oursHas;
            resultId = oursId;
        } else if (oursSame) {
            resultPresent = theirsHas;
            resultId = theirsId;
        } else if (theirsSame) {
            resultPresent = oursHas;
            resultId = oursId;
        } else {
            conflict = true;
            resultPresent = true;

            std::string merged = "<<<<<<< HEAD\n";
            if (oursHas) {
                appendConflictSide(merged, repo.readBlob(oursId));
            }
            merged += "=======\n";
            if (theirsHas) {
                appendConflictSide(merged, repo.readBlob(theirsId));
            }
            merged += ">>>>>>>\n";
            resultId = repo.objects().writeBlob(merged);
        }

        if (resultPresent) {
            result.files[name] = resultId;
            if (conflict || !oursHas || oursId != resultId) {
                result.writes[name] = resultId;
            }
        } else if (oursHas) {
            result.deletes.insert(name);
        }

        if (conflict) {
            result.conflict = true;
        }
    }
    return result;
}