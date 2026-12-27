#!/usr/bin/env python3
"""Uji stasiun registrasi dari komputer, sebelum halaman web admin siap.

Butuh pyserial:  pip install pyserial

  python station_client.py --port COM5 ping
  python station_client.py --port COM5 capture --count 20
  python station_client.py --port COM5 enroll --user <UUID user limen> --server http://localhost:5001

Perintah enroll mengirim langsung ke layanan .NET (bukan lewat backend limen),
jadi hanya untuk pengembangan. API key dibaca dari --api-key atau variabel
lingkungan FINGERPRINT_API_KEY.
"""

import argparse
import json
import os
import struct
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
import uuid
import zlib

MAGIC = b"\xa5\x5a"
IMAGE_SIZE = 18432
BAUD = 460800
STATUS_TEXT = {
    0x00: "sukses",
    0x01: "tidak ada jari sampai batas waktu, atau dibatalkan",
    0x02: "sensor gagal membaca atau mengirim gambar",
    0x03: "perintah tidak dikenal",
}


class FrameError(Exception):
    pass


def read_exact(port, size, deadline):
    data = bytearray()
    while len(data) < size:
        if time.monotonic() > deadline:
            raise FrameError(f"waktu habis, baru {len(data)} dari {size} byte")
        data += port.read(size - len(data))
    return bytes(data)


def read_frame(port, timeout):
    """Mengembalikan (status, payload). Byte sebelum A5 5A diabaikan."""
    deadline = time.monotonic() + timeout
    previous = b""
    while True:
        byte = read_exact(port, 1, deadline)
        if previous + byte == MAGIC:
            break
        previous = byte

    header = read_exact(port, 3, deadline)
    status, size = struct.unpack("<BH", header)
    if size not in (0, IMAGE_SIZE):
        raise FrameError(f"LEN tidak masuk akal: {size}")
    payload = read_exact(port, size, deadline)
    (crc,) = struct.unpack("<I", read_exact(port, 4, deadline))
    if crc != zlib.crc32(header + payload):
        raise FrameError("CRC salah")
    return status, payload


def ping(port, attempts=10):
    # Membuka port bisa me-reset ESP32, jadi tunggu sampai menjawab.
    for _ in range(attempts):
        port.reset_input_buffer()
        port.write(b"PING\n")
        try:
            status, payload = read_frame(port, 0.5)
        except FrameError:
            continue
        if status == 0 and not payload:
            return
    raise FrameError("stasiun tidak menjawab PING (cek port, baud, dan firmware)")


def capture(port):
    port.reset_input_buffer()
    port.write(b"CAPTURE\n")
    status, payload = read_frame(port, 25)
    while status == 0 and not payload:  # sisa balasan PING yang terlambat
        status, payload = read_frame(port, 25)
    if status != 0:
        raise FrameError(STATUS_TEXT.get(status, f"status 0x{status:02X}"))
    return payload


def open_port(name):
    import serial  # diimpor di sini agar uji otomatis tidak butuh pyserial

    port = serial.Serial()
    port.port = name
    port.baudrate = BAUD
    port.timeout = 0.1
    port.dtr = False  # jangan menahan ESP32 dalam reset
    port.rts = False
    port.open()
    return port


def enroll(image, server, user, api_key):
    query = urllib.parse.urlencode({"externalUserId": user})
    url = f"{server.rstrip('/')}/api/v1/fingerprints/enroll/raw?{query}"
    headers = {"Content-Type": "application/octet-stream"}
    if api_key:
        headers["X-Api-Key"] = api_key
    request = urllib.request.Request(url, data=image, headers=headers, method="POST")
    with urllib.request.urlopen(request, timeout=20) as response:
        return json.load(response)


def run_capture(port, args):
    passed = 0
    for number in range(1, args.count + 1):
        print(f"[{number}/{args.count}] Tempelkan jari (angkat dulu bila masih menempel)...")
        try:
            image = capture(port)
        except FrameError as error:
            print(f"  gagal: {error}")
            continue
        passed += 1
        print(f"  ok, {len(image)} byte, CRC cocok")
        if args.save:
            with open(args.save, "wb") as file:
                file.write(image)
    print(f"Lolos {passed} dari {args.count}.")
    return passed == args.count


def run_enroll(port, args):
    done = 0
    while done < args.samples:
        print(f"Sampel {done + 1} dari {args.samples}: tempelkan jari (angkat dulu bila masih menempel)...")
        try:
            reply = enroll(capture(port), args.server, args.user, args.api_key)
        except FrameError as error:
            print(f"  gagal: {error}")
        except urllib.error.HTTPError as error:
            print(f"  server menolak ({error.code}): {error.read().decode(errors='replace')}")
            return False
        except urllib.error.URLError as error:
            print(f"  server tidak terjangkau: {error.reason}")
            return False
        else:
            done += 1
            print(f"  terdaftar, fingerprintId {reply.get('fingerprintId')}")
            continue
        if input("  Coba lagi? [Y/n] ").strip().lower() == "n":
            return False
    return True


def main():
    parser = argparse.ArgumentParser(description="Uji stasiun registrasi sidik jari.")
    parser.add_argument("--port", required=True, help="misalnya COM5 atau /dev/ttyUSB0")
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("ping")
    capture_parser = commands.add_parser("capture")
    capture_parser.add_argument("--count", type=int, default=1)
    capture_parser.add_argument("--save", help="simpan gambar mentah ke file (data biometrik)")
    enroll_parser = commands.add_parser("enroll")
    enroll_parser.add_argument("--user", required=True, type=lambda v: str(uuid.UUID(v)))
    enroll_parser.add_argument("--server", default="http://localhost:5001")
    enroll_parser.add_argument("--samples", type=int, default=3)
    enroll_parser.add_argument("--api-key", default=os.environ.get("FINGERPRINT_API_KEY", ""))
    args = parser.parse_args()

    try:
        with open_port(args.port) as port:
            ping(port)
            print("Stasiun siap.")
            if args.command == "capture":
                return 0 if run_capture(port, args) else 1
            if args.command == "enroll":
                return 0 if run_enroll(port, args) else 1
            return 0
    except (FrameError, OSError) as error:
        print(f"Galat: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
