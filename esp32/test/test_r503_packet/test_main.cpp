// Uji protokol R503 di komputer: pio test -e native

#include <R503Packet.h>
#include <string.h>
#include <unity.h>

namespace {

class ArraySource : public r503::ByteSource {
 public:
  ArraySource(const uint8_t *data, size_t size) : data_(data), size_(size) {}

  bool read(uint8_t &byte) override {
    if (position_ >= size_) {
      return false;  // meniru batas waktu
    }
    byte = data_[position_++];
    return true;
  }

 private:
  const uint8_t *data_;
  size_t size_;
  size_t position_ = 0;
};

template <size_t N>
r503::ReadStatus read(const uint8_t (&bytes)[N], r503::Packet &packet) {
  ArraySource source(bytes, N);
  return r503::readPacket(source, packet);
}

void assertStatus(r503::ReadStatus expected, r503::ReadStatus actual) {
  TEST_ASSERT_EQUAL_INT(static_cast<int>(expected), static_cast<int>(actual));
}

void test_builds_set_baud_command() {
  const uint8_t params[] = {4, 12};  // register baud = 12 x 9600
  const uint8_t expected[] = {0xEF, 0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0x01,
                              0x00, 0x05, 0x0E, 0x04, 0x0C, 0x00, 0x24};
  uint8_t packet[r503::kMaxCommandPacketSize];
  const size_t size =
      r503::buildCommandPacket(r503::Command::SetSysPara, params, sizeof(params), packet);
  TEST_ASSERT_EQUAL_UINT(sizeof(expected), size);
  TEST_ASSERT_EQUAL_MEMORY(expected, packet, sizeof(expected));
}

void test_builds_get_image_command() {
  const uint8_t expected[] = {0xEF, 0x01, 0xFF, 0xFF, 0xFF, 0xFF,
                              0x01, 0x00, 0x03, 0x01, 0x00, 0x05};
  uint8_t packet[r503::kCommandPacketSize];
  r503::buildCommandPacket(r503::Command::GetImage, packet);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, packet, sizeof(expected));
}

void test_builds_up_image_command() {
  const uint8_t expected[] = {0xEF, 0x01, 0xFF, 0xFF, 0xFF, 0xFF,
                              0x01, 0x00, 0x03, 0x0A, 0x00, 0x0E};
  uint8_t packet[r503::kCommandPacketSize];
  r503::buildCommandPacket(r503::Command::UpImage, packet);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, packet, sizeof(expected));
}

void test_reads_ack_packet() {
  const uint8_t bytes[] = {0xEF, 0x01, 0xFF, 0xFF, 0xFF, 0xFF,
                           0x07, 0x00, 0x03, 0x00, 0x00, 0x0A};
  r503::Packet packet;
  assertStatus(r503::ReadStatus::Ok, read(bytes, packet));
  TEST_ASSERT_TRUE(packet.id == r503::PacketId::Ack);
  TEST_ASSERT_EQUAL_UINT(1, packet.length);
  TEST_ASSERT_EQUAL_HEX8(r503::kConfirmOk, packet.payload[0]);
}

void test_skips_noise_before_header() {
  const uint8_t bytes[] = {0x00, 0xEF, 0x55, 0xEF, 0xEF, 0x01, 0xFF, 0xFF,
                           0xFF, 0xFF, 0x07, 0x00, 0x03, 0x02, 0x00, 0x0C};
  r503::Packet packet;
  assertStatus(r503::ReadStatus::Ok, read(bytes, packet));
  TEST_ASSERT_EQUAL_HEX8(r503::kConfirmNoFinger, packet.payload[0]);
}

void test_rejects_wrong_checksum() {
  const uint8_t bytes[] = {0xEF, 0x01, 0xFF, 0xFF, 0xFF, 0xFF,
                           0x07, 0x00, 0x03, 0x00, 0x00, 0x0B};
  r503::Packet packet;
  assertStatus(r503::ReadStatus::BadChecksum, read(bytes, packet));
}

void test_times_out_on_truncated_packet() {
  const uint8_t bytes[] = {0xEF, 0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0x07, 0x00, 0x03, 0x00};
  r503::Packet packet;
  assertStatus(r503::ReadStatus::Timeout, read(bytes, packet));
}

void test_rejects_wrong_address() {
  const uint8_t bytes[] = {0xEF, 0x01, 0xFF, 0xFF, 0x00, 0xFF};
  r503::Packet packet;
  assertStatus(r503::ReadStatus::BadAddress, read(bytes, packet));
}

void test_rejects_impossible_length() {
  const uint8_t tooShort[] = {0xEF, 0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0x07, 0x00, 0x01};
  const uint8_t tooLong[] = {0xEF, 0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0x02, 0x01, 0x03};
  r503::Packet packet;
  assertStatus(r503::ReadStatus::BadLength, read(tooShort, packet));
  assertStatus(r503::ReadStatus::BadLength, read(tooLong, packet));
}

void test_reads_full_data_packet() {
  uint8_t bytes[9 + r503::kMaxPayload + 2] = {0xEF, 0x01, 0xFF, 0xFF, 0xFF,
                                              0xFF, 0x02, 0x01, 0x02};
  memset(bytes + 9, 0xFF, r503::kMaxPayload);
  const uint16_t checksum = 0x02 + 0x01 + 0x02 + 0xFF * r503::kMaxPayload;
  bytes[9 + r503::kMaxPayload] = checksum >> 8;
  bytes[10 + r503::kMaxPayload] = checksum & 0xFF;

  r503::Packet packet;
  assertStatus(r503::ReadStatus::Ok, read(bytes, packet));
  TEST_ASSERT_EQUAL_UINT(r503::kMaxPayload, packet.length);
}

}  // namespace

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_builds_get_image_command);
  RUN_TEST(test_builds_set_baud_command);
  RUN_TEST(test_builds_up_image_command);
  RUN_TEST(test_reads_ack_packet);
  RUN_TEST(test_skips_noise_before_header);
  RUN_TEST(test_rejects_wrong_checksum);
  RUN_TEST(test_times_out_on_truncated_packet);
  RUN_TEST(test_rejects_wrong_address);
  RUN_TEST(test_rejects_impossible_length);
  RUN_TEST(test_reads_full_data_packet);
  return UNITY_END();
}
