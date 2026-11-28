#include "../include/Gitlite.h"

#include <algorithm>
#include <ctime>
#include <iostream>
#include <set>
#include <vector>

#include "../include/DiffEngine.h"
#include "../include/MergeEngine.h"
#include "../include/Utils.h"

namespace {

void printSection(const std::string& title,
                  const std::vector<std::string>& lines) {
    std::cout << title << "\n";
    for (const std::string& line : lines) {
        std::cout << line << "\n";
    }
    std::cout << "\n";
}

}  // namespace

void Gitlite::fail(const std::string& message) const {
    Utils::exitWithMessage(message);
    std::exit(0);
}

std::string Gitlite::revisionId(const std::string& revision) const {
    std::string id;
    if (repo.refs().resolveRevision(revision, repo.objects().allCommitIds(), id)) {
        return id;
    }
    fail("No commit with that id exists.");
}

bool Gitlite::findBranch(const std::string& name,
                         std::string& id,
                         std::string& display) const {
    return repo.refs().resolveBranch(name, id, display);
}

Commit Gitlite::loadCommitOrFail(const std::string& id) const {
    Commit commit;
    if (!repo.loadCommit(id, commit)) {
        fail("No commit with that id exists.");
    }
    return commit;
}

Commit Gitlite::headCommit() const {
    std::string id = repo.headCommitId();
    Commit commit;
    if (id.empty() || !repo.loadCommit(id, commit)) {
        fail("No commit with that id exists.");
    }
    return commit;
}

void Gitlite::printEntry(const Commit& commit) const {
    std::cout << "===\n";
    std::cout << "commit " << commit.id << "\n";
    if (commit.parents.size() >= 2) {
        std::cout << "Merge: " << Commit::abbrev(commit.parents[0]) << " "
                  << Commit::abbrev(commit.parents[1]) << "\n";
    }
    std::cout << "Date: " << Repository::formatDate(commit.timestamp) << "\n";
    std::cout << commit.message;
    if (commit.message.empty() || commit.message.back() != '\n') {
        std::cout << "\n";
    }
    std::cout << "\n";
}

void Gitlite::init() {
    if (Utils::exists(Repository::getGitliteDir())) {
        fail("A Gitlite version-control system already exists in the current directory.");
    }
    repo.init();
}

void Gitlite::add(const std::string& filename) {
    if (!repo.workFileExists(filename)) {
        fail("File does not exist.");
    }

    std::string contents = repo.readWorkFile(filename);
    std::string blobId = Utils::sha1(contents);
    std::map<std::string, std::string> snapshot = repo.currentFiles();

    auto tracked = snapshot.find(filename);
    if (tracked != snapshot.end() && tracked->second == blobId) {
        repo.index().unstage(filename);
        return;
    }

    if (tracked == snapshot.end()
            && !repo.index().hasAdd(filename)
            && repo.ignore().ignored(filename)) {
        return;
    }

    repo.objects().writeBlob(contents);
    repo.index().stageAdd(filename, blobId);
}

void Gitlite::commit(const std::string& message) {
    if (message.empty()) {
        fail("Please enter a commit message.");
    }

    std::map<std::string, std::string> adds = repo.index().adds();
    std::set<std::string> removes = repo.index().removes();
    std::map<std::string, std::string> snapshot = repo.currentFiles();

    bool changed = false;
    for (const std::string& name : removes) {
        if (snapshot.erase(name) > 0) {
            changed = true;
        }
    }
    for (const auto& entry : adds) {
        auto existing = snapshot.find(entry.first);
        if (existing == snapshot.end() || existing->second != entry.second) {
            changed = true;
        }
        snapshot[entry.first] = entry.second;
    }

    if (!changed) {
        fail("No changes added to the commit.");
    }

    std::string parent = repo.headCommitId();
    Commit commit;
    commit.timestamp = static_cast<long long>(std::time(nullptr));
    if (!parent.empty()) {
        commit.parents.push_back(parent);
    }
    commit.files = snapshot;
    commit.message = message;

    std::string id = repo.objects().writeCommit(commit);
    repo.writeCurrentRef(id);
    repo.index().clear();
}

