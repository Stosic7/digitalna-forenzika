#!/bin/bash
# preuzima Kodak skup i pravi BMP
set -e

source_folder=samples/kodak-izvor
bmp_folder=samples/kodak
mkdir -p "$source_folder" "$bmp_folder"

for number in $(seq -w 1 24); do
    name="kodim$number"
    if [ ! -f "$source_folder/$name.png" ]; then
        curl -sSf -o "$source_folder/$name.png" "https://r0k.us/graphics/kodak/kodak/$name.png"
    fi
    # sips postoji samo na macOS
    if command -v sips > /dev/null; then
        sips -s format bmp "$source_folder/$name.png" --out "$bmp_folder/$name.bmp" > /dev/null
    else
        magick "$source_folder/$name.png" -type TrueColor "BMP3:$bmp_folder/$name.bmp"
    fi
    echo "spremno $bmp_folder/$name.bmp"
done
