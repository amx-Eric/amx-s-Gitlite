#include "../include/Commit.h"

#include <sstream>

namespace {

bool takeLine(const std::string& data, std::size_t& pos, std::string& line) {
    if (pos > data.size()) {
        return false;
    }
    std::size_t end = data.find('\n', pos);
    if (end == std::string::npos) {
        line = data.substr(pos);
        pos = data.size();
        return true;
    }
    line = data.substr(pos, end - pos);
    pos = end + 1;
    return true;
}

bool startsWith(const std::string& s, const std::string& prefix) {
    return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
}

bool parseSize(const std::string& s, std::size_t& value) {
    if (s.empty()) {
        return false;
    }
    std::size_t result = 0;
    for (char ch : s) {
        if (ch < '0' || ch > '9') {
            return false;
        }
        result = result * 10 + static_cast<std::size_t>(ch - '0');
    }
    value = result;
    return true;
}

}  // namespace

std::string Commit::serialize() const {
    std::string out;
    out += "gitlite-commit 1\n";
    out += "timestamp " + std::to_string(timestamp) + "\n";
    out += "parents " + std::to_string(parents.size()) + "\n";
    for (const std::string& parent : parents) {
        out += "p " + parent + "\n";
    }
    out += "files " + std::to_string(files.size()) + "\n";
    for (const auto& entry : files) {
        out += "f " + std::to_string(entry.first.size()) + " " + entry.second + "\n";
        out += entry.first;
        out += "\n";
    }
    out += "message " + std::to_string(message.size()) + "\n";
    out += message;
    return out;
}

bool Commit::parse(const std::string& data, Commit& out) {
    Commit result;
    std::size_t pos = 0;
    std::string line;

    if (!takeLine(data, pos, line) || line != "gitlite-commit 1") {
        return false;
    }

    if (!takeLine(data, pos, line) || !startsWith(line, "timestamp ")) {
        return false;
    }
    try {
        result.timestamp = std::stoll(line.substr(10));
    } catch (...) {
        return false;
    }

    if (!takeLine(data, pos, line) || !startsWith(line, "parents ")) {
        return false;
    }
    std::size_t parentCount = 0;
    if (!parseSize(line.substr(8), parentCount)) {
        return false;
    }
    for (std::size_t i = 0; i < parentCount; ++i) {
        if (!takeLine(data, pos, line) || !startsWith(line, "p ")) {
            return false;
        }
        result.parents.push_back(line.substr(2));
    }

    if (!takeLine(data, pos, line) || !startsWith(line, "files ")) {
        return false;
    }
    std::size_t fileCount = 0;
    if (!parseSize(line.substr(6), fileCount)) {
        return false;
    }
    for (std::size_t i = 0; i < fileCount; ++i) {
        if (!takeLine(data, pos, line) || !startsWith(line, "f ")) {
            return false;
        }
        std::istringstream in(line.substr(2));
        std::string lengthText;
        std::string blobId;
        if (!(in >> lengthText >> blobId)) {
            return false;
        }
        std::size_t nameLength = 0;
        if (!parseSize(lengthText, nameLength)) {
            return false;
        }
        if (pos + nameLength + 1 > data.size()) {
            return false;
        }
        std::string name = data.substr(pos, nameLength);
        if (data[pos + nameLength] != '\n') {
            return false;
        }
        pos += nameLength + 1;
        result.files[name] = blobId;
    }

    if (!takeLine(data, pos, line) || !startsWith(line, "message ")) {
        return false;
    }
    std::size_t messageLength = 0;
    if (!parseSize(line.substr(8), messageLength)) {
        return false;
    }
    if (pos + messageLength > data.size()) {
        return false;
    }
    result.message = data.substr(pos, messageLength);
    pos += messageLength;

    out = result;
    return true;
}

std::string Commit::abbrev(const std::string& commitId) {
    return commitId.substr(0, std::min<std::size_t>(7, commitId.size()));
}