void Gitlite::rm(const std::string& filename) {
    std::map<std::string, std::string> snapshot = repo.currentFiles();
    std::map<std::string, std::string> adds = repo.index().adds();

    if (adds.count(filename) && !snapshot.count(filename)) {
        repo.index().unstage(filename);
        return;
    }

    if (snapshot.count(filename)) {
        repo.index().stageRemove(filename);
        if (repo.workFileExists(filename)) {
            repo.deleteWorkFile(filename);
        }
        return;
    }

    fail("No reason to remove the file.");
}

void Gitlite::log() {
    std::string id = repo.headCommitId();
    while (!id.empty()) {
        Commit commit;
        if (!repo.loadCommit(id, commit)) {
            break;
        }
        printEntry(commit);
        id = commit.parents.empty() ? std::string() : commit.parents.front();
    }
}

void Gitlite::globalLog() {
    std::vector<Commit> commits;
    for (const std::string& id : repo.reachableCommits()) {
        Commit commit;
        if (repo.loadCommit(id, commit)) {
            commits.push_back(commit);
        }
    }
    std::sort(commits.begin(), commits.end(), [](const Commit& a, const Commit& b) {
        if (a.timestamp != b.timestamp) {
            return a.timestamp > b.timestamp;
        }
        return a.id < b.id;
    });
    for (const Commit& commit : commits) {
        printEntry(commit);
    }
}

void Gitlite::listTags() {
    for (const auto& entry : repo.refs().tags()) {
        std::cout << entry.first << " " << entry.second << "\n";
    }
}

void Gitlite::tag(const std::string& name) {
    if (repo.refs().tags().count(name)) {
        fail("A tag with that name already exists.");
    }
    std::string id = repo.headCommitId();
    if (id.empty()) {
        fail("No commit with that id exists.");
    }
    repo.refs().set("tags/" + name, id);
}

void Gitlite::tag(const std::string& name, const std::string& revision) {
    if (repo.refs().tags().count(name)) {
        fail("A tag with that name already exists.");
    }
    repo.refs().set("tags/" + name, revisionId(revision));
}

void Gitlite::status() {
    std::map<std::string, std::string> branches = repo.refs().heads();
    for (const auto& entry : repo.refs().remoteBranches()) {
        branches[entry.first] = entry.second;
    }

    std::vector<std::string> branchLines;
    std::string current = repo.headName();
    for (const auto& entry : branches) {
        if (entry.first == current) {
            branchLines.push_back("*" + entry.first);
        } else {
            branchLines.push_back(entry.first);
        }
    }

    std::map<std::string, std::string> snapshot = repo.currentFiles();
    std::map<std::string, std::string> adds = repo.index().adds();
    std::set<std::string> removes = repo.index().removes();

    std::vector<std::string> stagedLines;
    for (const auto& entry : adds) {
        stagedLines.push_back(entry.first);
    }
    std::vector<std::string> removedLines(removes.begin(), removes.end());

    std::set<std::string> candidates;
    for (const auto& entry : snapshot) candidates.insert(entry.first);
    for (const auto& entry : adds) candidates.insert(entry.first);

    std::vector<std::string> modificationLines;
    for (const std::string& name : candidates) {
        if (removes.count(name)) {
            continue;
        }
        std::string reference = adds.count(name) ? adds.at(name) : snapshot.at(name);
        if (!repo.workFileExists(name)) {
            modificationLines.push_back(name + " (deleted)");
        } else if (Utils::sha1(repo.readWorkFile(name)) != reference) {
            modificationLines.push_back(name + " (modified)");
        }
    }
    //下一次快照中理应存在，但是又和工作区状态不一致的文件

    std::vector<std::string> untrackedLines;
    for (const std::string& name : repo.workFiles()) {
        if (adds.count(name)) {
            continue;
        }
        if (snapshot.count(name)) {
            if (removes.count(name)) {
                untrackedLines.push_back(name);
            }
            continue;
        }
        if (!repo.ignore().ignored(name)) {
            untrackedLines.push_back(name);
        }
    }
    //工作区中，下一次快照中理应存在的文件不是，ignore且未被标记removes的文件不是，剩下的就是untracked的文件
    //推论：工作区中存在，且被标记removes的文件，一定是untracked的文件

    printSection("=== Branches ===", branchLines);
    printSection("=== Staged Files ===", stagedLines);
    printSection("=== Removed Files ===", removedLines);
    printSection("=== Modifications Not Staged For Commit ===", modificationLines);
    printSection("=== Untracked Files ===", untrackedLines);
}

