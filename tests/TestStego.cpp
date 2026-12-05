#include "TestFramework.h"
#include "TestHelpers.h"

#include <set>

#include "bmp/BmpImage.h"
#include "stego/Embedder.h"
#include "stego/Payload.h"
#include "stego/PositionSequence.h"

using namespace veo;

namespace {

// sakrij pa izvuci jednu datoteku
bool roundTrip(const ByteArray& data, const std::string& name, const StegoOptions& options) {
    RasterImage image = test::makeNoiseImage(64, 48, "nosilac");
    embedFile(image, name, data, options);
    StegoOptions readOptions = options;
    readOptions.bitsPerSample = 0;
    ExtractedFile extracted = extractFile(image, readOptions);
    return extracted.data == data && extracted.fileName == name && extracted.bitsPerSample == options.bitsPerSample;
}

}

TEST(payloadHeaderLayout) {
    ByteArray payload = buildPayload("tajna.txt", test::textBytes("zdravo"));
    CHECK(payload.size() == kPayloadHeaderSize + 9 + 6);
    CHECK(payload[0] == 'V' && payload[1] == 'E' && payload[2] == 'O' && payload[3] == 'S');
    CHECK(payload[4] == kPayloadVersion);
    PayloadHeader header;
    CHECK(parsePayloadHeader(payload, header));
    CHECK(header.nameLength == 9);
    CHECK(header.dataLength == 6);
    payload[0] = 'X';
    CHECK(!parsePayloadHeader(payload, header));
}

// ime ne sme da nosi putanju
TEST(fileNameIsCleaned) {
    CHECK(cleanFileName("../../etc/passwd") == "passwd");
    CHECK(cleanFileName("folder\\tajna.pdf") == "tajna.pdf");
    CHECK(cleanFileName("") == "izdvojeno.bin");
    CHECK(cleanFileName("..") == "izdvojeno.bin");
    CHECK(cleanFileName("a/b/") == "izdvojeno.bin");
    CHECK(cleanFileName(std::string(300, 'x')).size() == kMaxFileNameLength);
}

TEST(roundTripAllCombinations) {
    ByteArray text = test::textBytes("Ovo je tajna poruka za proveru alata.");
    ByteArray binary = test::randomBytes(700, "binarni fajl");
    for (int bitsPerSample = 1; bitsPerSample <= 4; bitsPerSample++) {
        CHECK(roundTrip(text, "poruka.txt", test::fastOptions("", bitsPerSample, EmbedMethod::Replace)));
        CHECK(roundTrip(binary, "podaci.bin", test::fastOptions("", bitsPerSample, EmbedMethod::Replace)));
        CHECK(roundTrip(binary, "podaci.bin", test::fastOptions("lozinka", bitsPerSample, EmbedMethod::Replace)));
    }
    CHECK(roundTrip(text, "poruka.txt", test::fastOptions("", 1, EmbedMethod::Match)));
    CHECK(roundTrip(binary, "podaci.bin", test::fastOptions("lozinka", 1, EmbedMethod::Match)));
}

TEST(roundTripEmptyFile) {
    CHECK(roundTrip(ByteArray(), "prazno.txt", test::fastOptions("", 1, EmbedMethod::Replace)));
    CHECK(roundTrip(ByteArray(), "prazno.txt", test::fastOptions("abc", 3, EmbedMethod::Replace)));
    CHECK(roundTrip(ByteArray(), "prazno.txt", test::fastOptions("abc", 1, EmbedMethod::Match)));
}

// kapacitet se racuna iz broja uzoraka
TEST(capacityIsComputedFromSamples) {
    RasterImage image = test::makeNoiseImage(100, 100, "kapacitet");
    CHECK(totalCapacityBytes(image, 1) == 3750);
    CHECK(totalCapacityBytes(image, 2) == 7500);
    CHECK(totalCapacityBytes(image, 4) == 15000);
    CHECK(maxFileSize(image, 1, 9) == 3750 - 14 - 9);
    CHECK_THROWS(totalCapacityBytes(image, 5), "od 1 do 4");
    RasterImage tiny = test::makeNoiseImage(2, 2, "malo");
    CHECK(maxFileSize(tiny, 1, 0) == 0);
}

TEST(contentExactlyAtCapacity) {
    for (int bitsPerSample = 1; bitsPerSample <= 4; bitsPerSample++) {
        RasterImage image = test::makeNoiseImage(31, 17, "granica");
        std::string name = "pun.bin";
        size_t limit = maxFileSize(image, bitsPerSample, name.size());
        ByteArray data = test::randomBytes(limit, "tacno do vrha");
        StegoOptions options = test::fastOptions("kljuc", bitsPerSample, EmbedMethod::Replace);

        RasterImage full = image;
        EmbedReport report = embedFile(full, name, data, options);
        CHECK(report.payloadBytes == report.capacityBytes);
        CHECK(extractFile(full, options).data == data);

        // jedan bajt vise vec ne staje
        data.push_back(0);
        RasterImage overflow = image;
        CHECK_THROWS(embedFile(overflow, name, data, options), "veci od kapaciteta");
        CHECK(overflow.samples == image.samples);
    }
}

