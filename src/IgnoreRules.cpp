#include "../include/IgnoreRules.h"

#include <sstream>

#include "../include/Utils.h"

IgnoreRules::IgnoreRules(const std::string& path) {
    load(path);
}

void IgnoreRules::load(const std::string& path) {
    rules.clear();
    if (!Utils::isFile(path)) {
        return;
    }
    std::istringstream in(Utils::readContentsAsString(path));
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty() || line[0] == '#') {
            continue;
        }

        Rule rule;
        std::size_t pos = 0;
        if (line[pos] == '!') {
            rule.negated = true;
            ++pos;
        }
        if (pos < line.size() && line[pos] == '/') {
            ++pos;
        }

        while (pos < line.size()) {
            Token token;
            char ch = line[pos];
            if (ch == '\\') {
                if (pos + 1 >= line.size()) {
                    token.kind = Token::Literal;
                    token.ch = '\\';
                    ++pos;
                } else {
                    token.kind = Token::Literal;
                    token.ch = line[pos + 1];
                    pos += 2;
                }
            } else if (ch == '*') {
                token.kind = Token::Star;
                ++pos;
            } else if (ch == '?') {
                token.kind = Token::Any;
                ++pos;
            } else {
                token.kind = Token::Literal;
                token.ch = ch;
                ++pos;
            }
            rule.tokens.push_back(token);
        }
        rules.push_back(rule);
    }
}

bool IgnoreRules::matches(const Rule& rule, const std::string& filename) {
    const std::size_t n = filename.size();
    std::vector<char> dp(n + 1, 0);
    dp[0] = 1;

    for (const Token& token : rule.tokens) {
        std::vector<char> next(n + 1, 0);
        if (token.kind == Token::Star) {
            bool any = false;
            for (std::size_t j = 0; j <= n; ++j) {
                any = any || dp[j] != 0;
                next[j] = any ? 1 : 0;
            }
        } else if (token.kind == Token::Any) {
            for (std::size_t j = 0; j < n; ++j) {
                if (dp[j]) {
                    next[j + 1] = 1;
                }
            }
        } else {
            for (std::size_t j = 0; j < n; ++j) {
                if (dp[j] && filename[j] == token.ch) {
                    next[j + 1] = 1;
                }
            }
        }
        dp.swap(next);
    }
    return dp[n] != 0;
}

bool IgnoreRules::ignored(const std::string& filename) const {
    bool result = false;
    for (const Rule& rule : rules) {
        if (matches(rule, filename)) {
            result = !rule.negated;
        }
    }
    return result;
}