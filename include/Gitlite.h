#ifndef GITLITE_H
#define GITLITE_H

#include <map>
#include <string>

#include "Commit.h"
#include "Repository.h"

class Gitlite {
public:
    void init();
    void add(const std::string& filename);
    void commit(const std::string& message);
    void rm(const std::string& filename);

    void log();
    void globalLog();
    void listTags();
    void tag(const std::string& name);
    void tag(const std::string& name, const std::string& revision);

    void status();

    void checkoutBranch(const std::string& branch);
    void checkoutFile(const std::string& filename);
    void checkoutFileInCommit(const std::string& revision,
                              const std::string& filename);

    void branch(const std::string& name);
    void rmBranch(const std::string& name);
    void reset(const std::string& revision);
    void merge(const std::string& branch);

    void addRemote(const std::string& name, const std::string& path);
    void rmRemote(const std::string& name);
    void push(const std::string& remote, const std::string& branch);
    void fetch(const std::string& remote, const std::string& branch);
    void pull(const std::string& remote, const std::string& branch);

    void diff();
    void diffWithCommit(const std::string& revision);
    void diffBetween(const std::string& revision1,
                     const std::string& revision2);
    void show();
    void show(const std::string& revision);

private:
    Repository repo;

    [[noreturn]] void fail(const std::string& message) const;
    std::string revisionId(const std::string& revision) const;
    bool findBranch(const std::string& name,
                    std::string& id,
                    std::string& display) const;
    Commit loadCommitOrFail(const std::string& id) const;
    Commit headCommit() const;
    void printEntry(const Commit& commit) const;

    void checkUntracked(const std::map<std::string, std::string>& target,
                        const std::map<std::string, std::string>& current) const;
    void applyCheckout(const std::map<std::string, std::string>& target,
                       const std::map<std::string, std::string>& current);
};

#endif  // GITLITE_H