# veo

Sakrivanje datoteka u BMP slikama i forenzička detekcija skrivenog sadržaja.

Projekat iz predmeta Digitalna forenzika, Elektronski fakultet u Nišu.
Autor: Luka Stošić, broj indeksa 2374.

## O projektu

Alat pokriva obe strane problema. Prva strana je steganografija: proizvoljna datoteka se sakriva u nekompresovanoj 24-bitnoj BMP slici. Druga strana je steganaliza: za datu sliku se ispituje da li nosi skriveni sadržaj i koliko ga ima.

Ceo alat je napisan u jeziku C++17 i ne koristi nijednu eksternu biblioteku. Parser i pisač BMP formata, CRC32, SHA-256, HMAC, PBKDF2, generator pseudoslučajnih brojeva, oba algoritma ugrađivanja i sve metode steganalize implementirani su u ovom repozitorijumu. Python se koristi samo za crtanje grafikona iz rezultata eksperimenta.

Sakrivanje:

- LSB zamena sa 1 do 4 bita po uzorku
- LSB matching, gde se uzorak menja za plus ili minus 1
- raspored uzoraka izveden iz lozinke ili sekvencijalan kada lozinke nema
- zaglavlje koje čuva ime i dužinu datoteke i CRC32 kontrolnu sumu

Forenzička analiza:

- pregled polja BMP zaglavlja i SHA-256 otisak datoteke
- traženje potpisa alata u najnižim bitovima
- hi-kvadrat napad nad parovima vrednosti sa procenom popunjenosti
- RS analiza sa procenom dužine skrivene poruke
- vizuelni napad izdvajanjem bitske ravni
- poređenje histograma, MSE i PSNR

## Izgradnja

Potrebni su CMake 3.16 ili noviji i prevodilac sa podrškom za C++17.

```bash
cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release
cmake --build build/release -j 8
./build/release/veo_tests
```

Skripta `scripts/provera.sh` gradi i varijantu sa ASan i UBSan alatima i pokreće testove u obe.

## Upotreba

Primeri koriste slike iz foldera `samples`.

Koliko staje u sliku:

```bash
./build/release/veo capacity samples/papagaji.bmp
```

Sakrivanje bez lozinke i sa lozinkom:

```bash
./build/release/veo embed samples/papagaji.bmp samples/skica.jpg izlaz/stego.bmp
./build/release/veo embed samples/papagaji.bmp samples/skica.jpg izlaz/stego_lozinka.bmp --password jesen2026
./build/release/veo embed samples/papagaji.bmp samples/skica.jpg izlaz/stego_matching.bmp --password jesen2026 --method match
```

Izdvajanje:

```bash
./build/release/veo extract izlaz/stego_lozinka.bmp --password jesen2026 --out-dir izlaz/izdvojeno
```

Forenzička analiza:

```bash
./build/release/veo info samples/papagaji.bmp
./build/release/veo analyze izlaz/stego.bmp
./build/release/veo compare samples/papagaji.bmp izlaz/stego.bmp
./build/release/veo bitplane izlaz/stego.bmp izlaz/ravan.bmp --bit 0
./build/release/veo histogram izlaz/stego.bmp izlaz/histogram.csv
```

Komanda `veo` bez argumenata ispisuje sve komande i opcije.

## Kako se sadržaj smešta u sliku

Uzorak je jedan bajt boje, pa slika širine W i visine H ima 3 * W * H uzoraka. Bajtovi poravnanja na kraju reda se ne koriste.

Skriveni sadržaj počinje zaglavljem od 14 bajtova:

| pomeraj | veličina | polje |
|---|---|---|
| 0 | 4 | oznaka `VEOS` |
| 4 | 1 | verzija formata |
| 5 | 1 | dužina imena datoteke |
| 6 | 4 | dužina podataka |
| 10 | 4 | CRC32 nad imenom i podacima |

Iza zaglavlja idu ime datoteke i sami podaci. Višebajtna polja su u little endian redosledu.

Kada je lozinka zadata, iz nje se funkcijom PBKDF2-HMAC-SHA256 sa 100000 iteracija izvodi ključ. Ključ pokreće generator pseudoslučajnih brojeva koji određuje redosled uzoraka, masku kojom se sadržaj prekriva i smer promene kod LSB matching tehnike. Bez lozinke se uzorci koriste redom od početka slike i sadržaj ostaje čitljiv svakome ko pročita najniže bitove.

Lozinka ovde nije zamena za šifrovanje. Ko želi poverljivost treba da šifruje datoteku pre sakrivanja.

## Uzorci

