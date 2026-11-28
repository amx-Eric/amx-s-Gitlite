#include "../include/RefStore.h"

#include <sstream>

#include "../include/Utils.h"

RefStore::RefStore(std::string dir) : gitliteDir(std::move(dir)) {
    reload();
}

void RefStore::reload() {
    refs.clear();
    std::string path = Utils::join(gitliteDir, "refs");
    if (!Utils::isFile(path)) {
        return;
    }
    std::istringstream in(Utils::readContentsAsString(path));
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        std::size_t space = line.find(' ');
        if (space == std::string::npos) {
            continue;
        }
        std::string key = line.substr(0, space);
        std::string id = line.substr(space + 1);
        if (!key.empty() && !id.empty()) {
            refs[key] = id;
        }
    }
}

void RefStore::save() const {
    std::string data;
    for (const auto& entry : refs) {
        data += entry.first + " " + entry.second + "\n";
    }
    Utils::writeContents(Utils::join(gitliteDir, "refs"), data);
}

bool RefStore::has(const std::string& key) const {
    return refs.find(key) != refs.end();
}

std::string RefStore::get(const std::string& key) const {
    auto it = refs.find(key);
    return it == refs.end() ? std::string() : it->second;
}

void RefStore::set(const std::string& key, const std::string& id) {
    refs[key] = id;
    save();
}

void RefStore::remove(const std::string& key) {
    refs.erase(key);
    save();
}

std::map<std::string, std::string> RefStore::all() const {
    return refs;
}

std::map<std::string, std::string> RefStore::heads() const {
    std::map<std::string, std::string> result;
    for (const auto& entry : refs) {
        if (entry.first.compare(0, 6, "heads/") == 0) {
            result[entry.first.substr(6)] = entry.second;
        }
    }
    return result;
}

std::map<std::string, std::string> RefStore::tags() const {
    std::map<std::string, std::string> result;
    for (const auto& entry : refs) {
        if (entry.first.compare(0, 5, "tags/") == 0) {
            result[entry.first.substr(5)] = entry.second;
        }
    }
    return result;
}

std::map<std::string, std::string> RefStore::remoteBranches() const {
    std::map<std::string, std::string> result;
    for (const auto& entry : refs) {
        if (entry.first.compare(0, 8, "remotes/") == 0) {
            result[entry.first.substr(8)] = entry.second;
        }
    }
    return result;
}

bool RefStore::resolveBranch(const std::string& name,
                             std::string& id,
                             std::string& display) const {
    std::string localKey = "heads/" + name;
    auto local = refs.find(localKey);
    if (local != refs.end()) {
        id = local->second;
        display = name;
        return true;
    }
    std::string remoteKey = "remotes/" + name;
    auto remote = refs.find(remoteKey);
    if (remote != refs.end()) {
        id = remote->second;
        display = name;
        return true;
    }
    return false;
}

bool RefStore::resolveRevision(const std::string& name,
                               const std::vector<std::string>& commitIds,
                               std::string& id) const {
    auto tag = refs.find("tags/" + name);
    if (tag != refs.end()) {
        id = tag->second;
        return true;
    }

    if (name.empty()) {
        return false;
    }

    std::string best;
    for (const std::string& commitId : commitIds) {
        if (commitId.size() >= name.size()
                && commitId.compare(0, name.size(), name) == 0) {
            if (best.empty() || commitId < best) {
                best = commitId;
            }
        }
    }
    if (best.empty()) {
        return false;
    }
    id = best;
    return true;
}