#include "analysis/ChiSquare.h"

#include <cmath>

#include "common/Error.h"

namespace veo {

namespace {

const double kMinExpectedCount = 5.0;
const double kProbabilityLimit = 0.5;
const int kMaxIterations = 1000;
const double kPrecision = 1e-14;
const double kTinyValue = 1e-300;

// razvoj u red za male vrednosti
double lowerGammaSeries(double shape, double value) {
    double term = 1.0 / shape;
    double sum = term;
    double denominator = shape;
    for (int i = 0; i < kMaxIterations; i++) {
        denominator += 1.0;
        term *= value / denominator;
        sum += term;
        if (std::fabs(term) < std::fabs(sum) * kPrecision) {
            break;
        }
    }
    return sum * std::exp(-value + shape * std::log(value) - std::lgamma(shape));
}

// verizni razlomak za velike vrednosti
double upperGammaFraction(double shape, double value) {
    double b = value + 1.0 - shape;
    double c = 1.0 / kTinyValue;
    double d = 1.0 / b;
    double result = d;
    for (int i = 1; i <= kMaxIterations; i++) {
        double a = -i * (i - shape);
        b += 2.0;
        d = a * d + b;
        if (std::fabs(d) < kTinyValue) {
            d = kTinyValue;
        }
        c = b + a / c;
        if (std::fabs(c) < kTinyValue) {
            c = kTinyValue;
        }
        d = 1.0 / d;
        double factor = d * c;
        result *= factor;
        if (std::fabs(factor - 1.0) < kPrecision) {
            break;
        }
    }
    return result * std::exp(-value + shape * std::log(value) - std::lgamma(shape));
}

}

double upperIncompleteGamma(double shape, double value) {
    if (shape <= 0.0 || value < 0.0) {
        throw StegoError("neispravni argumenti gama funkcije");
    }
    if (value == 0.0) {
        return 1.0;
    }
    if (value < shape + 1.0) {
        return 1.0 - lowerGammaSeries(shape, value);
    }
    return upperGammaFraction(shape, value);
}

ChiSquareResult chiSquareFromHistogram(const std::array<uint64_t, 256>& histogram) {
    ChiSquareResult result;
    int usedPairs = 0;
    for (int pair = 0; pair < 128; pair++) {
        double evenCount = static_cast<double>(histogram[2 * pair]);
        double oddCount = static_cast<double>(histogram[2 * pair + 1]);
        // ocekivana vrednost je sredina para
        double expected = (evenCount + oddCount) / 2.0;
        if (expected < kMinExpectedCount) {
            continue;
        }
        double difference = evenCount - expected;
        result.statistic += difference * difference / expected;
        usedPairs++;
    }
    if (usedPairs < 2) {
        return result;
    }
    result.degreesOfFreedom = usedPairs - 1;
    result.probability = upperIncompleteGamma(result.degreesOfFreedom / 2.0, result.statistic / 2.0);
    return result;
}

ChiSquareScan chiSquareScan(const RasterImage& image, int steps) {
    if (steps < 1) {
        throw StegoError("broj koraka mora biti pozitivan");
    }
    ChiSquareScan scan;
    std::array<uint64_t, 256> histogram{};
    size_t sampleCount = image.sampleCount();
    size_t processed = 0;

    for (int step = 1; step <= steps; step++) {
        // histogram se dopunjava novim uzorcima
        size_t boundary = sampleCount * static_cast<size_t>(step) / static_cast<size_t>(steps);
        while (processed < boundary) {
            histogram[image.samples[processed]]++;
            processed++;
        }
        ChiSquareResult result = chiSquareFromHistogram(histogram);
        scan.probabilities.push_back(result.probability);
        if (step == steps) {
            scan.wholeImage = result;
        }
    }

    // popunjenost je najduzi sumnjiv pocetni deo
    int suspiciousSteps = 0;
    for (int step = 0; step < steps; step++) {
        if (scan.probabilities[step] >= kProbabilityLimit) {
            suspiciousSteps = step + 1;
        }
    }
    scan.estimatedFill = static_cast<double>(suspiciousSteps) / steps;
    return scan;
}

}