| datoteka | opis |
|---|---|
| `samples/papagaji.bmp` | fotografija kodim23 iz Kodak skupa |
| `samples/svetionik.bmp` | fotografija kodim19 iz Kodak skupa |
| `samples/gradic.bmp` | fotografija kodim08 iz Kodak skupa, čista slika na kojoj RS analiza daje lažnu uzbunu |
| `samples/crtez.bmp` | crtež sa ravnim površinama, zgodan za vizuelni napad |
| `samples/skica.jpg` | datoteka koja se sakriva |
| `samples/poruka.txt` | kratka tekstualna poruka |

Kodak Lossless True Color Image Suite je preuzet sa adrese https://r0k.us/graphics/kodak/. Skripta `scripts/preuzmi_kodak.sh` preuzima sve 24 slike i pretvara ih u BMP.

## Eksperiment

Program `veo_experiment` u svaku sliku iz zadatog foldera ugrađuje slučajan sadržaj pri popunjenosti kapaciteta od 5, 10, 25, 50, 75 i 100 procenata, za obe tehnike i oba rasporeda, i beleži odgovor metoda steganalize.

```bash
./scripts/preuzmi_kodak.sh
./build/release/veo_experiment samples/kodak experiments/results/rezultati.csv
python3 experiments/grafikoni.py
```

Rezultati nad 24 slike Kodak skupa nalaze se u folderu `experiments/results`. Srednja RS procena dužine poruke u procentima kapaciteta:

| stvarna popunjenost | 0 | 5 | 10 | 25 | 50 | 75 | 100 |
|---|---|---|---|---|---|---|---|
| LSB zamena, raspored iz lozinke | 4.3 | 8.9 | 14.0 | 28.9 | 53.2 | 76.8 | 100.0 |
| LSB matching, raspored iz lozinke | 4.3 | 4.6 | 4.9 | 5.9 | 7.0 | 7.8 | 7.8 |

Glavni nalazi:

- RS analiza prati stvarnu dužinu poruke kod LSB zamene bez obzira na raspored uzoraka
- hi-kvadrat napad tačno pokazuje dokle seže sekvencijalno ugrađen sadržaj, a rasut sadržaj vidi tek kada je slika skoro puna
- LSB matching ne ostavlja trag koji ove dve metode traže, pa procene ostaju na nivou čistih slika
- pri jednom bitu po uzorku i punoj slici PSNR iznosi 51.14 dB, što se poklapa sa teorijskom vrednošću

## Ograničenja

- podržane su samo nekompresovane 24-bitne BMP slike
- skriveni sadržaj ne preživljava kompresiju sa gubicima, promenu veličine ni drugu obradu slike
- RS analiza na čistim slikama sa mnogo sitnih detalja ume da pokaže dužinu poruke veću od nule, kod jedne od 24 slike čak 25 procenata
- hi-kvadrat napad pretpostavlja da su ugrađeni bitovi ravnomerno raspoređeni, što važi za komprimovane i šifrovane datoteke
- statistički pokazatelj nije dokaz, dokaz je tek uspešno izdvojen sadržaj

## Struktura repozitorijuma

| folder | sadržaj |
|---|---|
| `src/common` | pomoćne funkcije za bajtove i datoteke |
| `src/bmp` | parser i pisač BMP formata |
| `src/crypto` | CRC32, SHA-256, HMAC, PBKDF2 i generator pseudoslučajnih brojeva |
| `src/stego` | zaglavlje sadržaja, raspored uzoraka, ugrađivanje i izdvajanje |
| `src/analysis` | hi-kvadrat napad, RS analiza, bitske ravni, histogrami i metrike |
| `src/cli` | komandna linija |
| `tests` | jedinični testovi |
| `experiments` | eksperiment, rezultati i grafikoni |
| `samples` | slike i datoteke za probu |
| `scripts` | pomoćne skripte |

## Literatura

1. A. Westfeld, A. Pfitzmann, Attacks on Steganographic Systems, Information Hiding 1999, LNCS 1768, Springer, 2000, str. 61-76.
2. J. Fridrich, M. Goljan, R. Du, Reliable Detection of LSB Steganography in Color and Grayscale Images, ACM Workshop on Multimedia and Security, 2001, str. 27-30.
3. T. Sharp, An Implementation of Key-Based Digital Signal Steganography, Information Hiding 2001, LNCS 2137, Springer, 2001, str. 13-26.
4. A. D. Ker, Steganalysis of LSB Matching in Grayscale Images, IEEE Signal Processing Letters 12(6), 2005, str. 441-444.
5. J. Fridrich, Steganography in Digital Media: Principles, Algorithms, and Applications, Cambridge University Press, 2009.
6. Microsoft Learn, BITMAPFILEHEADER structure i BITMAPINFOHEADER structure.
7. NIST, FIPS PUB 180-4, Secure Hash Standard, 2015.
8. K. Moriarty, B. Kaliski, A. Rusch, RFC 8018, PKCS #5: Password-Based Cryptography Specification Version 2.1, 2017.
