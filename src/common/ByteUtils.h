#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace veo {

using ByteArray = std::vector<uint8_t>;

// citanje brojeva u little endian redosledu
uint16_t readLe16(const ByteArray& data, size_t offset);
uint32_t readLe32(const ByteArray& data, size_t offset);

// upis brojeva u little endian redosledu
void writeLe16(ByteArray& data, size_t offset, uint16_t value);
void writeLe32(ByteArray& data, size_t offset, uint32_t value);

// rad sa celim fajlom odjednom
ByteArray readFile(const std::string& path);
void writeFile(const std::string& path, const ByteArray& data);
bool fileExists(const std::string& path);

// pomocne funkcije za tekst
std::string toHex(const uint8_t* data, size_t length);
std::string baseName(const std::string& path);

}
