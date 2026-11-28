#ifndef IGNORERULES_H
#define IGNORERULES_H

#include <string>
#include <vector>

class IgnoreRules {
public:
    IgnoreRules() = default;
    explicit IgnoreRules(const std::string& path);

    void load(const std::string& path);
    bool ignored(const std::string& filename) const;

private:
    struct Token {
        enum Kind { Star, Any, Literal };
        Kind kind = Literal;
        char ch = '\0';
    };
    struct Rule {
        bool negated = false;
        std::vector<Token> tokens;
    };

    std::vector<Rule> rules;

    static bool matches(const Rule& rule, const std::string& filename);
};

#endif  // IGNORERULES_H