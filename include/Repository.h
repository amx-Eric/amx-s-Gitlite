#ifndef REPOSITORY_H
#define REPOSITORY_H

#include <map>
#include <string>
#include <vector>

#include "IgnoreRules.h"
#include "Index.h"
#include "ObjectStore.h"
#include "RefStore.h"

// The persistent state and working-tree view of one repository.
class Repository {
public:
    // main.cpp's checkCWD depends on this method; keep it.
    static std::string getGitliteDir();

    explicit Repository(std::string gitliteDir = ".gitlite",
                        std::string worktree = ".");

    bool initialized() const;
    void init();

    ObjectStore& objects();
    const ObjectStore& objects() const;
    RefStore& refs();
    const RefStore& refs() const;
    Index& index();
    const Index& index() const;
    const IgnoreRules& ignore() const;

    std::string headName() const;
    void setHeadName(const std::string& name);
    std::string headCommitId() const;
    std::map<std::string, std::string> currentFiles() const;

    bool loadCommit(const std::string& id, Commit& out) const;

    std::vector<std::string> workFiles() const;
    bool workFileExists(const std::string& name) const;
    std::string workFilePath(const std::string& name) const;
    std::string readWorkFile(const std::string& name) const;
    void writeWorkFile(const std::string& name, const std::string& contents);
    void deleteWorkFile(const std::string& name);

    std::string readBlob(const std::string& id) const;
    void writeCurrentRef(const std::string& id);

    std::vector<std::string> reachableCommits() const;

    static std::string formatDate(long long timestamp);

private:
    std::string gitliteDir;
    std::string worktree;
    ObjectStore objectStore;
    RefStore refStore;
    Index indexStore;
    IgnoreRules ignoreRules;
};

#endif  // REPOSITORY_H