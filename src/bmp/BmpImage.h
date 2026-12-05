#pragma once

#include <cstdint>
#include <string>

#include "common/ByteUtils.h"
#include "common/RasterImage.h"

namespace veo {

// ucitan BMP fajl podeljen na delove
struct BmpImage {
    int width = 0;
    int height = 0;
    bool topDown = false;
    uint32_t declaredFileSize = 0;
    uint32_t pixelOffset = 0;
    uint32_t infoHeaderSize = 0;
    ByteArray headerBytes;
    ByteArray pixelBytes;
    ByteArray trailingBytes;

    size_t rowStride() const;
    size_t paddingPerRow() const;

    // pretvaranje u neutralnu sliku i nazad
    RasterImage toRaster() const;
    void fromRaster(const RasterImage& raster);
};

BmpImage parseBmp(const ByteArray& fileBytes);
ByteArray serializeBmp(const BmpImage& image);

BmpImage loadBmp(const std::string& path);
void saveBmp(const std::string& path, const BmpImage& image);

// pravi novu praznu sliku od nule
BmpImage createBmp(int width, int height);

}
