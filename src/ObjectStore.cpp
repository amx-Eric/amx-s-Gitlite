#include "../include/ObjectStore.h"

#include <algorithm>
#include <filesystem>

#include "../include/Utils.h"

ObjectStore::ObjectStore(std::string dir) : gitliteDir(std::move(dir)) {}

std::string ObjectStore::blobPath(const std::string& id) const {
    return Utils::join(gitliteDir, "objects/blobs/" + id);
}

std::string ObjectStore::commitPath(const std::string& id) const {
    return Utils::join(gitliteDir, "objects/commits/" + id);
}

std::string ObjectStore::writeBlob(const std::string& contents) {
    std::string id = Utils::sha1(contents);
    std::string path = blobPath(id);
    if (!Utils::isFile(path)) {
        Utils::writeContents(path, contents);
    }
    return id;
}

bool ObjectStore::hasBlob(const std::string& id) const {
    return Utils::isFile(blobPath(id));
}

bool ObjectStore::readBlob(const std::string& id, std::string& out) const {
    std::string path = blobPath(id);
    if (!Utils::isFile(path)) {
        return false;
    }
    out = Utils::readContentsAsString(path);
    return true;
}

std::string ObjectStore::writeCommit(Commit& commit) {
    std::string data = commit.serialize();
    std::string id = Utils::sha1(data);
    commit.id = id;
    std::string path = commitPath(id);
    if (!Utils::isFile(path)) {
        Utils::writeContents(path, data);
    }
    return id;
}

bool ObjectStore::hasCommit(const std::string& id) const {
    return Utils::isFile(commitPath(id));
}

bool ObjectStore::readCommit(const std::string& id, Commit& out) const {
    std::string path = commitPath(id);
    if (!Utils::isFile(path)) {
        return false;
    }
    std::string data = Utils::readContentsAsString(path);
    Commit parsed;
    if (!Commit::parse(data, parsed)) {
        return false;
    }
    parsed.id = id;
    out = parsed;
    return true;
}

std::vector<std::string> ObjectStore::allCommitIds() const {
    std::vector<std::string> ids;
    std::string dir = Utils::join(gitliteDir, "objects/commits");
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec)) {
        return ids;
    }
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (ec) {
            break;
        }
        if (entry.is_regular_file(ec)) {
            ids.push_back(entry.path().filename().string());
        }
    }
    std::sort(ids.begin(), ids.end());
    return ids;
}