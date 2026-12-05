#include "bmp/BmpImage.h"

#include <cstring>
#include <limits>

#include "common/Error.h"

namespace veo {

namespace {

const size_t kFileHeaderSize = 14;
const size_t kInfoHeaderSize = 40;
const uint64_t kMaxPixelCount = 1ull << 28;
const uint32_t kCompressionNone = 0;
const uint32_t kCompressionRle8 = 1;
const uint32_t kCompressionRle4 = 2;

// provera poznatih velicina DIB zaglavlja
bool isKnownInfoHeader(uint32_t headerSize) {
    return headerSize == 40 || headerSize == 52 || headerSize == 56 || headerSize == 108 || headerSize == 124;
}

size_t computeRowStride(int width) {
    return (static_cast<size_t>(width) * 3 + 3) & ~static_cast<size_t>(3);
}

}

size_t BmpImage::rowStride() const {
    return computeRowStride(width);
}

size_t BmpImage::paddingPerRow() const {
    return rowStride() - static_cast<size_t>(width) * 3;
}

RasterImage BmpImage::toRaster() const {
    RasterImage raster;
    raster.width = width;
    raster.height = height;
    raster.channels = 3;
    size_t rowBytes = static_cast<size_t>(width) * 3;
    size_t stride = rowStride();
    raster.samples.resize(rowBytes * height);
    // prepisuje redove bez bajtova poravnanja
    for (int row = 0; row < height; row++) {
        std::memcpy(&raster.samples[row * rowBytes], &pixelBytes[row * stride], rowBytes);
    }
    return raster;
}

void BmpImage::fromRaster(const RasterImage& raster) {
    if (raster.width != width || raster.height != height || raster.channels != 3) {
        throw StegoError("dimenzije slike se ne poklapaju");
    }
    size_t rowBytes = static_cast<size_t>(width) * 3;
    size_t stride = rowStride();
    if (raster.samples.size() != rowBytes * height) {
        throw StegoError("broj uzoraka se ne poklapa sa dimenzijama");
    }
    // bajtovi poravnanja ostaju kakvi su bili
    for (int row = 0; row < height; row++) {
        std::memcpy(&pixelBytes[row * stride], &raster.samples[row * rowBytes], rowBytes);
    }
}

BmpImage parseBmp(const ByteArray& fileBytes) {
    if (fileBytes.size() < kFileHeaderSize + kInfoHeaderSize) {
        throw StegoError("fajl je prekratak da bi bio BMP slika");
    }
    if (fileBytes[0] != 'B' || fileBytes[1] != 'M') {
        throw StegoError("fajl nije BMP slika, nedostaje potpis BM");
    }

    BmpImage image;
    // polja zaglavlja fajla
    image.declaredFileSize = readLe32(fileBytes, 2);
    image.pixelOffset = readLe32(fileBytes, 10);

    // polja zaglavlja slike
    image.infoHeaderSize = readLe32(fileBytes, 14);
    if (image.infoHeaderSize == 12) {
        throw StegoError("stari OS/2 BMP format nije podrzan");
    }
    if (!isKnownInfoHeader(image.infoHeaderSize)) {
        throw StegoError("nepoznata velicina zaglavlja slike, fajl je ostecen ili nije BMP");
    }
    if (kFileHeaderSize + image.infoHeaderSize > fileBytes.size()) {
        throw StegoError("fajl je skracen, zaglavlje nije celo");
    }

    int32_t width = static_cast<int32_t>(readLe32(fileBytes, 18));
    int32_t height = static_cast<int32_t>(readLe32(fileBytes, 22));
    uint16_t planes = readLe16(fileBytes, 26);
    uint16_t bitsPerPixel = readLe16(fileBytes, 28);
    uint32_t compression = readLe32(fileBytes, 30);

    if (planes != 1) {
        throw StegoError("neispravno zaglavlje, broj ravni mora biti 1");
    }
    if (compression == kCompressionRle8 || compression == kCompressionRle4) {
        throw StegoError("BMP sa RLE kompresijom nije podrzan");
    }
    if (compression != kCompressionNone) {
        throw StegoError("kompresovan BMP nije podrzan, tip kompresije " + std::to_string(compression));
    }
    if (bitsPerPixel == 1 || bitsPerPixel == 4 || bitsPerPixel == 8) {
        throw StegoError("paletna BMP slika nije podrzana, bita po pikselu " + std::to_string(bitsPerPixel));
    }
    if (bitsPerPixel != 24) {
        throw StegoError("podrzan je samo 24-bitni BMP, a slika ima bita po pikselu " + std::to_string(bitsPerPixel));
    }
    if (width <= 0) {
        throw StegoError("neispravna sirina slike u zaglavlju");
    }
    if (height == 0 || height == std::numeric_limits<int32_t>::min()) {
        throw StegoError("neispravna visina slike u zaglavlju");
    }

    // negativna visina znaci redosled odozgo
    image.topDown = height < 0;
    image.width = width;
    image.height = image.topDown ? -height : height;

    uint64_t pixelCount = static_cast<uint64_t>(image.width) * static_cast<uint64_t>(image.height);
    if (pixelCount > kMaxPixelCount) {
        throw StegoError("slika je prevelika za obradu");
    }

    size_t pixelDataSize = image.rowStride() * static_cast<size_t>(image.height);
    if (image.pixelOffset < kFileHeaderSize + image.infoHeaderSize || image.pixelOffset > fileBytes.size()) {
        throw StegoError("neispravan ofset do piksela u zaglavlju");
    }
    if (fileBytes.size() - image.pixelOffset < pixelDataSize) {
        throw StegoError("fajl je skracen, nedostaje deo piksela");
    }

    // fajl se deli na tri dela
    size_t pixelEnd = image.pixelOffset + pixelDataSize;
    image.headerBytes.assign(fileBytes.begin(), fileBytes.begin() + image.pixelOffset);
    image.pixelBytes.assign(fileBytes.begin() + image.pixelOffset, fileBytes.begin() + pixelEnd);
    image.trailingBytes.assign(fileBytes.begin() + pixelEnd, fileBytes.end());
    return image;
}

ByteArray serializeBmp(const BmpImage& image) {
    ByteArray fileBytes;
    fileBytes.reserve(image.headerBytes.size() + image.pixelBytes.size() + image.trailingBytes.size());
    fileBytes.insert(fileBytes.end(), image.headerBytes.begin(), image.headerBytes.end());
    fileBytes.insert(fileBytes.end(), image.pixelBytes.begin(), image.pixelBytes.end());
    fileBytes.insert(fileBytes.end(), image.trailingBytes.begin(), image.trailingBytes.end());
    return fileBytes;
}

BmpImage loadBmp(const std::string& path) {
    return parseBmp(readFile(path));
}

void saveBmp(const std::string& path, const BmpImage& image) {
    writeFile(path, serializeBmp(image));
}

BmpImage createBmp(int width, int height) {
    if (width <= 0 || height <= 0) {
        throw StegoError("dimenzije nove slike moraju biti pozitivne");
    }
    if (static_cast<uint64_t>(width) * static_cast<uint64_t>(height) > kMaxPixelCount) {
        throw StegoError("slika je prevelika za obradu");
    }

    BmpImage image;
    image.width = width;
    image.height = height;
    image.topDown = false;
    image.infoHeaderSize = static_cast<uint32_t>(kInfoHeaderSize);
    image.pixelOffset = static_cast<uint32_t>(kFileHeaderSize + kInfoHeaderSize);

    size_t pixelDataSize = image.rowStride() * static_cast<size_t>(height);
    image.declaredFileSize = static_cast<uint32_t>(image.pixelOffset + pixelDataSize);
    image.pixelBytes.assign(pixelDataSize, 0);

    // zaglavlje se upisuje polje po polje
    ByteArray& header = image.headerBytes;
    header.assign(image.pixelOffset, 0);
    header[0] = 'B';
    header[1] = 'M';
    writeLe32(header, 2, image.declaredFileSize);
    writeLe32(header, 10, image.pixelOffset);
    writeLe32(header, 14, image.infoHeaderSize);
    writeLe32(header, 18, static_cast<uint32_t>(width));
    writeLe32(header, 22, static_cast<uint32_t>(height));
    writeLe16(header, 26, 1);
    writeLe16(header, 28, 24);
    writeLe32(header, 30, kCompressionNone);
    writeLe32(header, 34, static_cast<uint32_t>(pixelDataSize));
    writeLe32(header, 38, 2835);
    writeLe32(header, 42, 2835);
    return image;
}

}