TEST(wrongPasswordGivesClearError) {
    RasterImage image = test::makeNoiseImage(64, 64, "lozinke");
    ByteArray data = test::randomBytes(300, "sadrzaj");
    embedFile(image, "a.bin", data, test::fastOptions("prava lozinka", 1, EmbedMethod::Replace));
    CHECK_THROWS(extractFile(image, test::fastOptions("pogresna", 0, EmbedMethod::Replace)), "nije pronadjen");
    CHECK_THROWS(extractFile(image, test::fastOptions("", 0, EmbedMethod::Replace)), "nije pronadjen");
    CHECK(extractFile(image, test::fastOptions("prava lozinka", 0, EmbedMethod::Replace)).data == data);
}

TEST(cleanImageGivesClearError) {
    RasterImage image = test::makeNoiseImage(64, 64, "cista slika");
    CHECK_THROWS(extractFile(image, test::fastOptions("", 0, EmbedMethod::Replace)), "nije pronadjen");
    CHECK_THROWS(extractFile(image, test::fastOptions("lozinka", 0, EmbedMethod::Replace)), "nije pronadjen");
    CHECK(findPlainSignature(image) == 0);
}

TEST(wrongBitCountGivesClearError) {
    RasterImage image = test::makeNoiseImage(64, 64, "bitovi");
    embedFile(image, "a.bin", test::randomBytes(100, "x"), test::fastOptions("", 2, EmbedMethod::Replace));
    CHECK_THROWS(extractFile(image, test::fastOptions("", 1, EmbedMethod::Replace)), "nije pronadjen");
    CHECK(extractFile(image, test::fastOptions("", 2, EmbedMethod::Replace)).bitsPerSample == 2);
}

// ostecenje posle ugradjivanja hvata CRC32
TEST(damagedStegoImageIsDetected) {
    RasterImage image = test::makeNoiseImage(64, 64, "ostecenje");
    ByteArray data = test::randomBytes(400, "sadrzaj");
    embedFile(image, "a.bin", data, test::fastOptions("", 1, EmbedMethod::Replace));

    RasterImage damagedData = image;
    damagedData.samples[1000] ^= 1;
    CHECK_THROWS(extractFile(damagedData, test::fastOptions("", 1, EmbedMethod::Replace)), "kontrolna suma");

    // najvisi bit polja duzine podataka
    RasterImage damagedLength = image;
    damagedLength.samples[72] ^= 1;
    CHECK_THROWS(extractFile(damagedLength, test::fastOptions("", 1, EmbedMethod::Replace)), "osteceno");

    RasterImage damagedMagic = image;
    damagedMagic.samples[0] ^= 1;
    CHECK_THROWS(extractFile(damagedMagic, test::fastOptions("", 1, EmbedMethod::Replace)), "nije pronadjen");
}

// zamena dira samo najnize bitove
TEST(replaceChangesOnlyLowBits) {
    for (int bitsPerSample = 1; bitsPerSample <= 4; bitsPerSample++) {
        RasterImage original = test::makeNoiseImage(40, 40, "bitovi zamene");
        RasterImage changed = original;
        EmbedReport report = embedFile(changed, "a.bin", test::randomBytes(200, "p"), test::fastOptions("", bitsPerSample, EmbedMethod::Replace));
        uint8_t highMask = static_cast<uint8_t>(0xFF << bitsPerSample);
        for (size_t i = 0; i < original.samples.size(); i++) {
            CHECK(((original.samples[i] ^ changed.samples[i]) & highMask) == 0);
            if (i >= report.usedSamples) {
                CHECK(original.samples[i] == changed.samples[i]);
            }
        }
    }
}

// matching menja uzorak najvise za jedan
TEST(matchChangesByAtMostOne) {
    RasterImage original = test::makeNoiseImage(40, 40, "matching");
    RasterImage changed = original;
    embedFile(changed, "a.bin", test::randomBytes(500, "p"), test::fastOptions("lozinka", 1, EmbedMethod::Match));
    size_t wentUp = 0;
    size_t wentDown = 0;
    for (size_t i = 0; i < original.samples.size(); i++) {
        int delta = static_cast<int>(changed.samples[i]) - static_cast<int>(original.samples[i]);
        CHECK(delta >= -1 && delta <= 1);
        if (delta == 1) {
            wentUp++;
        }
        if (delta == -1) {
            wentDown++;
        }
    }
    CHECK(wentUp > 500);
    CHECK(wentDown > 500);
}

TEST(matchHandlesExtremeValues) {
    RasterImage black = test::makeNoiseImage(32, 32, "crna");
    RasterImage white = black;
    for (size_t i = 0; i < black.samples.size(); i++) {
        black.samples[i] = 0;
        white.samples[i] = 255;
    }
    ByteArray data = test::randomBytes(200, "ivice");
    StegoOptions options = test::fastOptions("", 1, EmbedMethod::Match);
    embedFile(black, "a.bin", data, options);
    embedFile(white, "a.bin", data, options);
    for (size_t i = 0; i < black.samples.size(); i++) {
        CHECK(black.samples[i] <= 1);
        CHECK(white.samples[i] >= 254);
    }
    CHECK(extractFile(black, options).data == data);
    CHECK(extractFile(white, options).data == data);
}

