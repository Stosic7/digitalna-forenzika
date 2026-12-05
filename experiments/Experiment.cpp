#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include "analysis/ChiSquare.h"
#include "analysis/Metrics.h"
#include "analysis/RsAnalysis.h"
#include "bmp/BmpImage.h"
#include "common/Error.h"
#include "crypto/RandomGenerator.h"
#include "stego/Embedder.h"

using namespace veo;

namespace {

const int kScanSteps = 100;
const std::string kSecretName = "p.bin";
const std::string kPassword = "eksperiment";

// slucajan sadrzaj zadate duzine
ByteArray makeSecret(size_t length, const std::string& imageName) {
    ByteArray key(imageName.begin(), imageName.end());
    RandomGenerator generator(key, 5);
    ByteArray secret(length);
    for (uint8_t& value : secret) {
        value = generator.nextByte();
    }
    return secret;
}

void writeRow(std::ofstream& csv, const std::string& imageName, const std::string& method, const std::string& order,
    int bitsPerSample, double fill, const RasterImage& cover, const RasterImage& stego) {
    ChiSquareScan scan = chiSquareScan(stego, kScanSteps);
    RsResult rs = rsAnalysis(stego);
    ImageDifference difference = compareImages(cover, stego);
    csv << imageName << "," << method << "," << order << "," << bitsPerSample << "," << fill << ","
        << scan.wholeImage.probability << "," << scan.estimatedFill << "," << rs.averageFill << ","
        << difference.meanSquaredError << "," << (difference.identical ? 0.0 : difference.peakSignalToNoise) << "\n";
}

void runImage(std::ofstream& csv, const std::string& path) {
    std::string imageName = std::filesystem::path(path).stem().string();
    RasterImage cover = loadBmp(path).toRaster();
    writeRow(csv, imageName, "cista", "nema", 0, 0.0, cover, cover);

    const double fills[] = {0.05, 0.10, 0.25, 0.50, 0.75, 1.00};
    const EmbedMethod methods[] = {EmbedMethod::Replace, EmbedMethod::Match};
    const std::string passwords[] = {"", kPassword};

    // sve kombinacije sa jednim bitom
    for (EmbedMethod method : methods) {
        for (const std::string& password : passwords) {
            for (double fill : fills) {
                StegoOptions options;
                options.method = method;
                options.password = password;
                size_t dataSize = static_cast<size_t>(maxFileSize(cover, 1, kSecretName.size()) * fill);
                RasterImage stego = cover;
                embedFile(stego, kSecretName, makeSecret(dataSize, imageName), options);
                writeRow(csv, imageName, method == EmbedMethod::Replace ? "zamena" : "matching",
                    password.empty() ? "sekvencijalan" : "lozinka", 1, fill, cover, stego);
            }
        }
    }

    // puna zamena sa vise bitova
    for (int bitsPerSample = 2; bitsPerSample <= kMaxBitsPerSample; bitsPerSample++) {
        StegoOptions options;
        options.bitsPerSample = bitsPerSample;
        size_t dataSize = maxFileSize(cover, bitsPerSample, kSecretName.size());
        RasterImage stego = cover;
        embedFile(stego, kSecretName, makeSecret(dataSize, imageName), options);
        writeRow(csv, imageName, "zamena", "sekvencijalan", bitsPerSample, 1.0, cover, stego);
    }
}

}

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Upotreba: veo_experiment <folder sa BMP slikama> <izlaz.csv>\n";
        return 2;
    }
    try {
        std::vector<std::string> paths;
        for (const auto& entry : std::filesystem::directory_iterator(argv[1])) {
            if (entry.path().extension() == ".bmp") {
                paths.push_back(entry.path().string());
            }
        }
        std::sort(paths.begin(), paths.end());
        if (paths.empty()) {
            throw StegoError("u folderu nema BMP slika");
        }

        std::ofstream csv(argv[2]);
        if (!csv) {
            throw StegoError("ne mogu da napravim izlazni fajl");
        }
        csv << std::setprecision(6);
        csv << "slika,tehnika,raspored,bita,popunjenost,hi2_verovatnoca,hi2_procena,rs_procena,mse,psnr\n";
        for (const std::string& path : paths) {
            std::cout << "obrada " << path << "\n";
            runImage(csv, path);
        }
        std::cout << "Rezultati su u " << argv[2] << "\n";
    } catch (const std::exception& error) {
        std::cerr << "Greska: " << error.what() << "\n";
        return 1;
    }
    return 0;
}
