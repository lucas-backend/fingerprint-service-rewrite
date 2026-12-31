# ESP32 + R503 Firmware

Firmware ESP32 untuk membaca image sidik jari dari sensor **R503** melalui UART, lalu mengirimkan image mentah (raw) tersebut ke **server** melalui HTTP.

> **Struktur kode sudah dipecah menjadi modul.** Bagian README di bawah yang menyebut `main.cpp`, `fingerprint.h`, atau env `esp32dev` belum diperbarui.
>
> | Lokasi | Isi |
> | --- | --- |
> | `src/gate/main.cpp` | firmware gabungan gerbang + stasiun registrasi |
> | `lib/R503Protocol`, `lib/R503` | protokol paket dan driver sensor |
> | `lib/GateNetwork` | WiFi dan pengiriman HTTP |
> | `lib/GateResult` | keputusan suara dan LCD dari respon server (bisa diuji di komputer) |
> | `lib/GateDisplay` | layar LCD I2C 16x2 (alamat dicari otomatis) |
> | `lib/VoicePrompt` | pemutar suara DFPlayer Mini |
> | `lib/StationProtocol` | frame serial stasiun registrasi + CRC32 (bisa diuji di komputer) |
> | `include/board_pins.h`, `include/app_settings.h` | pin, baud rate, batas waktu |
>
> **Server:** Express sudah dihapus. Satu firmware ini punya dua peran:
> gerbang identify lewat WiFi ke backend limen
> (`POST /api/v1/fingerprint/identify`, header `X-Device-Key`, HTTPS),
> dan stasiun registrasi lewat serial USB untuk halaman admin frontend.
> Registrasi tidak lagi dikirim ESP32 lewat WiFi: browser admin yang
> mengunggah capture ke backend dengan sesi admin. Lihat
> `include/config.example.h`. Bagian lama di bawah yang menyebut port
> `3000`, gateway Express, atau enroll dari ESP32 sudah tidak berlaku.
>
> Build: `pio run`. Flash: `pio run -t upload`. Uji protokol di komputer: `pio test -e native`.

### Suara DFPlayer

File suara ada di folder `/mp3` pada kartu TF DFPlayer (RX DFPlayer ke
GPIO26 lewat resistor 1 kOhm, TX DFPlayer ke GPIO25):

| File | Bunyi | Kapan diputar |
| --- | --- | --- |
| `/mp3/0001.mp3` | absen berhasil, selamat datang | server: `matched=true`, `attendance.recorded=true` |
| `/mp3/0002.mp3` | absen berhasil, sampai jumpa | server mengirim check_out (backend belum mengirimnya) |
| `/mp3/0003.mp3` | gagal, sidik jari tidak dikenal | server: `matched=false` |
| `/mp3/0004.mp3` | anda sudah absen hari ini | server: `attendance.duplicate=true` / `ALREADY_RECORDED` |
| `/mp3/0005.mp3` | tempel jari | sekali saat perangkat siap menerima jari |
| `/mp3/0006.mp3` | registrasi berhasil | tidak diputar firmware (hasil unggahan diketahui frontend) |

Saat siswa menempelkan jari, **tidak ada suara hasil yang langsung
diputar**. Suara yang sedang berjalan dihentikan, lalu perangkat diam
selama gambar dikirim dan balasan server ditunggu. Suara hasil hanya
diputar setelah balasan server diterima dan dibaca. Respon yang tidak
mencatat absensi (misalnya `AFTER_CUTOFF`, `SAVE_FAILED`) dan kegagalan
jaringan tidak memutar suara, karena tidak ada file yang cocok; alasannya
terlihat di Serial Monitor. Volume diatur lewat `kAudioVolume` di
`include/app_settings.h`.

### Layar LCD

LCD karakter 16x2 dengan backpack I2C PCF8574 di GPIO21 (SDA) dan
GPIO22 (SCL), lewat level shifter. Alamat I2C dicari otomatis
(0x27/0x3F dan rentang PCF8574 lainnya), jadi tidak perlu diatur.
Bila LCD tidak ditemukan, firmware tetap jalan tanpa layar dan
Serial Monitor mencatatnya.

