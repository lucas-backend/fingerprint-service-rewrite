# Firmware ESP32 + R503

Satu proyek PlatformIO untuk ESP32-WROOM-32D dengan tiga firmware:

| Env | Untuk | Isi |
| --- | --- | --- |
| `gate` (bawaan) | gerbang | scan jari, kirim ke backend limen lewat WiFi, tampilkan di LCD dan suara; juga melayani registrasi lewat USB |
| `station` | meja admin (opsional) | hanya registrasi lewat USB, tanpa WiFi, layar, dan suara |
| `hwtest` | perakitan | uji LCD, suara, dan sensor satu per satu |

ESP32 tidak mencocokkan sidik jari dan tidak menyimpan gambar. Pencocokan dilakukan layanan .NET.

## Wiring

| Modul | Pin modul | Ke |
| --- | --- | --- |
| R503 | TX | GPIO 16 |
| R503 | RX | GPIO 17 |
| R503 | VCC / GND | 3.3V / GND |
| DFPlayer Mini | TX | GPIO 25 |
| DFPlayer Mini | RX | GPIO 26 lewat resistor 1 kΩ |
| DFPlayer Mini | VCC / GND | 5V / GND |
| Speaker (< 3 W) | + / − | SPK1 / SPK2 di DFPlayer |
| LCD 16x2 I2C | SDA / SCL | GPIO 21 / 22 **lewat level shifter** |
| LCD 16x2 I2C | VCC / GND | 5V / GND |

Sebelum dinyalakan:

- Pasang level shifter I2C. Banyak papan LCD menarik SDA/SCL ke 5V, sedangkan GPIO ESP32 tidak tahan 5V.
- R503 diberi 3.3V. Cocokkan dengan label varian sensormu.
- SPK1 dan SPK2 tidak boleh tersambung ke GND.
- Gerbang memakai adaptor 5V minimal 2A, dan semua GND disatukan.

Pin ada di `include/board_pins.h`; batas waktu, baud, dan volume di `include/app_settings.h`.

## Suara

Salin folder `sdcard/mp3` ke akar kartu microSD FAT32, sehingga ada `/mp3/0001.mp3` sampai `/mp3/0006.mp3`.
File bawaan dibuat dengan suara komputer (`tools/make_audio.sh`) dan boleh diganti rekaman sendiri.

## Konfigurasi gerbang

Salin `include/config.example.h` menjadi `include/config.h` (tidak ikut di-commit).

| Nilai | Isi |
| --- | --- |
| `WIFI_SSID`, `WIFI_PASSWORD` | WiFi WPA2 2,4 GHz tanpa halaman login |
| `SERVER_URL` | endpoint identify backend limen |
| `DEVICE_KEY` | `deviceKey` dari `POST /api/v1/devices` |
| `REMOTE_PASSWORD` | opsional, menyalakan konsol WiFi dan OTA (8 sampai 63 karakter tanpa spasi) |
| `SERVER_ROOT_CA` | opsional, bila server tidak memakai Let's Encrypt atau Google |

Sertifikat server diverifikasi terhadap root CA. Tanggal kedaluwarsa tidak diperiksa karena build
Arduino-ESP32 ini tidak mengaktifkan pemeriksaan waktu, jadi alat tidak butuh NTP.
`http://` hanya untuk uji lokal karena device key terkirim tanpa enkripsi.

## Perintah

```sh
pio run -e hwtest -t upload      # 1. uji hardware
pio run -e station -t upload     # 2. stasiun registrasi (opsional)
pio run -t upload                # 3. gerbang
pio device monitor -e gate       # Serial Monitor, 460800 baud (hwtest: -e hwtest)
pio test -e native               # uji logika di komputer (butuh g++)
```

## Kontrol lewat WiFi

Isi `REMOTE_PASSWORD`, lalu flash **sekali lewat USB**. Saat tersambung WiFi, LCD menampilkan IP alat
selama 3 detik. ESP32 dan komputer harus di jaringan yang sama.

Konsol (atau PuTTY mode Telnet, port 23):

```sh
pio device monitor --port socket://<IP>:23 --echo
```

Ketik password, lalu perintah `status`, `i`, `l`, `a`, `r`, `restart`, atau `exit`. Log gerbang ikut
tampil di sana. Gerbang berhenti memindai selama perintah uji berjalan. Hanya satu klien sekaligus;
tiga kali salah password mengunci konsol 30 detik.

Upload firmware (PowerShell):

```powershell
$env:GATE_PASSWORD = "<REMOTE_PASSWORD>"
pio run -e gate-ota -t upload --upload-port <IP>
```

Firewall Windows harus mengizinkan Python menerima sambungan masuk. Bila firmware baru tidak bisa
menyambung WiFi, flash lagi lewat USB. Konsol tidak dienkripsi dan OTA hanya dilindungi password:
pakai di jaringan yang dipercaya. Pesan saat boot dan pesan crash hanya keluar lewat USB.

## Layar dan suara gerbang

