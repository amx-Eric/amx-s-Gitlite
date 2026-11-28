#ifndef INDEX_H
#define INDEX_H

#include <map>
#include <set>
#include <string>

// Staging area.  Each staged path is a marker file in index/add or
// index/remove.  Using directory entries avoids inventing a filename escaping
// scheme inside a single index file.
class Index {
public:
    explicit Index(std::string gitliteDir);

    void clear();
    bool empty() const;

    void stageAdd(const std::string& filename, const std::string& blobId);
    void stageRemove(const std::string& filename);
    void unstage(const std::string& filename);

    bool hasAdd(const std::string& filename) const;
    bool hasRemove(const std::string& filename) const;

    std::map<std::string, std::string> adds() const;  // filename -> blob id
    std::set<std::string> removes() const;

private:
    std::string gitliteDir;
    std::string addDir() const;
    std::string removeDir() const;
};

#endif  // INDEX_H