void Gitlite::checkUntracked(
        const std::map<std::string, std::string>& target,
        const std::map<std::string, std::string>& current) const {
    for (const auto& entry : target) {
        const std::string& name = entry.first;
        if (repo.workFileExists(name)
                && !current.count(name)
                && !repo.index().hasAdd(name)
                && !repo.ignore().ignored(name)) {
            fail("There is an untracked file in the way; delete it, or add and commit it first.");
        }
        //与status的untracked不一样，区别在于removes后又重建的文件，在status里是untracked，但是在这里是安全的，因为head里有副本。这里意在保护当前提交没有已提交副本的文件。
    }
}

void Gitlite::applyCheckout(const std::map<std::string, std::string>& target,
                            const std::map<std::string, std::string>& current) {
    for (const auto& entry : target) {
        repo.writeWorkFile(entry.first, repo.readBlob(entry.second));
    }
    for (const auto& entry : current) {
        if (!target.count(entry.first)) {
            repo.deleteWorkFile(entry.first);
        }
    }
    repo.index().clear();
}

void Gitlite::checkoutBranch(const std::string& branch) {
    std::string id;
    std::string display;
    if (!findBranch(branch, id, display)) {
        fail("No such branch exists.");
    }
    if (display == repo.headName()) {
        fail("No need to checkout the current branch.");
    }

    Commit target = loadCommitOrFail(id);
    Commit current = headCommit();
    checkUntracked(target.files, current.files);
    applyCheckout(target.files, current.files);
    repo.setHeadName(display);
}

void Gitlite::checkoutFile(const std::string& filename) {
    Commit current = headCommit();
    auto it = current.files.find(filename);
    if (it == current.files.end()) {
        fail("File does not exist in that commit.");
    }
    repo.writeWorkFile(filename, repo.readBlob(it->second));
}

void Gitlite::checkoutFileInCommit(const std::string& revision,
                                   const std::string& filename) {
    std::string id = revisionId(revision);
    Commit commit = loadCommitOrFail(id);
    auto it = commit.files.find(filename);
    if (it == commit.files.end()) {
        fail("File does not exist in that commit.");
    }
    repo.writeWorkFile(filename, repo.readBlob(it->second));
}

void Gitlite::branch(const std::string& name) {
    if (repo.refs().has("heads/" + name)) {
        fail("A branch with that name already exists.");
    }
    std::string id = repo.headCommitId();
    if (id.empty()) {
        fail("No commit with that id exists.");
    }
    repo.refs().set("heads/" + name, id);
}

void Gitlite::rmBranch(const std::string& name) {
    if (!repo.refs().has("heads/" + name)) {
        fail("A branch with that name does not exist.");
    }
    if (name == repo.headName()) {
        fail("Cannot remove the current branch.");
    }
    repo.refs().remove("heads/" + name);
}

void Gitlite::reset(const std::string& revision) {
    std::string id = revisionId(revision);
    Commit target = loadCommitOrFail(id);
    Commit current = headCommit();

    checkUntracked(target.files, current.files);
    applyCheckout(target.files, current.files);
    repo.writeCurrentRef(id);
}

