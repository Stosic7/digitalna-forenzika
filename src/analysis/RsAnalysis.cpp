#include "analysis/RsAnalysis.h"

#include <cmath>
#include <cstdlib>

#include "common/Error.h"

namespace veo {

namespace {

const int kGroupSize = 4;
const int kMask[kGroupSize] = {0, 1, 1, 0};
const double kSmallValue = 1e-12;
const double kDegenerateRatio = 0.02;

// mera glatkoce grupe piksela
int smoothness(const int* group) {
    int total = 0;
    for (int i = 0; i < kGroupSize - 1; i++) {
        total += std::abs(group[i + 1] - group[i]);
    }
    return total;
}

// zamena unutar para 0 1
int flipPositive(int value) {
    return value ^ 1;
}

// zamena unutar para 1 2
int flipNegative(int value) {
    return ((value + 1) ^ 1) - 1;
}

RsGroupCounts countGroups(const RasterImage& image, int channel, bool flipAllLsb) {
    long long regularPositive = 0;
    long long singularPositive = 0;
    long long regularNegative = 0;
    long long singularNegative = 0;
    long long groupCount = 0;

    for (int row = 0; row < image.height; row++) {
        for (int column = 0; column + kGroupSize <= image.width; column += kGroupSize) {
            int group[kGroupSize];
            int positiveGroup[kGroupSize];
            int negativeGroup[kGroupSize];
            for (int i = 0; i < kGroupSize; i++) {
                size_t index = (static_cast<size_t>(row) * image.width + column + i) * image.channels + channel;
                int value = image.samples[index];
                if (flipAllLsb) {
                    value = flipPositive(value);
                }
                group[i] = value;
                positiveGroup[i] = kMask[i] ? flipPositive(value) : value;
                negativeGroup[i] = kMask[i] ? flipNegative(value) : value;
            }

            int before = smoothness(group);
            int afterPositive = smoothness(positiveGroup);
            int afterNegative = smoothness(negativeGroup);
            if (afterPositive > before) {
                regularPositive++;
            } else if (afterPositive < before) {
                singularPositive++;
            }
            if (afterNegative > before) {
                regularNegative++;
            } else if (afterNegative < before) {
                singularNegative++;
            }
            groupCount++;
        }
    }

    RsGroupCounts counts;
    if (groupCount == 0) {
        return counts;
    }
    counts.regularPositive = static_cast<double>(regularPositive) / groupCount;
    counts.singularPositive = static_cast<double>(singularPositive) / groupCount;
    counts.regularNegative = static_cast<double>(regularNegative) / groupCount;
    counts.singularNegative = static_cast<double>(singularNegative) / groupCount;
    return counts;
}

// resava kvadratnu jednacinu RS metode
double estimateFill(const RsGroupCounts& original, const RsGroupCounts& flipped) {
    double d0 = original.regularPositive - original.singularPositive;
    double d1 = flipped.regularPositive - flipped.singularPositive;
    double dMinus0 = original.regularNegative - original.singularNegative;
    double dMinus1 = flipped.regularNegative - flipped.singularNegative;

    // potpuno slucajna LSB ravan izjednacava grupe
    double positiveGap = std::fabs(d0) + std::fabs(d1);
    double negativeGap = std::fabs(dMinus0) + std::fabs(dMinus1);
    if (negativeGap > kSmallValue && positiveGap < kDegenerateRatio * negativeGap) {
        return 1.0;
    }

    double a = 2.0 * (d1 + d0);
    double b = dMinus0 - dMinus1 - d1 - 3.0 * d0;
    double c = d0 - dMinus0;

    double root = 0.0;
    if (std::fabs(a) < kSmallValue) {
        if (std::fabs(b) < kSmallValue) {
            return 0.0;
        }
        root = -c / b;
    } else {
        double discriminant = b * b - 4.0 * a * c;
        if (discriminant < 0.0) {
            root = -b / (2.0 * a);
        } else {
            double firstRoot = (-b + std::sqrt(discriminant)) / (2.0 * a);
            double secondRoot = (-b - std::sqrt(discriminant)) / (2.0 * a);
            // uzima se koren manji po modulu
            root = std::fabs(firstRoot) < std::fabs(secondRoot) ? firstRoot : secondRoot;
        }
    }
    if (std::fabs(root - 0.5) < kSmallValue) {
        return 1.0;
    }
    // procena se svodi na dozvoljen opseg
    double fill = root / (root - 0.5);
    if (fill < 0.0) {
        return 0.0;
    }
    if (fill > 1.0) {
        return 1.0;
    }
    return fill;
}

}

RsResult rsAnalysis(const RasterImage& image) {
    if (image.width < kGroupSize || image.height < 1) {
        throw StegoError("slika je premala za RS analizu");
    }
    RsResult result;
    double sum = 0.0;
    for (int channel = 0; channel < image.channels; channel++) {
        RsChannelResult channelResult;
        channelResult.original = countGroups(image, channel, false);
        channelResult.flipped = countGroups(image, channel, true);
        channelResult.estimatedFill = estimateFill(channelResult.original, channelResult.flipped);
        sum += channelResult.estimatedFill;
        result.channels.push_back(channelResult);
    }
    result.averageFill = sum / image.channels;
    return result;
}

}
