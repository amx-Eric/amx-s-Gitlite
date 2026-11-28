#include "../include/Index.h"

#include <algorithm>
#include <filesystem>
#include <vector>

#include "../include/Utils.h"

namespace {

std::vector<std::string> listRegularFiles(const std::string& dir) {
    std::vector<std::string> names;
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec)) {
        return names;
    }
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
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

std::string trim(const std::string& s) {
    std::size_t begin = 0;
    std::size_t end = s.size();
    while (begin < end && (s[begin] == ' ' || s[begin] == '\n' || s[begin] == '\r')) {
        ++begin;
    }
    while (end > begin && (s[end - 1] == ' ' || s[end - 1] == '\n' || s[end - 1] == '\r')) {
        --end;
    }
    return s.substr(begin, end - begin);
}

}  // namespace

Index::Index(std::string dir) : gitliteDir(std::move(dir)) {}

std::string Index::addDir() const {
    return Utils::join(gitliteDir, "index/add");
}

std::string Index::removeDir() const {
    return Utils::join(gitliteDir, "index/remove");
}

void Index::clear() {
    std::error_code ec;
    std::filesystem::remove_all(Utils::join(gitliteDir, "index"), ec);
}

bool Index::empty() const {
    return listRegularFiles(addDir()).empty()
            && listRegularFiles(removeDir()).empty();
}

void Index::stageAdd(const std::string& filename, const std::string& blobId) {
    Utils::writeContents(Utils::join(addDir(), filename), blobId);
    std::error_code ec;
    std::filesystem::remove(Utils::join(removeDir(), filename), ec);
}

void Index::stageRemove(const std::string& filename) {
    Utils::writeContents(Utils::join(removeDir(), filename), "");
    std::error_code ec;
    std::filesystem::remove(Utils::join(addDir(), filename), ec);
}

void Index::unstage(const std::string& filename) {
    std::error_code ec;
    std::filesystem::remove(Utils::join(addDir(), filename), ec);
    std::filesystem::remove(Utils::join(removeDir(), filename), ec);
}

bool Index::hasAdd(const std::string& filename) const {
    return Utils::isFile(Utils::join(addDir(), filename));
}

bool Index::hasRemove(const std::string& filename) const {
    return Utils::isFile(Utils::join(removeDir(), filename));
}

std::map<std::string, std::string> Index::adds() const {
    std::map<std::string, std::string> result;
    for (const std::string& name : listRegularFiles(addDir())) {
        result[name] = trim(Utils::readContentsAsString(Utils::join(addDir(), name)));
    }
    return result;
}

std::set<std::string> Index::removes() const {
    std::set<std::string> result;
    for (const std::string& name : listRegularFiles(removeDir())) {
        result.insert(name);
    }
    return result;
}