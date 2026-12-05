#include "analysis/Histogram.h"

#include <sstream>

namespace veo {

std::vector<Histogram> computeHistograms(const RasterImage& image) {
    std::vector<Histogram> histograms(image.channels);
    for (Histogram& histogram : histograms) {
        histogram.fill(0);
    }
    for (size_t index = 0; index < image.samples.size(); index++) {
        histograms[index % image.channels][image.samples[index]]++;
    }
    return histograms;
}

uint64_t histogramDistance(const Histogram& first, const Histogram& second) {
    uint64_t distance = 0;
    for (int value = 0; value < 256; value++) {
        if (first[value] > second[value]) {
            distance += first[value] - second[value];
        } else {
            distance += second[value] - first[value];
        }
    }
    return distance;
}

double pairImbalance(const Histogram& histogram) {
    double total = 0.0;
    int usedPairs = 0;
    for (int pair = 0; pair < 128; pair++) {
        double evenCount = static_cast<double>(histogram[2 * pair]);
        double oddCount = static_cast<double>(histogram[2 * pair + 1]);
        if (evenCount + oddCount == 0.0) {
            continue;
        }
        double difference = evenCount > oddCount ? evenCount - oddCount : oddCount - evenCount;
        total += difference / (evenCount + oddCount);
        usedPairs++;
    }
    return usedPairs == 0 ? 0.0 : total / usedPairs;
}

std::string histogramsToCsv(const std::vector<Histogram>& histograms) {
    std::ostringstream csv;
    // kanali su u redosledu iz fajla
    csv << "vrednost,plava,zelena,crvena\n";
    for (int value = 0; value < 256; value++) {
        csv << value;
        for (const Histogram& histogram : histograms) {
            csv << "," << histogram[value];
        }
        csv << "\n";
    }
    return csv.str();
}

}
