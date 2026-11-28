#ifndef OBJECTSTORE_H
#define OBJECTSTORE_H

#include <string>
#include <vector>

#include "Commit.h"

// Content-addressed object store:
//   objects/blobs/<sha1>   raw file bytes
//   objects/commits/<sha1> canonical commit text
class ObjectStore {
public:
    explicit ObjectStore(std::string gitliteDir);

    std::string writeBlob(const std::string& contents);
    bool hasBlob(const std::string& id) const;
    bool readBlob(const std::string& id, std::string& out) const;

    std::string writeCommit(Commit& commit);
    bool hasCommit(const std::string& id) const;
    bool readCommit(const std::string& id, Commit& out) const;
    std::vector<std::string> allCommitIds() const;

private:
    std::string gitliteDir;
    std::string blobPath(const std::string& id) const;
    std::string commitPath(const std::string& id) const;
};

#endif  // OBJECTSTORE_H