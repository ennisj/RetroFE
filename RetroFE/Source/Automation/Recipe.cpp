#include "Recipe.h"
#include <cctype>
#include <limits>
#include <sstream>

namespace Automation {
namespace {
std::string trim(const std::string& s) {
    auto a = s.find_first_not_of(" \t\r");
    if (a == std::string::npos) return {};
    return s.substr(a, s.find_last_not_of(" \t\r") - a + 1);
}
bool number(const std::string& s, bool integer = false) {
    if (s.empty()) return false;
    bool dot = false, digit = false;
    for (char c : s) {
        if (std::isdigit(static_cast<unsigned char>(c))) digit = true;
        else if (c == '.' && !integer && !dot) dot = true;
        else return false;
    }
    return digit;
}
std::vector<std::string> words(const std::string& s, bool& valid) {
    std::vector<std::string> out;
    size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
        if (i == s.size()) break;
        std::string word;
        bool quote = false;
        while (i < s.size() && (quote || !std::isspace(static_cast<unsigned char>(s[i])))) {
            if (s[i] == '"') quote = !quote;
            else word += s[i];
            ++i;
        }
        if (quote) valid = false;
        out.push_back(word);
    }
    return out;
}
}
Recipe parse(const std::string& text, const std::map<std::string, std::string>& variables) {
    Recipe result;
    struct Block { std::vector<Step>* steps; size_t line; bool each; };
    std::vector<Block> blocks{{&result.steps, 0, false}};
    std::istringstream input(text);
    std::string line;
    size_t lineNo = 0;
    while (std::getline(input, line)) {
        ++lineNo;
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        bool inEach = false;
        for (const auto& b : blocks) inEach = inEach || b.each;
        std::string expanded;
        for (size_t i = 0; i < line.size();) {
            if (line.compare(i, 2, "${") != 0) { expanded += line[i++]; continue; }
            size_t end = line.find('}', i + 2);
            if (end == std::string::npos) { result.errors.push_back({lineNo, "Unclosed variable"}); expanded += line.substr(i); break; }
            std::string name = line.substr(i + 2, end - i - 2);
            auto found = variables.find(name);
            if ((name == "row.id" || name == "row.label") && inEach) expanded += line.substr(i, end - i + 1);
            else if (found != variables.end() && (name == "ROOT" || name == "RECIPE")) expanded += found->second;
            else result.errors.push_back({lineNo, "Unknown variable " + name});
            i = end + 1;
        }
        size_t space = expanded.find_first_of(" \t");
        std::string cmd = expanded.substr(0, space);
        std::string rest = space == std::string::npos ? "" : trim(expanded.substr(space));
        bool valid = true;
        std::vector<std::string> args;
        bool remainder = cmd == "set" || cmd == "expect" || cmd == "expect-contains" || cmd == "wait-for" || cmd == "if" || cmd == "if-not";
        if (remainder) {
            size_t split = rest.find_first_of(" \t");
            if (split != std::string::npos) args = {rest.substr(0, split), trim(rest.substr(split))};
            else if (!rest.empty()) args = {rest};
        } else if (cmd == "log" || cmd == "section") { if (!rest.empty()) args = {rest}; }
        else args = words(rest, valid);
        if (!valid) result.errors.push_back({lineNo, "Unclosed quote"});
        bool known = true, count = true;
        if (cmd == "end") count = args.empty();
        else if (cmd == "open") { count = !args.empty(); for (size_t i = 1; i < args.size(); ++i) if (args[i].find('=') == std::string::npos || args[i][0] == '=') count = false; }
        else if (remainder) count = args.size() == 2;
        else if (cmd == "wait") count = args.size() <= 1;
        else if (cmd == "each") count = args.size() == 1 || args.size() == 2;
        else if (cmd == "action" || cmd == "timeout" || cmd == "pause" || cmd == "log" || cmd == "section" || cmd == "on-error") count = args.size() == 1;
        else known = false;
        if (!known) result.errors.push_back({lineNo, "Unknown step " + cmd});
        if (!count) result.errors.push_back({lineNo, "Wrong argument count or parameter"});
        if ((cmd == "wait" || cmd == "timeout" || cmd == "pause") && !args.empty() && !number(args[0])) result.errors.push_back({lineNo, "Expected a number"});
        if (cmd == "each" && args.size() == 2 && !number(args[1], true)) result.errors.push_back({lineNo, "Expected an integer limit"});
        if (cmd == "on-error" && args.size() == 1 && args[0] != "stop" && args[0] != "continue") result.errors.push_back({lineNo, "Expected stop or continue"});
        if (cmd == "end") {
            if (blocks.size() == 1) result.errors.push_back({lineNo, "Unbalanced end"});
            else blocks.pop_back();
        } else if (known) {
            blocks.back().steps->push_back({cmd, expanded, args, {}, lineNo});
            if (cmd == "each" || cmd == "if" || cmd == "if-not") {
                Step& step = blocks.back().steps->back();
                blocks.push_back({&step.body, lineNo, cmd == "each"});
            }
        }
    }
    for (size_t i = 1; i < blocks.size(); ++i) result.errors.push_back({blocks[i].line, "Unclosed block"});
    return result;
}
std::string expandRows(const std::string& text, const std::string& id, const std::string& label) {
    std::string out = text;
    for (const auto& entry : {std::make_pair(std::string("${row.id}"), id), std::make_pair(std::string("${row.label}"), label)}) {
        size_t pos = 0;
        while ((pos = out.find(entry.first, pos)) != std::string::npos) { out.replace(pos, entry.first.size(), entry.second); pos += entry.second.size(); }
    }
    return out;
}
}
