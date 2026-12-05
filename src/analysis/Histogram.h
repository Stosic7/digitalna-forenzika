#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "common/RasterImage.h"

namespace veo {

using Histogram = std::array<uint64_t, 256>;

// po jedan histogram za svaki kanal
std::vector<Histogram> computeHistograms(const RasterImage& image);

// zbir apsolutnih razlika dva histograma
uint64_t histogramDistance(const Histogram& first, const Histogram& second);

// prosecna relativna razlika unutar parova
double pairImbalance(const Histogram& histogram);

std::string histogramsToCsv(const std::vector<Histogram>& histograms);

}
