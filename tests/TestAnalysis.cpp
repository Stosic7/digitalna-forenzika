#include "TestFramework.h"
#include "TestHelpers.h"

#include <cmath>

#include "analysis/BitPlane.h"
#include "analysis/ChiSquare.h"
#include "analysis/Histogram.h"
#include "analysis/Metrics.h"
#include "analysis/RsAnalysis.h"
#include "stego/Embedder.h"

using namespace veo;

namespace {

// ugradjuje slucajan sadrzaj zadate popunjenosti
RasterImage embedWithFill(const RasterImage& cover, double fill, const std::string& password, EmbedMethod method) {
    RasterImage image = cover;
    size_t capacity = maxFileSize(image, 1, 5);
    size_t dataSize = static_cast<size_t>(capacity * fill);
    embedFile(image, "a.bin", test::randomBytes(dataSize, "eksperiment"), test::fastOptions(password, 1, method));
    return image;
}

}

// poznate vrednosti gama funkcije
TEST(gammaFunctionKnownValues) {
    CHECK_NEAR(upperIncompleteGamma(1.0, 1.0), std::exp(-1.0), 1e-10);
    CHECK_NEAR(upperIncompleteGamma(0.5, 0.5), 0.317310507863, 1e-9);
    CHECK_NEAR(upperIncompleteGamma(5.0, 18.307 / 2.0), 0.05, 1e-4);
    CHECK_NEAR(upperIncompleteGamma(63.5, 63.5), 0.4832, 1e-3);
    CHECK_NEAR(upperIncompleteGamma(3.0, 0.0), 1.0, 1e-12);
    CHECK_THROWS(upperIncompleteGamma(0.0, 1.0), "gama");
}

TEST(chiSquareOnHandMadeHistograms) {
    std::array<uint64_t, 256> equalPairs{};
    std::array<uint64_t, 256> unequalPairs{};
    for (int value = 0; value < 256; value++) {
        equalPairs[value] = 100 + value / 2;
        unequalPairs[value] = value % 2 == 0 ? 150 : 50;
    }
    ChiSquareResult equalResult = chiSquareFromHistogram(equalPairs);
    CHECK(equalResult.degreesOfFreedom == 127);
    CHECK_NEAR(equalResult.statistic, 0.0, 1e-9);
    CHECK_NEAR(equalResult.probability, 1.0, 1e-9);

    ChiSquareResult unequalResult = chiSquareFromHistogram(unequalPairs);
    CHECK_NEAR(unequalResult.statistic, 128 * 25.0, 1e-6);
    CHECK(unequalResult.probability < 1e-6);

    std::array<uint64_t, 256> empty{};
    CHECK(chiSquareFromHistogram(empty).probability == 0.0);
}

// napad razlikuje cistu i punu sliku
TEST(chiSquareDetectsSequentialReplacement) {
    RasterImage cover = test::makeUnbalancedImage(128, 128);
    ChiSquareScan cleanScan = chiSquareScan(cover, 50);
    CHECK(cleanScan.wholeImage.probability < 0.01);
    CHECK(cleanScan.estimatedFill == 0.0);

    RasterImage full = embedWithFill(cover, 1.0, "", EmbedMethod::Replace);
    ChiSquareScan fullScan = chiSquareScan(full, 50);
    CHECK(fullScan.wholeImage.probability > 0.5);
    CHECK(fullScan.estimatedFill > 0.95);

    RasterImage half = embedWithFill(cover, 0.5, "", EmbedMethod::Replace);
    ChiSquareScan halfScan = chiSquareScan(half, 50);
    CHECK(halfScan.estimatedFill > 0.4);
    CHECK(halfScan.estimatedFill < 0.6);
    CHECK(halfScan.wholeImage.probability < 0.01);
}

// rasut sadrzaj i matching izmicu napadu
TEST(chiSquareMissesSpreadAndMatching) {
    RasterImage cover = test::makeUnbalancedImage(128, 128);
    RasterImage spread = embedWithFill(cover, 0.3, "lozinka", EmbedMethod::Replace);
    CHECK(chiSquareScan(spread, 50).estimatedFill == 0.0);

    // histogram sa nagibom ostaje neujednacen
    RasterImage sloped = test::makeSlopedImage(128, 128);
    CHECK(chiSquareScan(sloped, 50).wholeImage.probability < 0.01);
    RasterImage matched = embedWithFill(sloped, 1.0, "", EmbedMethod::Match);
    CHECK(chiSquareScan(matched, 50).wholeImage.probability < 0.01);
    RasterImage replaced = embedWithFill(sloped, 1.0, "", EmbedMethod::Replace);
    CHECK(chiSquareScan(replaced, 50).wholeImage.probability > 0.5);
}

TEST(rsEstimatesMessageLength) {
    RasterImage cover = test::makeSmoothImage(256, 256);
    CHECK(std::fabs(rsAnalysis(cover).averageFill) < 0.08);

    RasterImage half = embedWithFill(cover, 0.5, "lozinka", EmbedMethod::Replace);
    CHECK_NEAR(rsAnalysis(half).averageFill, 0.5, 0.1);

    RasterImage most = embedWithFill(cover, 0.9, "lozinka", EmbedMethod::Replace);
    CHECK(rsAnalysis(most).averageFill > 0.75);

    // puna slika ne zbunjuje procenu
    RasterImage full = embedWithFill(cover, 1.0, "lozinka", EmbedMethod::Replace);
    CHECK(rsAnalysis(full).averageFill > 0.9);
    CHECK(rsAnalysis(full).averageFill <= 1.0);
}