Tulisan di LCD mengikuti tahap alat, supaya layar tidak tertinggal
di tulisan firmware sebelumnya:

| Tahap | Baris 1 | Baris 2 |
| --- | --- | --- |
| Booting | Menyiapkan alat | Mohon tunggu... |
| Menyambung WiFi | Menghubungkan | WiFi... |
| Siap | Tempel jari | Siap absen |
| Jari menempel, menunggu server | Memproses... | Mohon tunggu |
| Absen tercatat | Nama siswa | Hadir / Terlambat N mnt |
| Check_out tercatat | Nama siswa | Sampai jumpa |
| Sudah absen | Nama siswa | Sudah absen |
| Tidak dikenal | Tidak dikenal | Coba lagi |
| Gagal menyimpan / server error | Gagal tersimpan | Coba lagi |
| Tidak dicatat server | Nama siswa | Tidak dicatat |
| Registrasi (stasiun USB) | Registrasi | Tempel jari / Terkirim / Batal / Gagal / Tidak ada jari |

### Registrasi sidik jari (stasiun USB)

Registrasi dilakukan dari halaman admin frontend
`/admin/sidik-jari/registrasi` di Chrome/Edge (Web Serial, HTTPS atau
localhost), dengan perangkat yang sama dicolok USB ke komputer admin:

1. Admin memilih user, lalu menghubungkan perangkat dari halaman itu.
2. Browser membuka serial **460800 baud** dan mengirim perintah teks
   `CAPTURE` untuk tiap gambar (3 gambar per user).
3. Firmware menjeda identify gerbang, menunggu jari sampai 15 detik,
   lalu membalas satu frame biner:
   `A5 5A | status | panjang (little-endian) | payload | CRC32 (little-endian)`.
   Status `00` sukses dengan payload tepat 18.432 byte, `01` tidak ada
   jari, `02` sensor gagal, `03` perintah tidak dikenal. `ABORT` dari
   browser membatalkan capture tanpa frame balasan.
4. Frontend mengunggah gambar ke backend limen
   (`POST /api/v1/fingerprint/enroll/raw?externalUserId=<UUID user>`)
   memakai sesi admin + CSRF. ESP32 tidak menyimpan kredensial admin
   dan tidak enroll lewat WiFi.

Selama capture stasiun, log teks serial ditekan agar tidak menyela
frame biner. Di luar itu Serial Monitor memakai baud yang sama,
460800.

---

## 1. Overview

### Tujuan firmware

Mengambil image sidik jari dari sensor R503 dan mengirimkannya ke backend sebagai **binary payload mentah**. Firmware ini **tidak** melakukan pencocokan (matching) sidik jari.

### Hardware yang digunakan

- **ESP32 DevKit** (`esp32dev`)
- **R503 Fingerprint Sensor** (komunikasi UART)

### Peran masing-masing komponen

| Komponen | Peran |
| --- | --- |
| **R503** | Menangkap (capture) image sidik jari dan menyimpannya di buffer internal sensor. Image kemudian di-upload sensor ke ESP32. |
| **ESP32** | Berkomunikasi dengan sensor melalui UART (kirim command, terima packet), menyimpan payload image di RAM, lalu mengirimkannya via HTTP. |
| **ASP.NET Fingerprint Service + SourceAFIS** | Melakukan decoding image, pembuatan template, dan matching sidik jari. |

> **Penting:** ESP32 **tidak** melakukan fingerprint recognition/matching. ESP32 hanya menjembatani sensor (UART) dan jaringan (HTTP). Seluruh proses pengenalan ada di `fingerprint-service` (SourceAFIS).

### Apa yang TIDAK dilakukan ESP32

