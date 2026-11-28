#ifndef REFSTORE_H
#define REFSTORE_H

#include <map>
#include <string>
#include <vector>

// All refs live in one sorted file to avoid the file/directory collision
// between, for example, a local branch named "origin" and a remote tracking
// branch displayed as "origin/master".
class RefStore {
public:
    explicit RefStore(std::string gitliteDir);

    void reload();
    void save() const;

    bool has(const std::string& key) const;
    std::string get(const std::string& key) const;
    void set(const std::string& key, const std::string& id);
    void remove(const std::string& key);
    std::map<std::string, std::string> all() const;

    std::map<std::string, std::string> heads() const;           // name -> id
    std::map<std::string, std::string> tags() const;            // name -> id
    std::map<std::string, std::string> remoteBranches() const;  // remote/name -> id

    bool resolveBranch(const std::string& name,
                       std::string& id,
                       std::string& display) const;
    bool resolveRevision(const std::string& name,
                         const std::vector<std::string>& commitIds,
                         std::string& id) const;

private:
    std::string gitliteDir;
    std::map<std::string, std::string> refs;
};

#endif  // REFSTORE_H