#include "cli/Commands.h"

#include <iomanip>
#include <iostream>
#include <sstream>

#include "analysis/BitPlane.h"
#include "analysis/ChiSquare.h"
#include "analysis/Histogram.h"
#include "analysis/Metrics.h"
#include "analysis/RsAnalysis.h"
#include "bmp/BmpImage.h"
#include "common/ByteUtils.h"
#include "common/Error.h"
#include "crypto/Sha256.h"
#include "stego/Embedder.h"
#include "stego/Payload.h"

namespace veo {

namespace {

const double kRsWeakLimit = 0.05;
const double kRsStrongLimit = 0.15;
const double kChiSquareLimit = 0.03;
const int kDefaultScanSteps = 100;
const char* kChannelNames[3] = {"plavi", "zeleni", "crveni"};

void requirePositional(const Arguments& arguments, size_t count, const std::string& usage) {
    if (arguments.positional.size() != count) {
        throw StegoError("pogresan broj argumenata, upotreba je veo " + usage);
    }
}

std::string formatNumber(double value, int decimals) {
    std::ostringstream text;
    text << std::fixed << std::setprecision(decimals) << value;
    return text.str();
}

std::string formatPercent(double ratio) {
    return formatNumber(ratio * 100.0, 2) + " %";
}

std::string fileDigest(const ByteArray& fileBytes) {
    Digest digest = sha256(fileBytes);
    return toHex(digest.data(), digest.size());
}

std::string headerName(uint32_t infoHeaderSize) {
    if (infoHeaderSize == 40) {
        return "BITMAPINFOHEADER";
    }
    if (infoHeaderSize == 108) {
        return "BITMAPV4HEADER";
    }
    if (infoHeaderSize == 124) {
        return "BITMAPV5HEADER";
    }
    return "prosireno zaglavlje";
}

EmbedMethod parseMethod(const std::string& name) {
    if (name == "replace" || name == "zamena") {
        return EmbedMethod::Replace;
    }
    if (name == "match" || name == "matching") {
        return EmbedMethod::Match;
    }
    throw StegoError("nepoznata tehnika, dozvoljene su replace i match");
}

int parseChannel(const std::string& name) {
    if (name == "all" || name == "svi") {
        return kAllChannels;
    }
    if (name == "b") {
        return 0;
    }
    if (name == "g") {
        return 1;
    }
    if (name == "r") {
        return 2;
    }
    throw StegoError("nepoznat kanal, dozvoljeni su r g b i all");
}

void printDifference(const ImageDifference& difference) {
    if (difference.identical) {
        std::cout << "Slike su identicne, MSE je 0\n";
        return;
    }
    std::cout << "MSE: " << formatNumber(difference.meanSquaredError, 4) << "\n";
    std::cout << "PSNR: " << formatNumber(difference.peakSignalToNoise, 2) << " dB\n";
    std::cout << "Izmenjenih uzoraka: " << difference.changedSamples << "\n";
    std::cout << "Najveca promena jednog uzorka: " << difference.largestChange << "\n";
}

}

void runInfo(const Arguments& arguments) {
    requirePositional(arguments, 1, "info <slika.bmp>");
    ByteArray fileBytes = readFile(arguments.positional[0]);
    BmpImage image = parseBmp(fileBytes);

    std::cout << "Datoteka: " << arguments.positional[0] << "\n";
    std::cout << "SHA-256: " << fileDigest(fileBytes) << "\n";
    std::cout << "Velicina fajla: " << fileBytes.size() << " bajtova, u zaglavlju pise " << image.declaredFileSize << "\n";
    std::cout << "Zaglavlje slike: " << image.infoHeaderSize << " bajtova, " << headerName(image.infoHeaderSize) << "\n";
    std::cout << "Dimenzije: " << image.width << " x " << image.height << " piksela, 24 bita po pikselu\n";
    std::cout << "Redosled redova: " << (image.topDown ? "odozgo nanize" : "odozdo navise") << "\n";
    std::cout << "Ofset do piksela: " << image.pixelOffset << "\n";
    std::cout << "Duzina reda: " << image.rowStride() << " bajtova, od toga poravnanje " << image.paddingPerRow() << "\n";
    std::cout << "Broj uzoraka: " << static_cast<size_t>(image.width) * image.height * 3 << "\n";
    std::cout << "Bajtova iza piksela: " << image.trailingBytes.size() << "\n";
    if (image.declaredFileSize != fileBytes.size()) {
        std::cout << "Napomena: velicina iz zaglavlja se ne slaze sa stvarnom velicinom fajla\n";
    }
    if (!image.trailingBytes.empty()) {
        std::cout << "Napomena: iza piksela postoje dodatni bajtovi koje prikaz slike ne koristi\n";
    }
}

void runCapacity(const Arguments& arguments) {
    requirePositional(arguments, 1, "capacity <slika.bmp>");
    ByteArray fileBytes = readFile(arguments.positional[0]);
    RasterImage raster = parseBmp(fileBytes).toRaster();

    std::cout << "Slika: " << raster.width << " x " << raster.height << ", uzoraka " << raster.sampleCount() << "\n";
    std::cout << "Zaglavlje skrivenog sadrzaja zauzima " << kPayloadHeaderSize << " bajtova plus duzina imena\n\n";
    std::cout << "bita po uzorku | najveca datoteka (B) | udeo u velicini slike | ocekivani PSNR\n";
    for (int bitsPerSample = 1; bitsPerSample <= kMaxBitsPerSample; bitsPerSample++) {
        size_t capacity = maxFileSize(raster, bitsPerSample, 0);
        double share = static_cast<double>(capacity) / fileBytes.size();
        std::cout << std::setw(14) << bitsPerSample << " | " << std::setw(20) << capacity << " | " << std::setw(21)
            << formatPercent(share) << " | " << formatNumber(expectedPsnr(bitsPerSample), 2) << " dB\n";
    }
    std::cout << "\nLSB matching koristi jedan bit po uzorku pa ima kapacitet iz prvog reda\n";
}

void runEmbed(const Arguments& arguments) {
    requirePositional(arguments, 3, "embed <nosilac.bmp> <datoteka> <izlaz.bmp> [--bits N] [--method replace|match] [--password LOZINKA]");
    const std::string& coverPath = arguments.positional[0];
    const std::string& secretPath = arguments.positional[1];
    const std::string& outputPath = arguments.positional[2];
    if (coverPath == outputPath) {
        throw StegoError("izlazna slika ne sme da prepise original");
    }

    StegoOptions options;
    options.bitsPerSample = arguments.getNumber("bits", 1);
    options.method = parseMethod(arguments.getOption("method", "replace"));
    options.password = arguments.getOption("password", "");

    BmpImage image = loadBmp(coverPath);
    RasterImage original = image.toRaster();
    RasterImage modified = original;
    ByteArray secret = readFile(secretPath);

    EmbedReport report = embedFile(modified, secretPath, secret, options);
    image.fromRaster(modified);
    saveBmp(outputPath, image);

    std::cout << "Sakrivena datoteka: " << baseName(secretPath) << ", " << secret.size() << " bajtova\n";
    std::cout << "Tehnika: " << (options.method == EmbedMethod::Replace ? "LSB zamena" : "LSB matching") << ", bita po uzorku "
        << options.bitsPerSample << "\n";
    std::cout << "Raspored: " << (options.password.empty() ? "sekvencijalan, bez lozinke" : "izveden iz lozinke") << "\n";
    std::cout << "Zauzeto: " << report.payloadBytes << " od " << report.capacityBytes << " bajtova, popunjenost "
        << formatPercent(report.fillRatio) << "\n";
    std::cout << "Iskorisceno uzoraka: " << report.usedSamples << "\n";
    printDifference(compareImages(original, modified));
    std::cout << "Stego slika: " << outputPath << "\n";

    if (options.password.empty()) {
        std::cout << "Upozorenje: bez lozinke se sadrzaj lako otkriva i cita\n";
    }
    if (options.bitsPerSample >= 3) {
        std::cout << "Upozorenje: sa 3 ili 4 bita izmene mogu biti vidljive\n";
    }
}

void runExtract(const Arguments& arguments) {
    requirePositional(arguments, 1, "extract <stego.bmp> [--password LOZINKA] [--bits N] [--out-dir FOLDER] [--out FAJL] [--force]");
    StegoOptions options;
    options.bitsPerSample = arguments.getNumber("bits", 0);
    options.password = arguments.getOption("password", "");

    RasterImage raster = loadBmp(arguments.positional[0]).toRaster();
    ExtractedFile extracted = extractFile(raster, options);

    std::string outputPath = arguments.getOption("out", "");
    if (outputPath.empty()) {
        std::string folder = arguments.getOption("out-dir", ".");
        outputPath = folder + "/" + extracted.fileName;
    }
    if (fileExists(outputPath) && !arguments.hasOption("force")) {
        throw StegoError("fajl " + outputPath + " vec postoji, dodaj --force ili izaberi drugo ime");
    }
    writeFile(outputPath, extracted.data);

    std::cout << "Pronadjen sadrzaj: " << extracted.fileName << ", " << extracted.data.size() << " bajtova\n";
    std::cout << "Bita po uzorku: " << extracted.bitsPerSample << "\n";
    std::cout << "Kontrolna suma CRC32 se slaze\n";
    std::cout << "Sacuvano u: " << outputPath << "\n";
}

void runAnalyze(const Arguments& arguments) {
    requirePositional(arguments, 1, "analyze <slika.bmp> [--steps N] [--csv FAJL]");
    int steps = arguments.getNumber("steps", kDefaultScanSteps);
    ByteArray fileBytes = readFile(arguments.positional[0]);
    BmpImage image = parseBmp(fileBytes);
    RasterImage raster = image.toRaster();

    std::cout << "Datoteka: " << arguments.positional[0] << "\n";
    std::cout << "SHA-256: " << fileDigest(fileBytes) << "\n";
    std::cout << "Dimenzije: " << raster.width << " x " << raster.height << ", uzoraka " << raster.sampleCount() << "\n";
    std::cout << "Bajtova iza piksela: " << image.trailingBytes.size() << "\n\n";

    // prvi korak trazi poznati potpis
    int signatureBits = findPlainSignature(raster);
    std::cout << "[1] Potpis alata u najnizim bitovima\n";
    if (signatureBits > 0) {
        std::cout << "    pronadjen potpis VEOS, bita po uzorku " << signatureBits << "\n";
    } else {
        std::cout << "    nije pronadjen\n";
    }

    // drugi korak je hi kvadrat napad
    ChiSquareScan scan = chiSquareScan(raster, steps);
    std::cout << "\n[2] Hi-kvadrat napad nad parovima vrednosti\n";
    std::cout << "    cela slika: statistika " << formatNumber(scan.wholeImage.statistic, 2) << ", stepeni slobode "
        << scan.wholeImage.degreesOfFreedom << ", verovatnoca " << formatNumber(scan.wholeImage.probability, 4) << "\n";
    std::cout << "    verovatnoca po delu slike od pocetka:\n";
    for (int tenth = 1; tenth <= 10; tenth++) {
        int index = steps * tenth / 10 - 1;
        if (index < 0) {
            index = 0;
        }
        std::cout << "      " << std::setw(3) << tenth * 10 << " % " << formatNumber(scan.probabilities[index], 4) << "\n";
    }
    std::cout << "    procenjena popunjenost od pocetka slike: " << formatPercent(scan.estimatedFill) << "\n";

    // treci korak je RS analiza
    RsResult rs = rsAnalysis(raster);
    std::cout << "\n[3] RS analiza\n";
    for (size_t channel = 0; channel < rs.channels.size(); channel++) {
        const RsChannelResult& result = rs.channels[channel];
        std::cout << "    " << kChannelNames[channel] << " kanal: Rm " << formatNumber(result.original.regularPositive, 4) << ", Sm "
            << formatNumber(result.original.singularPositive, 4) << ", R-m " << formatNumber(result.original.regularNegative, 4)
            << ", S-m " << formatNumber(result.original.singularNegative, 4) << ", procena "
            << formatPercent(result.estimatedFill) << "\n";
    }
    std::cout << "    srednja procena duzine poruke: " << formatPercent(rs.averageFill) << " kapaciteta\n";

    std::cout << "\nZakljucak\n";
    bool suspicious = false;
    if (signatureBits > 0) {
        std::cout << "    slika sadrzi sadrzaj sakriven alatom veo bez lozinke\n";
        suspicious = true;
    }
    if (scan.estimatedFill >= kChiSquareLimit) {
        std::cout << "    hi-kvadrat ukazuje na sekvencijalnu LSB zamenu u pocetnih " << formatPercent(scan.estimatedFill) << " slike\n";
        suspicious = true;
    }
    if (rs.averageFill > kRsWeakLimit) {
        std::string strength = rs.averageFill > kRsStrongLimit ? "ukazuje na LSB zamenu" : "daje slab pokazatelj LSB zamene";
        std::cout << "    RS analiza " << strength << ", procena duzine poruke je " << formatPercent(rs.averageFill) << " kapaciteta\n";
        suspicious = true;
    }
    if (suspicious && signatureBits == 0) {
        std::cout << "    statisticki pokazatelj nije dokaz, potvrda je tek izdvojen sadrzaj\n";
        std::cout << "    slike sa mnogo sitnih detalja umeju da daju laznu uzbunu\n";
    }
    if (!suspicious) {
        std::cout << "    nema pokazatelja LSB zamene\n";
        std::cout << "    LSB matching i veoma kratke poruke ove metode ne otkrivaju\n";
    }

    if (arguments.hasOption("csv")) {
        std::ostringstream csv;
        csv << "deo_slike,verovatnoca\n";
        for (int step = 0; step < steps; step++) {
            csv << formatNumber(static_cast<double>(step + 1) / steps, 4) << "," << formatNumber(scan.probabilities[step], 6) << "\n";
        }
        std::string text = csv.str();
        writeFile(arguments.getOption("csv", ""), ByteArray(text.begin(), text.end()));
        std::cout << "\nKriva verovatnoce sacuvana u " << arguments.getOption("csv", "") << "\n";
    }
}

void runBitPlane(const Arguments& arguments) {
    requirePositional(arguments, 2, "bitplane <slika.bmp> <izlaz.bmp> [--bit 0..7] [--channel r|g|b|all]");
    int bitIndex = arguments.getNumber("bit", 0);
    int channel = parseChannel(arguments.getOption("channel", "all"));

    RasterImage raster = loadBmp(arguments.positional[0]).toRaster();
    RasterImage plane = extractBitPlane(raster, bitIndex, channel);

    // izlaz je uvek nova cista slika
    BmpImage output = createBmp(raster.width, raster.height);
    output.fromRaster(plane);
    saveBmp(arguments.positional[1], output);
    std::cout << "Bitska ravan " << bitIndex << " sacuvana u " << arguments.positional[1] << "\n";
}

void runHistogram(const Arguments& arguments) {
    requirePositional(arguments, 2, "histogram <slika.bmp> <izlaz.csv>");
    RasterImage raster = loadBmp(arguments.positional[0]).toRaster();
    std::vector<Histogram> histograms = computeHistograms(raster);
    std::string csv = histogramsToCsv(histograms);
    writeFile(arguments.positional[1], ByteArray(csv.begin(), csv.end()));

    for (size_t channel = 0; channel < histograms.size(); channel++) {
        std::cout << kChannelNames[channel] << " kanal: neravnoteza parova " << formatNumber(pairImbalance(histograms[channel]), 4) << "\n";
    }
    std::cout << "Histogram sacuvan u " << arguments.positional[1] << "\n";
}

void runCompare(const Arguments& arguments) {
    requirePositional(arguments, 2, "compare <original.bmp> <stego.bmp>");
    RasterImage original = loadBmp(arguments.positional[0]).toRaster();
    RasterImage modified = loadBmp(arguments.positional[1]).toRaster();
    ImageDifference difference = compareImages(original, modified);

    printDifference(difference);
    if (!difference.identical) {
        std::cout << "Izmenjenih najnizih bitova: " << difference.changedLowestBits << "\n";
        double firstShare = static_cast<double>(difference.firstChangedIndex) / original.sampleCount();
        double lastShare = static_cast<double>(difference.lastChangedIndex + 1) / original.sampleCount();
        std::cout << "Izmene se prostiru od " << formatPercent(firstShare) << " do " << formatPercent(lastShare) << " slike\n";
    }

    std::vector<Histogram> originalHistograms = computeHistograms(original);
    std::vector<Histogram> modifiedHistograms = computeHistograms(modified);
    std::cout << "\nkanal | razlika histograma | neravnoteza parova pre | posle\n";
    for (size_t channel = 0; channel < originalHistograms.size(); channel++) {
        std::cout << std::setw(6) << kChannelNames[channel] << " | " << std::setw(18)
            << histogramDistance(originalHistograms[channel], modifiedHistograms[channel]) << " | " << std::setw(22)
            << formatNumber(pairImbalance(originalHistograms[channel]), 4) << " | "
            << formatNumber(pairImbalance(modifiedHistograms[channel]), 4) << "\n";
    }
}

}