- Tidak melakukan matching/identification sidik jari.
- Tidak menyimpan template sidik jari.
- Tidak menyimpan image secara permanen (hanya di RAM, hilang saat reboot).
- Registrasi dimulai admin dari halaman frontend lewat USB (lihat di atas), bukan dari ESP32.
- Tidak memvalidasi checksum packet R503 (lihat [bagian UART](#3-uart)).
- Tidak memiliki mekanisme retry otomatis ke server (hanya loop sederhana).

---

## 2. Hardware / Wiring

Wiring didokumentasikan berdasarkan definisi pada `esp32/src/main.cpp`.

```cpp
HardwareSerial R503(2);   // gunakan UART2

#define R503_RX 16  // ESP32 RX <- TX R503
#define R503_TX 17  // ESP32 TX -> RX R503
```

| Sinyal R503 | Arah | Pin ESP32 |
| --- | --- | --- |
| R503 TX | → | ESP32 GPIO16 (RX ESP32) |
| R503 RX | ← | ESP32 GPIO17 (TX ESP32) |
| VCC | — | 3.3V ESP32 |
| GND | — | GND ESP32 |

> Catatan: VCC/GND tidak didefinisikan di source code (merupakan wiring fisik). Yang didefinisikan secara eksplisit di kode hanyalah RX=16 dan TX=17.

---

## 3. UART

| Parameter | Nilai (dari source code) |
| --- | --- |
| UART | UART2 (`HardwareSerial R503(2)`) |
| Baud rate | `57600` (`R503_BAUD`) |
| Format | `SERIAL_8N1` (8 data bit, no parity, 1 stop bit) |
| ESP32 RX (dari R503 TX) | GPIO16 |
| ESP32 TX (ke R503 RX) | GPIO17 |
| Serial USB | 460800 baud (Serial Monitor dan Web Serial frontend) |

### Struktur packet R503

Dikirim (`sendCommand`) dan diterima (`readR503Packet`) dengan format:

```text
EF 01                         (header, 2 byte)
ADDRESS                       (4 byte, 0xFFFFFFFF)
PID (Packet Identifier)       (1 byte)
LENGTH                        (2 byte, big-endian)
PAYLOAD                       (LENGTH - 2 byte)
CHECKSUM                      (2 byte, big-endian)
```

- `LENGTH = payload + checksum (2 byte)`, sehingga:
  `payloadLength = packetLength - 2`
- Checksum pada packet hasil `UpImage` **tidak divalidasi** (lihat komentar di `readR503Packet`). Validasi checksum masih berupa *future work*.

### Tipe packet (PID)

| Konstanta | Nilai | Arti |
| --- | --- | --- |
| `R503_PACKET_COMMAND` | `0x01` | Command yang dikirim ke sensor |
| `R503_PACKET_DATA` | `0x02` | Data image |
| `R503_PACKET_ACK` | `0x07` | Acknowledgment |
| `R503_PACKET_END` | `0x08` | Akhir transfer data |

### Commands

| Konstanta | Nilai | Fungsi |
| --- | --- | --- |
| `R503_CMD_GET_IMAGE` | `0x01` | Memerintahkan sensor menangkap image ke buffer internal |
| `R503_CMD_UP_IMAGE` | `0x0A` | Memerintahkan sensor mengirim image ke host |

---

## 4. Fingerprint capture flow

Alur pada `loop()`:

```text
Tempelkan jari
      │
      ▼
getImage()                       ── kirim command GetImage (0x01)
      │                             baca packet balasan
      │                             confirmation code 0x00 = sukses
      ▼
delay(100)
      │
      ▼
uploadImage()                    ── kirim command UpImage (0x0A)
      │                             terima packet ACK + DATA + END
      ▼
uploadToServer(mode)             ── HTTP POST imageBuffer
      │
      ▼
cooldown 3 detik (non-blocking) → ulangi loop
```

Perangkat selalu siap identify sebagai gerbang. Bila browser admin
mengirim `CAPTURE` lewat serial USB, identify dijeda selama capture
registrasi itu, lalu gerbang lanjut lagi.

### Detail `getImage()`

1. Membersihkan buffer UART.
2. Mengirim command `GetImage` (`sendCommand(0x01)`).
3. Mencari header `EF 01`, lalu membaca PID, LENGTH, payload, dan checksum.
4. Membaca **confirmation code** pada `packet[9]`:
   - `0x00` → sukses.
   - `0x02` → jari tidak terdeteksi.
   - kode lain → error.
5. Timeout 1000 ms untuk keseluruhan packet.

### Detail `uploadImage()`

1. Mengosongkan `imageSize` dan buffer UART.
2. Mengirim command `UpImage` (`sendCommand(0x0A)`).
3. Menerima packet berulang sampai:
   - packet `ACK` (`0x07`) dengan `payload[0] == 0x00` → `gotAck = true`.
   - packet `DATA` (`0x02`) → payload di-`memcpy` ke `imageBuffer`.
   - packet `END` (`0x08`) → payload terakhir (jika ada) disimpan, lalu loop berhenti (`gotEnd = true`).
4. Batas waktu transfer maksimum **15.000 ms** (`MAX_TRANSFER_TIME`).
5. Transfer dianggap sukses jika `gotAck == true`, `gotEnd == true`, dan `imageSize > 0`.

### Bagaimana firmware tahu image sudah lengkap

Firmware **tidak** mengetahui ukuran image final secara eksplisit. Firmware hanya:
- mengakumulasi seluruh payload dari packet `DATA` dan `END` ke `imageBuffer`, dan
- berhenti saat packet `END` diterima.

Validasi panjang image yang benar (18.432 byte) **tidak dilakukan di ESP32**, melainkan di layer server dan fingerprint-service.

---

## 5. Image format

Berdasarkan komentar pada source code dan decoding di sisi ASP.NET:

| Properti | Nilai |
| --- | --- |
| Resolusi | 192 × 192 pixel |
| Jumlah pixel | 36.864 pixel |
| Kedalaman | 4-bit per pixel (16 level grayscale) |
| Packing | 2 pixel per byte (high nibble + low nibble) |
| Ukuran payload | **18.432 byte** |
| Ukuran buffer firmware | 32.768 byte (`IMAGE_BUFFER_SIZE`) |

Perhitungan:

```text
192 × 192           = 36.864 pixel
36.864 / 2          = 18.432 byte
```

### Contoh packing

Satu byte `0xAB` berisi dua pixel:

```text
0xAB
  ├── high nibble = A (0xA)  → pixel pertama
  └── low nibble  = B (0xB)  → pixel kedua
```

Konversi 4-bit → 8-bit grayscale dilakukan di ASP.NET dengan `nibble * 17`:

```text
0x0 → 0
0x1 → 17
0x8 → 136
0xF → 255
```

Image yang dikirim ESP32 adalah **byte packed 4-bit** (18.432 byte), **bukan** grayscale 8-bit. ESP32 tidak melakukan unpacking.

---

## 6. Network upload

Implementasi pada `uploadToServer()`:

| Item | Nilai |
| --- | --- |
| Method | `POST` (`http.POST`) |
| Identification | `SERVER_URL` di `config.h`, contoh `https://api.limen.id/api/v1/fingerprint/identify` |
| Header wajib | `X-Device-Key: <DEVICE_KEY>` (dari Create Device / Rotate Key di admin) |
| Registrasi | bukan HTTP dari ESP32; capture dikirim ke browser admin lewat serial USB |
| Content-Type | `application/octet-stream` |
| Body | `imageBuffer` sebanyak `imageSize` byte (raw packed image) |
| Timeout | `http.setTimeout(15000)` (15 detik) |
| Sukses | HTTP status `2xx` (`httpCode >= 200 && httpCode < 300`) |

> **Catatan penting:** ESP32 hanya memanggil endpoint identify backend
> limen. Backend yang meneruskan ke fingerprint-service internal.
> `http://api.limen.id` mengalihkan ke HTTPS, jadi pakai URL `https://`
> (firmware mendukungnya; isi `LIMEN_ROOT_CA` di `config.h` agar
> sertifikat server diverifikasi). HTTP biasa hanya untuk tes LAN,
> misalnya `http://192.168.1.100:8000/api/v1/fingerprint/identify`.

### Kontrak registrasi

Yang memanggil endpoint enroll adalah frontend, bukan ESP32:

```text
POST /api/v1/fingerprint/enroll/raw?externalUserId=<UUID user>
Content-Type: application/octet-stream
Body: 18432 byte raw packed image
```

`externalUserId` adalah UUID user yang dipilih admin di halaman
registrasi. ESP32 hanya menyerahkan gambarnya ke browser lewat frame
serial (lihat bagian Registrasi sidik jari di atas).

### Response yang diharapkan

Firmware membaca response body sebagai string dan mencetaknya ke serial monitor. Response dari server adalah JSON hasil identifikasi dari ASP.NET:

```json
{
  "success": true,
  "matched": true,
  "userId": 1,
  "fingerprintId": 1,
  "name": "Budi",
  "employeeCode": "EMP001",
  "score": 45.68,
  "candidateCount": 1
}
```

### Error handling

- `WiFi.status() != WL_CONNECTED` → log `"WiFi tidak terhubung."`, return `false`.
- `imageSize == 0` → log `"Image kosong."`, return `false`.
- `httpCode <= 0` → tidak ada response; return `false`.
- `httpCode` di luar 2xx → dianggap gagal (return `false`).
- Kegagalan di `getImage()` / `uploadImage()` → loop berhenti, `delay(2000)`, coba lagi.

Tidak ada retry HTTP atau backoff eksplisit.

---

## 7. Data lifecycle

```text
R503
 │  capture ke buffer internal sensor
 ▼
raw packed image bytes (18.432 byte ideal)
 │  packet DATA/END via UART
 ▼
ESP32 RAM (imageBuffer[32768])
 │  HTTP POST application/octet-stream
 ▼
backend limen /api/v1/fingerprint/identify
 │
 ▼
ASP.NET fingerprint-service
```

- Image **hanya berada di RAM** ESP32 (`uint8_t imageBuffer[IMAGE_BUFFER_SIZE]`) dan **ditimpa** pada setiap iterasi `loop()`.
- **Tidak ada penyimpanan permanen** di ESP32. Setelah reboot, buffer kosong.
- ESP32 juga tidak menyimpan template atau identitas pengguna.

---

## 8. Configuration

Kredensial dan alamat server ada di `esp32/include/config.h`
(gitignored; salin dari `config.example.h`):

| Konfigurasi | Keterangan |
| --- | --- |
| `WIFI_SSID`, `WIFI_PASSWORD` | Wi-Fi 2.4 GHz gerbang |
| `SERVER_URL` | Endpoint identify, contoh `https://api.limen.id/api/v1/fingerprint/identify`; HTTP ke IP LAN hanya untuk tes |
| `DEVICE_KEY` | Kunci perangkat dari Create Device / Rotate Key di admin (hanya tampil sekali), dikirim sebagai `X-Device-Key` |
| `LIMEN_ROOT_CA` | Opsional: PEM root CA untuk verifikasi sertifikat HTTPS |

Pin ada di `include/board_pins.h`, baud rate dan batas waktu di
`include/app_settings.h` (serial USB 460800, UART R503 57600).

> **Security:** `config.h` berisi password Wi-Fi dan `DEVICE_KEY`;
> jangan pernah di-commit. Bila `LIMEN_ROOT_CA` kosong, HTTPS tetap
> dipakai tetapi sertifikat server tidak diverifikasi dan firmware
> mencatat peringatan di Serial Monitor.

---

## 9. Cara compile/upload

Project menggunakan **PlatformIO**.

### Prasyarat

- [PlatformIO](https://platformio.org/) (VS Code extension atau CLI).
- Board ESP32 DevKit.

### Langkah

```bash
cd esp32

# Build
pio run

# Upload ke board (sesuaikan COM port)
pio run --target upload

# Serial monitor (460800, sama dengan Web Serial frontend)
pio device monitor --baud 460800
```

### Perintah serial

Serial USB berjalan pada **460800 baud**. Perintah teks yang dikenal
firmware hanya dua, dipakai halaman registrasi frontend lewat Web
Serial (boleh juga diketik manual di Serial Monitor dengan line
ending Newline untuk tes):

| Perintah | Fungsi |
| --- | --- |
| `CAPTURE` | Ambil satu gambar sidik jari, balas frame biner ke pengirim |
| `ABORT` | Batalkan capture yang sedang menunggu jari (tanpa frame balasan) |

Perintah lain dibalas frame status `03` (tidak dikenal). Registrasi
sehari-hari dilakukan dari halaman admin frontend, bukan diketik
manual: frontend yang memilih user dan mengunggah gambarnya.

### Library

Tidak ada dependensi library eksternal pada `platformio.ini`; firmware hanya menggunakan library bawaan framework Arduino untuk ESP32 (`Arduino.h`, `WiFi.h`, `HTTPClient.h`).

### Yang diharapkan pada serial monitor

```text
Menghubungkan WiFi...
WiFi terhubung. IP ESP32: 192.168.x.x
Firmware gerbang + stasiun registrasi siap. ...
Mode gerbang aktif. Tempelkan jari...
POST https://api.limen.id/api/v1/fingerprint/identify
HTTP Status: 200
Response server:
{"data":{...}}
```

Selama capture registrasi log ditekan; sesudahnya muncul satu baris
ringkasan, misalnya `Stasiun registrasi: gambar terkirim ke browser
admin`.

---

## 10. Troubleshooting

### Sensor tidak merespons

```text
GET_IMAGE: header timeout
```
- Periksa wiring: ESP32 RX (GPIO16) ← R503 TX, ESP32 TX (GPIO17) → R503 RX.
- Periksa baud rate sensor (`57600`).
- Pastikan R503 mendapat power 3.3V dan GND tersambung.

### GetImage gagal

- `R503 response error: 0x02` → jari tidak terdeteksi; tempelkan jari dengan menutupi seluruh area sensor.
- Kode error lain → cek datasheet R503 untuk arti confirmation code.

### UpImage gagal

- `Tidak menerima ACK UpImage.` → sensor tidak mengirim ACK; ulangi proses.
- `Tidak menerima END packet.` → transfer terputus / timeout 15 detik.
- `ERROR: Image buffer penuh!` → payload melebihi `IMAGE_BUFFER_SIZE` (32.768 byte).

### Payload tidak 18.432 byte

- Firmware hanya mengirim gambar yang tepat 18.432 byte; transfer yang tidak lengkap dianggap gagal dan tidak dikirim.
- Periksa kestabilan UART (kabel, panjang kabel, baud rate) dan coba ulangi capture.

### Wi-Fi gagal

- `WiFi tidak terhubung.` → cek `WIFI_SSID` / `WIFI_PASSWORD` dan jangkauan jaringan.
- ESP32 hanya mendukung Wi-Fi 2.4 GHz.

### HTTP gagal

- `HTTP Status: -1` (atau `<= 0`) → server tidak dapat dijangkau.
- Pastikan `SERVER_URL` benar: produksi `https://api.limen.id/api/v1/fingerprint/identify`
  (yang `http://` hanya mengalihkan ke HTTPS), tes LAN memakai IP server
  backend, bukan `localhost`.
- HTTP 401 dari identify berarti `DEVICE_KEY` salah/kosong atau
  perangkatnya nonaktif di admin; buat/rotasi kunci perangkat lalu
  perbarui `config.h`.
- Untuk tes LAN, pastikan ESP32 dan server backend berada di jaringan
  yang sama dan firewall mengizinkan koneksi masuk ke port backend.

---

## 11. Dependency antar-service

```text
Identify (gerbang):
ESP32 ── HTTPS POST /api/v1/fingerprint/identify + X-Device-Key ──▶ backend limen
                                                                      │
                                                                      ▼
                                                              fingerprint-service

Registrasi (stasiun):
ESP32 ── frame serial USB (CAPTURE) ──▶ browser admin frontend
                                            │ POST /api/v1/fingerprint/enroll/raw
                                            │ (sesi admin + CSRF)
                                            ▼
                                        backend limen ──▶ fingerprint-service
```

ESP32 tidak berkomunikasi langsung dengan fingerprint-service maupun
database, dan tidak menyimpan kredensial admin.