void Gitlite::merge(const std::string& branch) {
    if (!repo.index().empty()) {
        fail("You have uncommitted changes.");
    }

    std::string theirsId;
    std::string given;
    if (!findBranch(branch, theirsId, given)) {
        fail("A branch with that name does not exist.");
    }

    std::string currentName = repo.headName();
    if (given == currentName) {
        fail("Cannot merge a branch with itself.");
    }

    std::string oursId = repo.headCommitId();
    if (oursId.empty()) {
        fail("No commit with that id exists.");
    }

    std::string split = MergeEngine::findSplitPoint(repo, oursId, theirsId);
    if (split == theirsId) {
        Utils::message("Given branch is an ancestor of the current branch.");
        return;
    }

    Commit ours = loadCommitOrFail(oursId);
    Commit theirs = loadCommitOrFail(theirsId);

    if (split == oursId) {
        checkUntracked(theirs.files, ours.files);
        applyCheckout(theirs.files, ours.files);
        repo.writeCurrentRef(theirsId);
        Utils::message("Current branch fast-forwarded.");
        return;
    }

    MergeOutcome outcome = MergeEngine::plan(repo, split, oursId, theirsId);

    for (const auto& entry : outcome.writes) {
        const std::string& name = entry.first;
        if (!ours.files.count(name)
                && repo.workFileExists(name)
                && !repo.index().hasAdd(name)
                && !repo.ignore().ignored(name)) {
            fail("There is an untracked file in the way; delete it, or add and commit it first.");
        }
    }

    for (const auto& entry : outcome.writes) {
        repo.writeWorkFile(entry.first, repo.readBlob(entry.second));
    }
    for (const std::string& name : outcome.deletes) {
        repo.deleteWorkFile(name);
    }
    repo.index().clear();

    Commit mergeCommit;
    mergeCommit.timestamp = static_cast<long long>(std::time(nullptr));
    mergeCommit.parents.push_back(oursId);
    mergeCommit.parents.push_back(theirsId);
    mergeCommit.files = outcome.files;
    mergeCommit.message = "Merged " + given + " into " + currentName + ".";

    std::string id = repo.objects().writeCommit(mergeCommit);
    repo.writeCurrentRef(id);

    if (outcome.conflict) {
        Utils::message("Encountered a merge conflict.");
    }
}

void Gitlite::addRemote(const std::string&, const std::string&) {}

void Gitlite::rmRemote(const std::string&) {}

void Gitlite::push(const std::string&, const std::string&) {}

void Gitlite::fetch(const std::string&, const std::string&) {}

void Gitlite::pull(const std::string&, const std::string&) {}

void Gitlite::diff() {
    Commit current = headCommit();
    DiffEngine::diffWorktree(repo, current.files);
}

void Gitlite::diffWithCommit(const std::string& revision) {
    std::string id = revisionId(revision);
    Commit commit = loadCommitOrFail(id);
    DiffEngine::diffWorktree(repo, commit.files);
}

void Gitlite::diffBetween(const std::string& revision1,
                          const std::string& revision2) {
    std::string id1 = revisionId(revision1);
    std::string id2 = revisionId(revision2);
    Commit first = loadCommitOrFail(id1);
    Commit second = loadCommitOrFail(id2);
    DiffEngine::diffSnapshots(repo, first.files, second.files);
}

void Gitlite::show() {
    Commit commit = headCommit();
    printEntry(commit);
    if (!commit.parents.empty()) {
        Commit parent;
        if (repo.loadCommit(commit.parents.front(), parent)) {
            DiffEngine::diffSnapshots(repo, parent.files, commit.files);
        }
    }
}

void Gitlite::show(const std::string& revision) {
    std::string id = revisionId(revision);
    Commit commit = loadCommitOrFail(id);
    printEntry(commit);
    if (!commit.parents.empty()) {
        Commit parent;
        if (repo.loadCommit(commit.parents.front(), parent)) {
            DiffEngine::diffSnapshots(repo, parent.files, commit.files);
        }
    }
}