TEST(matchNeedsOneBit) {
    RasterImage image = test::makeNoiseImage(32, 32, "x");
    CHECK_THROWS(embedFile(image, "a", ByteArray(5, 1), test::fastOptions("", 2, EmbedMethod::Match)), "jednim bitom");
    CHECK_THROWS(embedFile(image, "a", ByteArray(5, 1), test::fastOptions("", 0, EmbedMethod::Replace)), "od 1 do 4");
}

TEST(embeddingIsRepeatable) {
    ByteArray data = test::randomBytes(300, "ponovljivost");
    RasterImage first = test::makeNoiseImage(50, 50, "ista slika");
    RasterImage second = first;
    RasterImage third = first;
    embedFile(first, "a.bin", data, test::fastOptions("lozinka", 1, EmbedMethod::Match));
    embedFile(second, "a.bin", data, test::fastOptions("lozinka", 1, EmbedMethod::Match));
    embedFile(third, "a.bin", data, test::fastOptions("druga lozinka", 1, EmbedMethod::Match));
    CHECK(first.samples == second.samples);
    CHECK(first.samples != third.samples);
}

// sa lozinkom izmene su rasute
TEST(passwordSpreadsChanges) {
    RasterImage original = test::makeNoiseImage(100, 100, "raspored");
    ByteArray data = test::randomBytes(200, "kratka poruka");
    RasterImage sequential = original;
    RasterImage shuffled = original;
    EmbedReport report = embedFile(sequential, "a.bin", data, test::fastOptions("", 1, EmbedMethod::Replace));
    embedFile(shuffled, "a.bin", data, test::fastOptions("lozinka", 1, EmbedMethod::Replace));

    size_t lastSequential = 0;
    size_t lastShuffled = 0;
    for (size_t i = 0; i < original.samples.size(); i++) {
        if (sequential.samples[i] != original.samples[i]) {
            lastSequential = i;
        }
        if (shuffled.samples[i] != original.samples[i]) {
            lastShuffled = i;
        }
    }
    CHECK(lastSequential < report.usedSamples);
    CHECK(lastShuffled > original.samples.size() * 9 / 10);
}

TEST(plainSignatureIsVisibleOnlyWithoutPassword) {
    ByteArray data = test::randomBytes(100, "potpis");
    for (int bitsPerSample = 1; bitsPerSample <= 4; bitsPerSample++) {
        RasterImage open = test::makeNoiseImage(60, 60, "otvoreno");
        embedFile(open, "a.bin", data, test::fastOptions("", bitsPerSample, EmbedMethod::Replace));
        CHECK(findPlainSignature(open) == bitsPerSample);
    }
    RasterImage hidden = test::makeNoiseImage(60, 60, "zakljucano");
    embedFile(hidden, "a.bin", data, test::fastOptions("lozinka", 1, EmbedMethod::Replace));
    CHECK(findPlainSignature(hidden) == 0);
}

// raspored mora biti prava permutacija
TEST(positionSequenceIsPermutation) {
    ByteArray key = test::textBytes("kljuc za raspored");
    PositionSequence shuffled(1000, key, true);
    std::set<size_t> seen;
    bool inOrder = true;
    for (size_t i = 0; i < 1000; i++) {
        size_t position = shuffled.next();
        CHECK(position < 1000);
        if (position != i) {
            inOrder = false;
        }
        seen.insert(position);
    }
    CHECK(seen.size() == 1000);
    CHECK(!inOrder);
    CHECK_THROWS(shuffled.next(), "nema vise");

    PositionSequence sequential(5, key, false);
    for (size_t i = 0; i < 5; i++) {
        CHECK(sequential.next() == i);
    }
    CHECK_THROWS(sequential.next(), "nema vise");
}

// zaglavlje i poravnanje fajla ostaju isti
TEST(bmpFileKeepsHeaderAndPadding) {
    ByteArray originalFile = test::makeBmpFile(33, 21, false);
    BmpImage image = parseBmp(originalFile);
    RasterImage raster = image.toRaster();
    embedFile(raster, "tajna.txt", test::randomBytes(150, "bmp"), test::fastOptions("lozinka", 1, EmbedMethod::Replace));
    image.fromRaster(raster);
    ByteArray stegoFile = serializeBmp(image);

    CHECK(stegoFile.size() == originalFile.size());
    size_t rowBytes = 33 * 3;
    size_t stride = image.rowStride();
    size_t differences = 0;
    for (size_t i = 0; i < originalFile.size(); i++) {
        if (stegoFile[i] == originalFile[i]) {
            continue;
        }
        differences++;
        CHECK(i >= 54);
        CHECK((i - 54) % stride < rowBytes);
        CHECK((stegoFile[i] ^ originalFile[i]) == 1);
    }
    CHECK(differences > 0);
    CHECK(extractFile(parseBmp(stegoFile).toRaster(), test::fastOptions("lozinka", 0, EmbedMethod::Replace)).fileName == "tajna.txt");
}
