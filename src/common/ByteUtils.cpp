#include "common/ByteUtils.h"

#include <filesystem>
#include <fstream>

#include "common/Error.h"

namespace veo {

uint16_t readLe16(const ByteArray& data, size_t offset) {
    if (offset + 2 > data.size()) {
        throw StegoError("citanje van granica bafera");
    }
    return static_cast<uint16_t>(data[offset] | (data[offset + 1] << 8));
}

uint32_t readLe32(const ByteArray& data, size_t offset) {
    if (offset + 4 > data.size()) {
        throw StegoError("citanje van granica bafera");
    }
    uint32_t value = 0;
    for (int i = 3; i >= 0; i--) {
        value = (value << 8) | data[offset + i];
    }
    return value;
}

void writeLe16(ByteArray& data, size_t offset, uint16_t value) {
    if (offset + 2 > data.size()) {
        throw StegoError("upis van granica bafera");
    }
    data[offset] = static_cast<uint8_t>(value & 0xFF);
    data[offset + 1] = static_cast<uint8_t>(value >> 8);
}

void writeLe32(ByteArray& data, size_t offset, uint32_t value) {
    if (offset + 4 > data.size()) {
        throw StegoError("upis van granica bafera");
    }
    for (int i = 0; i < 4; i++) {
        data[offset + i] = static_cast<uint8_t>((value >> (8 * i)) & 0xFF);
    }
}

ByteArray readFile(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        throw StegoError("ne mogu da otvorim fajl " + path);
    }
    input.seekg(0, std::ios::end);
    std::streamoff fileSize = input.tellg();
    input.seekg(0, std::ios::beg);
    if (fileSize < 0) {
        throw StegoError("ne mogu da procitam fajl " + path);
    }
    ByteArray data(static_cast<size_t>(fileSize));
    if (fileSize > 0) {
        input.read(reinterpret_cast<char*>(data.data()), fileSize);
    }
    if (!input) {
        throw StegoError("ne mogu da procitam fajl " + path);
    }
    return data;
}

void writeFile(const std::string& path, const ByteArray& data) {
    // folder se pravi ako ne postoji
    std::filesystem::path folder = std::filesystem::path(path).parent_path();
    if (!folder.empty()) {
        std::error_code error;
        std::filesystem::create_directories(folder, error);
    }
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) {
        throw StegoError("ne mogu da napravim fajl " + path);
    }
    if (!data.empty()) {
        output.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    }
    if (!output) {
        throw StegoError("upis u fajl nije uspeo " + path);
    }
}

bool fileExists(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    return static_cast<bool>(input);
}

std::string toHex(const uint8_t* data, size_t length) {
    const char* digits = "0123456789abcdef";
    std::string text;
    text.reserve(length * 2);
    for (size_t i = 0; i < length; i++) {
        text.push_back(digits[data[i] >> 4]);
        text.push_back(digits[data[i] & 0x0F]);
    }
    return text;
}

std::string baseName(const std::string& path) {
    size_t lastSlash = path.find_last_of("/\\");
    if (lastSlash == std::string::npos) {
        return path;
    }
    return path.substr(lastSlash + 1);
}

}
