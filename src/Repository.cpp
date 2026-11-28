#include "../include/Repository.h"

#include <algorithm>
#include <ctime>
#include <deque>
#include <filesystem>
#include <set>
#include <utility>

#include "../include/Utils.h"

std::string Repository::getGitliteDir() {
    return ".gitlite";
}

Repository::Repository(std::string dir, std::string tree)
    : gitliteDir(std::move(dir)),
      worktree(std::move(tree)),
      objectStore(gitliteDir),
      refStore(gitliteDir),
      indexStore(gitliteDir),
      ignoreRules(Utils::join(worktree, ".gitliteignore")) {}

bool Repository::initialized() const {
    return Utils::isDirectory(gitliteDir);
}

void Repository::init() {
    Utils::createDirectories(Utils::join(gitliteDir, "objects/blobs"));
    Utils::createDirectories(Utils::join(gitliteDir, "objects/commits"));
    Utils::createDirectories(Utils::join(gitliteDir, "index/add"));
    Utils::createDirectories(Utils::join(gitliteDir, "index/remove"));

    Commit initial;
    initial.timestamp = 0;
    initial.message = "initial commit";
    std::string id = objectStore.writeCommit(initial);

    refStore.set("heads/master", id);
    setHeadName("master");
}

ObjectStore& Repository::objects() {
    return objectStore;
}

const ObjectStore& Repository::objects() const {
    return objectStore;
}

RefStore& Repository::refs() {
    return refStore;
}

const RefStore& Repository::refs() const {
    return refStore;
}

Index& Repository::index() {
    return indexStore;
}

const Index& Repository::index() const {
    return indexStore;
}

const IgnoreRules& Repository::ignore() const {
    return ignoreRules;
}

std::string Repository::headName() const {
    std::string path = Utils::join(gitliteDir, "HEAD");
    if (!Utils::isFile(path)) {
        return std::string();
    }
    std::string name = Utils::readContentsAsString(path);
    while (!name.empty()
           && (name.back() == '\n' || name.back() == '\r' || name.back() == ' ')) {
        name.pop_back();
    }
    return name;
}

void Repository::setHeadName(const std::string& name) {
    Utils::writeContents(Utils::join(gitliteDir, "HEAD"), name + "\n");
}

std::string Repository::headCommitId() const {
    std::string name = headName();
    if (name.empty()) {
        return std::string();
    }
    std::string local = refStore.get("heads/" + name);
    if (!local.empty()) {
        return local;
    }
    return refStore.get("remotes/" + name);
}

std::map<std::string, std::string> Repository::currentFiles() const {
    std::string id = headCommitId();
    Commit commit;
    if (id.empty() || !objectStore.readCommit(id, commit)) {
        return {};
    }
    return commit.files;
}

bool Repository::loadCommit(const std::string& id, Commit& out) const {
    return objectStore.readCommit(id, out);
}

std::vector<std::string> Repository::workFiles() const {
    std::vector<std::string> names;
    std::error_code ec;
    if (!std::filesystem::is_directory(worktree, ec)) {
        return names;
    }
    for (const auto& entry : std::filesystem::directory_iterator(worktree, ec)) {
        if (ec) {
            break;
        }
        if (entry.is_regular_file(ec)) {
            names.push_back(entry.path().filename().string());
        }
    }
    std::sort(names.begin(), names.end());
    return names;
}

std::string Repository::workFilePath(const std::string& name) const {
    return Utils::join(worktree, name);
}

bool Repository::workFileExists(const std::string& name) const {
    return Utils::isFile(workFilePath(name));
}

std::string Repository::readWorkFile(const std::string& name) const {
    return Utils::readContentsAsString(workFilePath(name));
}

void Repository::writeWorkFile(const std::string& name, const std::string& contents) {
    Utils::writeContents(workFilePath(name), contents);
}

void Repository::deleteWorkFile(const std::string& name) {
    std::error_code ec;
    std::filesystem::remove(workFilePath(name), ec);
}

std::string Repository::readBlob(const std::string& id) const {
    std::string contents;
    objectStore.readBlob(id, contents);
    return contents;
}

void Repository::writeCurrentRef(const std::string& id) {
    std::string name = headName();
    std::string localKey = "heads/" + name;
    if (!refStore.has(localKey) && refStore.has("remotes/" + name)) {
        refStore.set("remotes/" + name, id);
    } else {
        refStore.set(localKey, id);
    }
}

std::vector<std::string> Repository::reachableCommits() const {
    std::set<std::string> visited;
    std::deque<std::string> queue;
    for (const auto& entry : refStore.all()) {
        queue.push_back(entry.second);
    }

    while (!queue.empty()) {
        std::string id = queue.front();
        queue.pop_front();
        if (id.empty() || visited.count(id)) {
            continue;
        }
        Commit commit;
        if (!objectStore.readCommit(id, commit)) {
            continue;
        }
        visited.insert(id);
        for (const std::string& parent : commit.parents) {
            queue.push_back(parent);
        }
    }
    return std::vector<std::string>(visited.begin(), visited.end());
}

std::string Repository::formatDate(long long timestamp) {
    std::time_t raw = static_cast<std::time_t>(timestamp);
    std::tm parts{};
#if defined(_WIN32)
    localtime_s(&parts, &raw);
#else
    localtime_r(&raw, &parts);
#endif
    char buffer[128] = {0};
    std::strftime(buffer, sizeof(buffer), "%a %b %d %H:%M:%S %Y %z", &parts);
    return std::string(buffer);
}