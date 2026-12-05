#include "TestFramework.h"
#include "TestHelpers.h"

#include "bmp/BmpImage.h"

using namespace veo;

// ucitaj pa snimi mora dati isto
TEST(bmpRoundTripKeepsEveryByte) {
    for (int width = 1; width <= 9; width++) {
        ByteArray file = test::makeBmpFile(width, 5, false);
        BmpImage image = parseBmp(file);
        CHECK(serializeBmp(image) == file);
        CHECK(image.width == width);
        CHECK(image.height == 5);
        CHECK(!image.topDown);
    }
}

TEST(bmpRowPaddingIsComputed) {
    CHECK(parseBmp(test::makeBmpFile(1, 2, false)).paddingPerRow() == 1);
    CHECK(parseBmp(test::makeBmpFile(2, 2, false)).paddingPerRow() == 2);
    CHECK(parseBmp(test::makeBmpFile(3, 2, false)).paddingPerRow() == 3);
    CHECK(parseBmp(test::makeBmpFile(4, 2, false)).paddingPerRow() == 0);
    CHECK(parseBmp(test::makeBmpFile(5, 2, false)).rowStride() == 16);
}

TEST(bmpTopDownIsSupported) {
    ByteArray file = test::makeBmpFile(7, 4, true);
    BmpImage image = parseBmp(file);
    CHECK(image.topDown);
    CHECK(image.height == 4);
    CHECK(serializeBmp(image) == file);
}

// izmena piksela ne dira poravnanje
TEST(bmpPaddingSurvivesPixelChange) {
    ByteArray file = test::makeBmpFile(5, 3, false);
    BmpImage image = parseBmp(file);
    RasterImage raster = image.toRaster();
    CHECK(raster.samples.size() == 5 * 3 * 3);
    for (uint8_t& sample : raster.samples) {
        sample = static_cast<uint8_t>(sample ^ 0xFF);
    }
    image.fromRaster(raster);
    ByteArray changed = serializeBmp(image);
    CHECK(changed.size() == file.size());
    size_t stride = image.rowStride();
    for (int row = 0; row < 3; row++) {
        CHECK(changed[54 + row * stride + 15] == 0xAB);
    }
    for (size_t i = 0; i < 54; i++) {
        CHECK(changed[i] == file[i]);
    }
    CHECK(changed[54] == static_cast<uint8_t>(file[54] ^ 0xFF));
}

TEST(bmpTrailingBytesArePreserved) {
    ByteArray file = test::makeBmpFile(4, 4, false);
    file.push_back(0x11);
    file.push_back(0x22);
    BmpImage image = parseBmp(file);
    CHECK(image.trailingBytes.size() == 2);
    CHECK(serializeBmp(image) == file);
}

// vece zaglavlje pomera pocetak piksela
TEST(bmpLargerHeaderIsAccepted) {
    ByteArray small = test::makeBmpFile(6, 2, false);
    ByteArray file(small.begin(), small.begin() + 54);
    file.insert(file.end(), 84, 0);
    file.insert(file.end(), small.begin() + 54, small.end());
    writeLe32(file, 10, 138);
    writeLe32(file, 14, 124);
    BmpImage image = parseBmp(file);
    CHECK(image.infoHeaderSize == 124);
    CHECK(image.pixelOffset == 138);
    CHECK(serializeBmp(image) == file);
}

TEST(bmpRejectsFilesThatAreNotBmp) {
    ByteArray png = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    png.resize(100, 0);
    CHECK_THROWS(parseBmp(png), "nije BMP");
    CHECK_THROWS(parseBmp(ByteArray(10, 0)), "prekratak");
    CHECK_THROWS(parseBmp(ByteArray()), "prekratak");
}

TEST(bmpRejectsTruncatedFile) {
    ByteArray file = test::makeBmpFile(8, 8, false);
    file.resize(file.size() - 1);
    CHECK_THROWS(parseBmp(file), "skracen");
    file.resize(60);
    CHECK_THROWS(parseBmp(file), "skracen");
}

TEST(bmpRejectsUnsupportedVariants) {
    ByteArray palette = test::makeBmpFile(4, 4, false);
    writeLe16(palette, 28, 8);
    CHECK_THROWS(parseBmp(palette), "paletna");

    ByteArray rle = test::makeBmpFile(4, 4, false);
    writeLe16(rle, 28, 8);
    writeLe32(rle, 30, 1);
    CHECK_THROWS(parseBmp(rle), "RLE");

    ByteArray deep = test::makeBmpFile(4, 4, false);
    writeLe16(deep, 28, 32);
    CHECK_THROWS(parseBmp(deep), "24-bitni");

    ByteArray bitfields = test::makeBmpFile(4, 4, false);
    writeLe32(bitfields, 30, 3);
    CHECK_THROWS(parseBmp(bitfields), "kompresovan");

    ByteArray oldFormat = test::makeBmpFile(4, 4, false);
    writeLe32(oldFormat, 14, 12);
    CHECK_THROWS(parseBmp(oldFormat), "OS/2");
}

TEST(bmpRejectsDamagedHeader) {
    ByteArray zeroWidth = test::makeBmpFile(4, 4, false);
    writeLe32(zeroWidth, 18, 0);
    CHECK_THROWS(parseBmp(zeroWidth), "sirina");

    ByteArray negativeWidth = test::makeBmpFile(4, 4, false);
    writeLe32(negativeWidth, 18, 0xFFFFFFF0u);
    CHECK_THROWS(parseBmp(negativeWidth), "sirina");

    ByteArray zeroHeight = test::makeBmpFile(4, 4, false);
    writeLe32(zeroHeight, 22, 0);
    CHECK_THROWS(parseBmp(zeroHeight), "visina");

    ByteArray hugeImage = test::makeBmpFile(4, 4, false);
    writeLe32(hugeImage, 18, 0x7FFFFFFF);
    writeLe32(hugeImage, 22, 0x7FFFFFFF);
    CHECK_THROWS(parseBmp(hugeImage), "prevelika");

    ByteArray badOffset = test::makeBmpFile(4, 4, false);
    writeLe32(badOffset, 10, 20);
    CHECK_THROWS(parseBmp(badOffset), "ofset");

    ByteArray farOffset = test::makeBmpFile(4, 4, false);
    writeLe32(farOffset, 10, 0x00FFFFFF);
    CHECK_THROWS(parseBmp(farOffset), "ofset");

    ByteArray badHeaderSize = test::makeBmpFile(4, 4, false);
    writeLe32(badHeaderSize, 14, 41);
    CHECK_THROWS(parseBmp(badHeaderSize), "zaglavlja");

    ByteArray badPlanes = test::makeBmpFile(4, 4, false);
    writeLe16(badPlanes, 26, 3);
    CHECK_THROWS(parseBmp(badPlanes), "ravni");
}

TEST(bmpCreateProducesValidFile) {
    BmpImage image = createBmp(10, 6);
    ByteArray file = serializeBmp(image);
    CHECK(file.size() == 54 + 32 * 6);
    BmpImage parsed = parseBmp(file);
    CHECK(parsed.width == 10);
    CHECK(parsed.height == 6);
    CHECK(parsed.declaredFileSize == file.size());
    CHECK(parsed.pixelOffset == 54);
    CHECK_THROWS(createBmp(0, 5), "pozitivne");
}

TEST(bmpRasterSizeMustMatch) {
    BmpImage image = parseBmp(test::makeBmpFile(4, 4, false));
    RasterImage wrong = test::makeNoiseImage(5, 4, "pogresna");
    CHECK_THROWS(image.fromRaster(wrong), "dimenzije");
}
