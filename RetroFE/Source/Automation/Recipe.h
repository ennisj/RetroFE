#pragma once

#include <map>
#include <string>
#include <vector>

namespace Automation {
struct Step {
    std::string command, text;
    std::vector<std::string> args;
    std::vector<Step> body;
    size_t line = 0;
};
struct ParseError { size_t line; std::string message; };
struct Recipe { std::vector<Step> steps; std::vector<ParseError> errors; };
// Variables are expanded in the parsed text; row variables remain until execution.
Recipe parse(const std::string& text, const std::map<std::string, std::string>& variables);
std::string expandRows(const std::string& text, const std::string& id, const std::string& label);
}
