#pragma once

#include <stdexcept>
#include <string>

namespace veo {

// greska koju alat prijavljuje korisniku
class StegoError : public std::runtime_error {
public:
    explicit StegoError(const std::string& message) : std::runtime_error(message) {}
};

}