// analiza RS ne vidi matching
TEST(rsMissesMatching) {
    RasterImage cover = test::makeSmoothImage(256, 256);
    RasterImage matched = embedWithFill(cover, 0.5, "lozinka", EmbedMethod::Match);
    RasterImage replaced = embedWithFill(cover, 0.5, "lozinka", EmbedMethod::Replace);
    CHECK(rsAnalysis(matched).averageFill < rsAnalysis(replaced).averageFill - 0.2);
}

TEST(rsGroupCountsBehaveAsExpected) {
    RasterImage cover = test::makeSmoothImage(256, 256);
    RsResult result = rsAnalysis(cover);
    CHECK(result.channels.size() == 3);
    for (const RsChannelResult& channel : result.channels) {
        CHECK(channel.original.regularPositive > channel.original.singularPositive);
        CHECK(channel.original.regularNegative > channel.original.singularNegative);
        CHECK_NEAR(channel.original.regularPositive, channel.original.regularNegative, 0.03);
    }
    RasterImage tiny = test::makeNoiseImage(3, 3, "malo");
    CHECK_THROWS(rsAnalysis(tiny), "premala");
}

TEST(metricsKnownValues) {
    RasterImage first = test::makeNoiseImage(2, 2, "metrike");
    RasterImage second = first;
    ImageDifference same = compareImages(first, second);
    CHECK(same.identical);
    CHECK(same.changedSamples == 0);

    first.samples[5] = 100;
    second.samples[5] = 103;
    ImageDifference difference = compareImages(first, second);
    CHECK(!difference.identical);
    CHECK(difference.changedSamples == 1);
    CHECK(difference.largestChange == 3);
    CHECK(difference.firstChangedIndex == 5);
    CHECK_NEAR(difference.meanSquaredError, 9.0 / 12.0, 1e-12);
    CHECK_NEAR(difference.peakSignalToNoise, 10.0 * std::log10(255.0 * 255.0 / 0.75), 1e-9);

    RasterImage other = test::makeNoiseImage(3, 2, "druga");
    CHECK_THROWS(compareImages(first, other), "dimenzije");
}

// izmereni PSNR prati teorijsku vrednost
TEST(psnrMatchesTheory) {
    CHECK_NEAR(expectedPsnr(1), 51.14, 0.01);
    CHECK_NEAR(expectedPsnr(4), 31.85, 0.01);
    for (int bitsPerSample = 1; bitsPerSample <= 4; bitsPerSample++) {
        RasterImage cover = test::makeNoiseImage(128, 128, "psnr");
        RasterImage stego = cover;
        size_t dataSize = maxFileSize(cover, bitsPerSample, 5);
        embedFile(stego, "a.bin", test::randomBytes(dataSize, "pun"), test::fastOptions("", bitsPerSample, EmbedMethod::Replace));
        CHECK_NEAR(compareImages(cover, stego).peakSignalToNoise, expectedPsnr(bitsPerSample), 0.3);
    }
}

TEST(bitPlaneExtraction) {
    RasterImage image = test::makeNoiseImage(4, 4, "ravan");
    image.samples[0] = 0x01;
    image.samples[1] = 0x02;
    image.samples[2] = 0x80;
    RasterImage lowest = extractBitPlane(image, 0, kAllChannels);
    CHECK(lowest.samples[0] == 255);
    CHECK(lowest.samples[1] == 0);
    CHECK(lowest.samples[2] == 0);
    RasterImage highest = extractBitPlane(image, 7, kAllChannels);
    CHECK(highest.samples[2] == 255);

    // jedan kanal daje sivu sliku
    RasterImage onlyRed = extractBitPlane(image, 7, 2);
    CHECK(onlyRed.samples[0] == 255);
    CHECK(onlyRed.samples[1] == 255);
    CHECK(onlyRed.samples[2] == 255);
    CHECK_THROWS(extractBitPlane(image, 8, kAllChannels), "od 0 do 7");
    CHECK_THROWS(extractBitPlane(image, 0, 3), "kanal");
}

TEST(histogramBasics) {
    RasterImage image = test::makeNoiseImage(50, 40, "histogram");
    std::vector<Histogram> histograms = computeHistograms(image);
    CHECK(histograms.size() == 3);
    for (const Histogram& histogram : histograms) {
        uint64_t total = 0;
        for (uint64_t count : histogram) {
            total += count;
        }
        CHECK(total == 2000);
    }
    CHECK(histogramDistance(histograms[0], histograms[0]) == 0);
    CHECK(histogramDistance(histograms[0], histograms[1]) > 0);
    CHECK(histogramsToCsv(histograms).find("vrednost,plava,zelena,crvena") == 0);
}

// zamena izjednacava parove a matching ne
TEST(pairImbalanceDropsAfterReplacement) {
    RasterImage cover = test::makeUnbalancedImage(128, 128);
    double before = pairImbalance(computeHistograms(cover)[0]);
    RasterImage replaced = embedWithFill(cover, 1.0, "", EmbedMethod::Replace);
    double afterReplace = pairImbalance(computeHistograms(replaced)[0]);
    CHECK(before > 0.3);
    CHECK(afterReplace < 0.2);
}
