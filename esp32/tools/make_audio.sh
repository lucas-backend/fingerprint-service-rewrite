#!/bin/sh
# Membuat ulang suara gerbang di sdcard/mp3. Butuh espeak-ng dan ffmpeg.
# Boleh diganti rekaman sendiri asal nama filenya sama.
set -eu
out="$(dirname "$0")/../sdcard/mp3"
tmp="$(mktemp)"
trap 'rm -f "$tmp"' EXIT

encode() { # nama_file, sumber ffmpeg...
  name="$1"
  shift
  ffmpeg -loglevel error -y "$@" -ac 1 -ar 44100 -b:a 96k -map_metadata -1 "$out/$name.mp3"
}

say() { # nama_file, kalimat
  espeak-ng -v id -s 145 -a 180 -w "$tmp" "$2"
  encode "$1" -f wav -i "$tmp"
}

mkdir -p "$out"
encode 0001 -f lavfi -i "sine=frequency=1200:duration=0.15"
say 0002 "Sidik jari dikenali."
say 0003 "Tidak dikenali. Coba jari lain."
say 0004 "Gagal membaca. Tempel ulang."
say 0005 "Gagal terhubung. Coba lagi."
say 0006 "Alat bermasalah. Hubungi petugas."
