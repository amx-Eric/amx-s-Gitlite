#ifndef COMMIT_H
#define COMMIT_H

#include <map>
#include <string>
#include <vector>

// A commit is an immutable snapshot plus metadata.  The commit's own id is
// derived from its canonical serialization and is not part of the object.
struct Commit {
    long long timestamp = 0;
    std::vector<std::string> parents;
    std::map<std::string, std::string> files;  // filename -> blob id
    std::string message;
    std::string id;  // filled in by ObjectStore

    std::string serialize() const;
    static bool parse(const std::string& data, Commit& out);
    static std::string abbrev(const std::string& commitId);
};

#endif  // COMMIT_H