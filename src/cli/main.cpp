#include <exception>
#include <iostream>

#include "cli/Arguments.h"
#include "cli/Commands.h"
#include "common/Error.h"

namespace {

void printUsage(std::ostream& out) {
    out << "veo 1.0.0, sakrivanje datoteka u BMP slikama i otkrivanje skrivenog sadrzaja\n"
        << "\n"
        << "Upotreba: veo <komanda> [argumenti]\n"
        << "\n"
        << "Sakrivanje\n"
        << "  embed <nosilac.bmp> <datoteka> <izlaz.bmp>\n"
        << "    sakriva datoteku u sliku\n"
        << "    --bits N, broj bitova po uzorku od 1 do 4\n"
        << "    --method replace, LSB zamena koja je podrazumevana\n"
        << "    --method match, LSB matching sa promenom za 1\n"
        << "    --password LOZINKA, raspored uzoraka izveden iz lozinke\n"
        << "  extract <stego.bmp>\n"
        << "    izdvaja skrivenu datoteku\n"
        << "    --password LOZINKA, ista lozinka kao pri sakrivanju\n"
        << "    --out-dir FOLDER, gde se cuva izdvojena datoteka\n"
        << "  capacity <slika.bmp>\n"
        << "    koliko podataka staje u sliku\n"
        << "\n"
        << "Forenzicka analiza\n"
        << "  info <slika.bmp>\n"
        << "    polja BMP zaglavlja i SHA-256 fajla\n"
        << "  analyze <slika.bmp>\n"
        << "    trazenje potpisa, hi-kvadrat napad i RS analiza\n"
        << "    --csv FAJL, cuva krivu verovatnoce\n"
        << "  bitplane <slika.bmp> <izlaz.bmp>\n"
        << "    izdvaja bitsku ravan u novu sliku\n"
        << "    --bit N, redni broj bita gde je 0 najnizi\n"
        << "    --channel r|g|b|all, kanal koji se posmatra\n"
        << "  histogram <slika.bmp> <izlaz.csv>\n"
        << "    histogram po kanalima\n"
        << "  compare <original.bmp> <stego.bmp>\n"
        << "    MSE, PSNR i razlika histograma\n";
}

}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printUsage(std::cerr);
        return 2;
    }
    try {
        veo::Arguments arguments = veo::parseArguments(argc, argv);
        const std::string& command = arguments.command;
        if (command == "help" || command == "--help" || command == "-h") {
            printUsage(std::cout);
        } else if (command == "info") {
            veo::runInfo(arguments);
        } else if (command == "capacity") {
            veo::runCapacity(arguments);
        } else if (command == "embed") {
            veo::runEmbed(arguments);
        } else if (command == "extract") {
            veo::runExtract(arguments);
        } else if (command == "analyze") {
            veo::runAnalyze(arguments);
        } else if (command == "bitplane") {
            veo::runBitPlane(arguments);
        } else if (command == "histogram") {
            veo::runHistogram(arguments);
        } else if (command == "compare") {
            veo::runCompare(arguments);
        } else {
            std::cerr << "Nepoznata komanda " << command << "\n\n";
            printUsage(std::cerr);
            return 2;
        }
    } catch (const veo::StegoError& error) {
        std::cerr << "Greska: " << error.what() << "\n";
        return 1;
    } catch (const std::exception& error) {
        std::cerr << "Neocekivana greska: " << error.what() << "\n";
        return 1;
    }
    return 0;
}
