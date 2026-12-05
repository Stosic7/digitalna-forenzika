#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "common/RasterImage.h"

namespace veo {

struct ChiSquareResult {
    double statistic = 0.0;
    int degreesOfFreedom = 0;
    double probability = 0.0;
};

// rezultat napada nad rastucim delom slike
struct ChiSquareScan {
    std::vector<double> probabilities;
    ChiSquareResult wholeImage;
    double estimatedFill = 0.0;
};

// gornja regularizovana nepotpuna gama funkcija
double upperIncompleteGamma(double shape, double value);

// test nad parovima vrednosti histograma
ChiSquareResult chiSquareFromHistogram(const std::array<uint64_t, 256>& histogram);

ChiSquareScan chiSquareScan(const RasterImage& image, int steps);

}
