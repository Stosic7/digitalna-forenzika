#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "common/ByteUtils.h"
#include "common/RasterImage.h"

namespace veo {

const uint32_t kDefaultKdfIterations = 100000;
const int kMaxBitsPerSample = 4;

enum class EmbedMethod {
    Replace,
    Match
};

// podesavanja ugradjivanja i izdvajanja
struct StegoOptions {
    int bitsPerSample = 1;
    EmbedMethod method = EmbedMethod::Replace;
    std::string password;
    uint32_t kdfIterations = kDefaultKdfIterations;
};

// brojke koje opisuju jedno ugradjivanje
struct EmbedReport {
    size_t payloadBytes = 0;
    size_t capacityBytes = 0;
    size_t usedSamples = 0;
    size_t changedSamples = 0;
    double fillRatio = 0.0;
};

struct ExtractedFile {
    std::string fileName;
    ByteArray data;
    int bitsPerSample = 0;
};

// ukupan broj bajtova koji staje
size_t totalCapacityBytes(const RasterImage& image, int bitsPerSample);

// najveca datoteka koja moze da stane
size_t maxFileSize(const RasterImage& image, int bitsPerSample, size_t nameLength);

EmbedReport embedFile(RasterImage& image, const std::string& fileName, const ByteArray& data, const StegoOptions& options);

// nula bitova znaci automatsko prepoznavanje
ExtractedFile extractFile(const RasterImage& image, const StegoOptions& options);

// trazi potpis alata bez lozinke
int findPlainSignature(const RasterImage& image);

}