| Kejadian | LCD | Suara |
| --- | --- | --- |
| Siap | Tempelkan jari | |
| Membaca gambar | Membaca jari / Tahan sebentar | 0001 |
| Menunggu server | Memeriksa / Mohon tunggu | |
| Cocok | Dikenali / nama siswa (3 detik) | 0002 |
| Tidak cocok | Tidak dikenali / Coba jari lain | 0003 |
| Gambar gagal dibaca | Gagal membaca / Tempel ulang | 0004 |
| Jaringan atau server tidak terjangkau | Jaringan putus / Coba lagi | 0005 |
| Server menjawab galat | Layanan gagal / Coba lagi | 0005 |
| Device key ditolak | Alat ditolak / Hubungi petugas | 0006 |
| R503 tidak menjawab | Sensor gagal / Cek kabel | 0006 |
| Jari masih menempel | Angkat jari | |

Opsi yang dipakai adalah identifikasi saja: gerbang tidak mencatat absensi. LCD dan DFPlayer boleh
tidak terpasang. LCD yang dicabut lalu dipasang lagi baru aktif setelah ESP32 di-restart.

## Registrasi lewat web

Gerbang dan firmware `station` sama-sama bisa dipakai. Colokkan ESP32 ke komputer admin dengan USB,
tutup Serial Monitor, lalu di halaman `/admin/sidik-jari/registrasi` (Chrome atau Edge) klik
**Hubungkan perangkat** dan **Mulai**. Tidak perlu flash ulang.

Di gerbang, `CAPTURE` pertama menyalakan mode registrasi: pemindaian dan konsol WiFi berhenti, dan
LCD menampilkan "Mode registrasi" dengan petunjuk. Gerbang kembali memindai saat **Batal** ditekan
atau 10 detik tanpa perintah.

Siapa pun yang mencolokkan komputer ke USB gerbang bisa meminta gambar sidik jari, jadi tutup port
USB pada gerbang yang sudah terpasang.

## Protokol stasiun

Serial 460800 baud. Perintah berupa teks diakhiri LF:

| Perintah | Balasan |
| --- | --- |
| `PING` | frame status `00`, tanpa payload |
| `CAPTURE` | tunggu jari sampai 15 detik, lalu frame berisi gambar 18.432 byte |
| `ABORT` | membatalkan `CAPTURE` atau mengakhiri mode registrasi; tidak pernah dibalas, dan capture yang batal tidak mengirim frame |

Frame balasan:

```text
A5 5A | STATUS (1) | LEN (2, little-endian) | PAYLOAD | CRC32 (4, little-endian)
```

CRC32 sama dengan zlib dan menghitung STATUS sampai akhir PAYLOAD. Status: `00` sukses,
`01` tidak ada jari sampai waktu habis, `02` sensor gagal, `03` perintah tidak dikenal. Frame galat panjangnya 9 byte.

Program komputer harus:

- mengirim `PING` sampai dijawab, karena membuka port bisa me-reset ESP32;
- mengabaikan semua byte sebelum `A5 5A` (teks boot dan log gerbang);
- mengabaikan frame `00` tanpa payload saat menunggu balasan `CAPTURE` (sisa balasan `PING`);
- meminta jari diangkat di antara dua sampel. Stasiun menunggu jari diangkat sebelum `CAPTURE` berikutnya.

Tanpa halaman web, pakai `tools/station_client.py`:

```sh
pip install pyserial
python tools/station_client.py --port COM5 capture --count 20
python tools/station_client.py --port COM5 enroll --user <UUID user> --server http://localhost:5001
```

`enroll` mengirim langsung ke layanan .NET, jadi hanya untuk pengembangan.

## Mempercepat transfer gambar (opsional)

Ubah `kR503Baud` menjadi `115200` di `include/app_settings.h`. Firmware mencari baud sensor saat boot
dan menyetelnya. Setelan itu tersimpan di sensor: firmware lama yang tetap di 57600 tidak bisa memakai
sensor tersebut sampai nilainya dikembalikan ke `57600` dan di-flash sekali.

## Struktur kode

| Lokasi | Isi |
| --- | --- |
| `src/gate`, `src/station`, `src/hwtest` | satu `main.cpp` per firmware |
| `lib/R503Protocol`, `lib/R503` | paket dan driver sensor |
| `lib/GateCore` | alur gerbang, teks layar (tanpa Arduino, bisa diuji) |
| `lib/IdentifyResult` | membaca balasan server |
| `lib/GateNetwork` | WiFi dan HTTP/HTTPS |
| `lib/Peripherals` | LCD dan DFPlayer |
| `lib/StationProtocol` | frame, perintah, dan alur registrasi (tanpa Arduino, bisa diuji) |
| `lib/StationSerial` | menyambungkan alur registrasi ke USB dan sensor |
| `lib/Log` | log Serial dan konsol WiFi, dimatikan di stasiun |
| `lib/ConsoleSession`, `lib/RemoteConsole` | konsol WiFi |
| `lib/HardwareTest` | uji hardware, dipakai `hwtest` dan konsol WiFi |
| `test` | uji `native` |
