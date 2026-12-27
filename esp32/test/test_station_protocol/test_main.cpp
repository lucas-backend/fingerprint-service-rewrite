// Uji protokol stasiun registrasi: pio test -e native

#include <StationProtocol.h>
#include <string.h>
#include <unity.h>

namespace {

void test_crc_matches_zlib_check_value() {
  const uint8_t *text = reinterpret_cast<const uint8_t *>("123456789");
  TEST_ASSERT_EQUAL_HEX32(0xCBF43926u, station::crc32(text, 9));
  TEST_ASSERT_EQUAL_HEX32(0xCBF43926u, station::crc32(text + 4, 5, station::crc32(text, 4)));
}

void test_header_is_little_endian() {
  uint8_t header[station::kHeaderSize];
  station::buildHeader(station::Status::Ok, 18432, header);
  const uint8_t expected[] = {0xA5, 0x5A, 0x00, 0x00, 0x48};
  TEST_ASSERT_EQUAL_MEMORY(expected, header, sizeof(expected));
}

void test_trailer_covers_status_to_payload() {
  uint8_t header[station::kHeaderSize];
  uint8_t trailer[station::kCrcSize];
  const uint8_t payload[] = {1, 2, 3};
  station::buildHeader(station::Status::Ok, sizeof(payload), header);
  station::buildTrailer(header, payload, sizeof(payload), trailer);

  const uint8_t covered[] = {0x00, 0x03, 0x00, 1, 2, 3};
  const uint32_t crc = station::crc32(covered, sizeof(covered));
  TEST_ASSERT_EQUAL_HEX8(crc & 0xFF, trailer[0]);
  TEST_ASSERT_EQUAL_HEX8(crc >> 24, trailer[3]);
}

station::Command feedLine(station::CommandReader &reader, const char *text) {
  station::Command command = station::Command::None;
  for (; *text != '\0'; text++) {
    command = reader.feed(*text);
  }
  return command;
}

void assertCommand(station::Command expected, station::Command actual) {
  TEST_ASSERT_EQUAL_INT(static_cast<int>(expected), static_cast<int>(actual));
}

void test_reads_commands() {
  station::CommandReader reader;
  assertCommand(station::Command::Ping, feedLine(reader, "PING\n"));
  assertCommand(station::Command::Capture, feedLine(reader, "CAPTURE\r\n"));
  assertCommand(station::Command::Abort, feedLine(reader, "ABORT\n"));
  assertCommand(station::Command::None, feedLine(reader, "\n"));
  assertCommand(station::Command::Unknown, feedLine(reader, "HELLO\n"));
  assertCommand(station::Command::Unknown, feedLine(reader, "CAPTURExxxxxxxx\n"));
  assertCommand(station::Command::Ping, feedLine(reader, "PING\n"));  // pulih
}

}  // namespace

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_crc_matches_zlib_check_value);
  RUN_TEST(test_header_is_little_endian);
  RUN_TEST(test_trailer_covers_status_to_payload);
  RUN_TEST(test_reads_commands);
  return UNITY_END();
}
