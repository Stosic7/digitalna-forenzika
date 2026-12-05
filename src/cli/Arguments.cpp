#include "cli/Arguments.h"

#include <cstdlib>

#include "common/Error.h"

namespace veo {

namespace {

// opcije koje nemaju vrednost
bool isSwitch(const std::string& name) {
    return name == "force" || name == "help";
}

}

bool Arguments::hasOption(const std::string& name) const {
    return options.count(name) > 0;
}

std::string Arguments::getOption(const std::string& name, const std::string& defaultValue) const {
    auto found = options.find(name);
    if (found == options.end()) {
        return defaultValue;
    }
    return found->second;
}

int Arguments::getNumber(const std::string& name, int defaultValue) const {
    auto found = options.find(name);
    if (found == options.end()) {
        return defaultValue;
    }
    char* end = nullptr;
    long value = std::strtol(found->second.c_str(), &end, 10);
    if (found->second.empty() || *end != '\0') {
        throw StegoError("opcija --" + name + " mora biti ceo broj");
    }
    return static_cast<int>(value);
}

Arguments parseArguments(int argc, char* argv[]) {
    Arguments arguments;
    if (argc >= 2) {
        arguments.command = argv[1];
    }
    for (int i = 2; i < argc; i++) {
        std::string token = argv[i];
        if (token.rfind("--", 0) != 0) {
            arguments.positional.push_back(token);
            continue;
        }
        std::string name = token.substr(2);
        if (isSwitch(name)) {
            arguments.options[name] = "1";
            continue;
        }
        if (i + 1 >= argc) {
            throw StegoError("opciji --" + name + " nedostaje vrednost");
        }
        arguments.options[name] = argv[i + 1];
        i++;
    }
    return arguments;
}

}
