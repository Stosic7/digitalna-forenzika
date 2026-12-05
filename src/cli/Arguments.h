#pragma once

#include <map>
#include <string>
#include <vector>

namespace veo {

// rasclanjeni argumenti komandne linije
struct Arguments {
    std::string command;
    std::vector<std::string> positional;
    std::map<std::string, std::string> options;

    bool hasOption(const std::string& name) const;
    std::string getOption(const std::string& name, const std::string& defaultValue) const;
    int getNumber(const std::string& name, int defaultValue) const;
};

Arguments parseArguments(int argc, char* argv[]);

}
