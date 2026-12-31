// Uji protokol serial stasiun registrasi: pio test -e native
//
// Definisi frame harus sama dengan serialProtocol.ts di limen-frontend:
// A5 5A | STATUS | LEN (little-endian) | PAYLOAD | CRC32 (little-endian),
// CRC dihitung atas STATUS sampai PAYLOAD.

#include <StationProtocol.h>
#include <string.h>
#include <unity.h>

namespace {

using station::Command;
using station::FrameStatus;

void test_crc32_known_value() {
  const char *text = "123456789";
  TEST_ASSERT_EQUAL_HEX32(
      0xCBF43926u,
      station::crc32(reinterpret_cast<const uint8_t *>(text), 9));
  // Data kosong menghasilkan CRC 0.
  TEST_ASSERT_EQUAL_HEX32(0u, station::crc32(nullptr, 0));
}

void test_parse_command() {
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Command::Capture),
                        static_cast<int>(station::parseCommand("CAPTURE\n")));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Command::Abort),
                        static_cast<int>(station::parseCommand("ABORT\r\n")));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Command::Capture),
                        static_cast<int>(station::parseCommand(" capture ")));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Command::None),
                        static_cast<int>(station::parseCommand("")));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Command::None),
                        static_cast<int>(station::parseCommand("\r\n")));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Command::None),
                        static_cast<int>(station::parseCommand(nullptr)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Command::Unknown),
                        static_cast<int>(station::parseCommand("enroll")));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Command::Unknown),
                        static_cast<int>(station::parseCommand("CAPTURE NOW")));
}

void test_success_frame_layout() {
  const uint8_t payload[] = {0x10, 0x20, 0x30, 0x40};
  uint8_t frame[64];
  const size_t total = station::buildFrame(FrameStatus::Ok, payload,
                                           sizeof(payload), frame,
                                           sizeof(frame));
  TEST_ASSERT_EQUAL_UINT32(station::kHeaderSize + sizeof(payload) +
                               station::kCrcSize,
                           total);
  TEST_ASSERT_EQUAL_HEX8(0xA5, frame[0]);
  TEST_ASSERT_EQUAL_HEX8(0x5A, frame[1]);
  TEST_ASSERT_EQUAL_HEX8(0x00, frame[2]);  // status sukses
  TEST_ASSERT_EQUAL_HEX8(0x04, frame[3]);  // panjang little-endian
  TEST_ASSERT_EQUAL_HEX8(0x00, frame[4]);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(payload, frame + station::kHeaderSize,
                                sizeof(payload));

  // CRC trailer adalah CRC atas status..payload, little-endian.
  const uint32_t expectedCrc =
      station::crc32(frame + 2, 3 + sizeof(payload));
  const size_t crcOffset = station::kHeaderSize + sizeof(payload);
  const uint32_t trailerCrc =
      static_cast<uint32_t>(frame[crcOffset]) |
      (static_cast<uint32_t>(frame[crcOffset + 1]) << 8) |
      (static_cast<uint32_t>(frame[crcOffset + 2]) << 16) |
      (static_cast<uint32_t>(frame[crcOffset + 3]) << 24);
  TEST_ASSERT_EQUAL_HEX32(expectedCrc, trailerCrc);
  TEST_ASSERT_EQUAL_HEX32(
      expectedCrc, station::frameCrc(FrameStatus::Ok, payload,
                                     sizeof(payload)));
}

void test_error_frame_without_payload() {
  uint8_t frame[16];
  const size_t total = station::buildFrame(FrameStatus::NoFinger, nullptr, 0,
                                           frame, sizeof(frame));
  TEST_ASSERT_EQUAL_UINT32(station::kHeaderSize + station::kCrcSize, total);
  TEST_ASSERT_EQUAL_HEX8(0xA5, frame[0]);
  TEST_ASSERT_EQUAL_HEX8(0x5A, frame[1]);
  TEST_ASSERT_EQUAL_HEX8(0x01, frame[2]);  // tidak ada jari
  TEST_ASSERT_EQUAL_HEX8(0x00, frame[3]);
  TEST_ASSERT_EQUAL_HEX8(0x00, frame[4]);
  TEST_ASSERT_EQUAL_HEX32(station::crc32(frame + 2, 3),
                          station::frameCrc(FrameStatus::NoFinger, nullptr,
                                            0));
}

void test_full_capture_length_is_little_endian() {
  // 18432 = 0x4800, jadi byte panjangnya 0x00 lalu 0x48.
  uint8_t header[station::kHeaderSize];
  station::buildHeader(FrameStatus::Ok, 18432, header);
  TEST_ASSERT_EQUAL_HEX8(0x00, header[3]);
  TEST_ASSERT_EQUAL_HEX8(0x48, header[4]);
}

void test_build_frame_rejects_small_buffer() {
  const uint8_t payload[] = {1, 2, 3};
  uint8_t frame[8];
  TEST_ASSERT_EQUAL_UINT32(
      0, station::buildFrame(FrameStatus::Ok, payload, sizeof(payload),
                             frame, sizeof(frame)));
}

}  // namespace

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_crc32_known_value);
  RUN_TEST(test_parse_command);
  RUN_TEST(test_success_frame_layout);
  RUN_TEST(test_error_frame_without_payload);
  RUN_TEST(test_full_capture_length_is_little_endian);
  RUN_TEST(test_build_frame_rejects_small_buffer);
  return UNITY_END();
}
