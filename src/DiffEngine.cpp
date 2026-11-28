#include "../include/DiffEngine.h"

#include <algorithm>
#include <iostream>
#include <set>
#include <vector>

namespace {

struct Side {
    bool present = false;
    std::string contents;
};

struct Line {
    std::string text;
    bool hasNewline = false;
};

struct Op {
    enum Type { Context, Delete, Add };
    Type type = Context;
    Line line;
    int oldBefore = 0;
    int newBefore = 0;
};

std::vector<Line> splitLines(const std::string& contents) {
    std::vector<Line> lines;
    std::size_t start = 0;
    while (start < contents.size()) {
        std::size_t end = contents.find('\n', start);
        if (end == std::string::npos) {
            lines.push_back({contents.substr(start), false});
            break;
        }
        lines.push_back({contents.substr(start, end - start), true});
        start = end + 1;
    }
    return lines;
}

bool sameLine(const Line& a, const Line& b) {
    return a.hasNewline == b.hasNewline && a.text == b.text;
}

std::vector<Op> buildOps(const std::vector<Line>& oldLines,
                         const std::vector<Line>& newLines) {
    const std::size_t n = oldLines.size();
    const std::size_t m = newLines.size();
    std::vector<std::vector<int>> dp(n + 1, std::vector<int>(m + 1, 0));
    for (std::size_t i = n; i-- > 0;) {
        for (std::size_t j = m; j-- > 0;) {
            if (sameLine(oldLines[i], newLines[j])) {
                dp[i][j] = dp[i + 1][j + 1] + 1;
            } else {
                dp[i][j] = std::max(dp[i + 1][j], dp[i][j + 1]);
            }
        }
    }

    std::vector<Op> ops;
    std::size_t i = 0;
    std::size_t j = 0;
    while (i < n || j < m) {
        Op op;
        op.oldBefore = static_cast<int>(i);
        op.newBefore = static_cast<int>(j);
        if (i < n && j < m && sameLine(oldLines[i], newLines[j])) {
            op.type = Op::Context;
            op.line = oldLines[i];
            ++i;
            ++j;
        } else if (j >= m || (i < n && dp[i + 1][j] >= dp[i][j + 1])) {
            op.type = Op::Delete;
            op.line = oldLines[i];
            ++i;
        } else {
            op.type = Op::Add;
            op.line = newLines[j];
            ++j;
        }
        ops.push_back(op);
    }
    return ops;
}

void printLine(char prefix, const Line& line) {
    std::cout << prefix << line.text << "\n";
    if (!line.hasNewline) {
        std::cout << "\\ No newline at end of file\n";
    }
}

void emitFileDiff(const std::string& name, const Side& oldSide, const Side& newSide) {
    if (oldSide.present && newSide.present && oldSide.contents == newSide.contents) {
        return;
    }
    if (!oldSide.present && !newSide.present) {
        return;
    }

    std::cout << "diff --gitlite a/" << name << " b/" << name << "\n";
    std::cout << (oldSide.present ? "--- a/" + name : "--- /dev/null") << "\n";
    std::cout << (newSide.present ? "+++ b/" + name : "+++ /dev/null") << "\n";

    std::vector<Line> oldLines = splitLines(oldSide.contents);
    std::vector<Line> newLines = splitLines(newSide.contents);
    std::vector<Op> ops = buildOps(oldLines, newLines);

    std::vector<std::size_t> changes;
    for (std::size_t i = 0; i < ops.size(); ++i) {
        if (ops[i].type != Op::Context) {
            changes.push_back(i);
        }
    }
    if (changes.empty()) {
        return;
    }

    static const int CONTEXT = 3;
    std::size_t groupStart = 0;
    while (groupStart < changes.size()) {
        std::size_t groupEnd = groupStart;
        while (groupEnd + 1 < changes.size()
               && changes[groupEnd + 1] - changes[groupEnd] - 1 <= 2 * CONTEXT) {
            ++groupEnd;
        }

        std::size_t first = changes[groupStart] > static_cast<std::size_t>(CONTEXT)
                ? changes[groupStart] - CONTEXT : 0;
        std::size_t last = std::min(ops.size() - 1,
                                    changes[groupEnd] + CONTEXT);

        int oldBefore = ops[first].oldBefore;
        int newBefore = ops[first].newBefore;
        int oldCount = 0;
        int newCount = 0;
        for (std::size_t k = first; k <= last; ++k) {
            if (ops[k].type != Op::Add) {
                ++oldCount;
            }
            if (ops[k].type != Op::Delete) {
                ++newCount;
            }
        }

        int oldStart = oldCount > 0 ? oldBefore + 1 : oldBefore;
        int newStart = newCount > 0 ? newBefore + 1 : newBefore;
        std::cout << "@@ -" << oldStart << "," << oldCount
                  << " +" << newStart << "," << newCount << " @@\n";

        for (std::size_t k = first; k <= last; ++k) {
            if (ops[k].type == Op::Context) {
                printLine(' ', ops[k].line);
            } else if (ops[k].type == Op::Delete) {
                printLine('-', ops[k].line);
            } else {
                printLine('+', ops[k].line);
            }
        }
        groupStart = groupEnd + 1;
    }
}

Side blobSide(Repository& repo, const std::map<std::string, std::string>& files,
              const std::string& name) {
    Side side;
    auto it = files.find(name);
    if (it == files.end()) {
        return side;
    }
    side.present = true;
    repo.objects().readBlob(it->second, side.contents);
    return side;
}

}  // namespace

void DiffEngine::diffSnapshots(Repository& repo,
                               const std::map<std::string, std::string>& oldFiles,
                               const std::map<std::string, std::string>& newFiles) {
    std::set<std::string> names;
    for (const auto& entry : oldFiles) names.insert(entry.first);
    for (const auto& entry : newFiles) names.insert(entry.first);
    for (const std::string& name : names) {
        emitFileDiff(name, blobSide(repo, oldFiles, name),
                     blobSide(repo, newFiles, name));
    }
}

void DiffEngine::diffWorktree(Repository& repo,
                              const std::map<std::string, std::string>& oldFiles) {
    for (const auto& entry : oldFiles) {
        const std::string& name = entry.first;
        Side oldSide;
        oldSide.present = true;
        repo.objects().readBlob(entry.second, oldSide.contents);

        Side newSide;
        if (repo.workFileExists(name)) {
            newSide.present = true;
            newSide.contents = repo.readWorkFile(name);
        }
        emitFileDiff(name, oldSide, newSide);
    }
}