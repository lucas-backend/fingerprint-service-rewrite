// Uji protokol dan sesi stasiun registrasi: pio test -e native

#include <StationProtocol.h>
#include <StationSession.h>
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

// Perangkat tiruan: waktu maju hanya lewat wait(), perintah datang pada waktunya.
class FakePorts : public station::Ports {
 public:
  struct Scheduled {
    uint32_t atMs;
    station::Command command;
  };

  uint32_t now = 0;
  Scheduled queue[4] = {};
  int queued = 0;
  int taken = 0;
  uint32_t fingerFromMs = 0;
  uint32_t fingerUntilMs = 0xFFFFFFFFu;
  uint32_t downloadMs = 0;
  int images = 0;
  int frames = 0;
  station::Status lastStatus = station::Status::Ok;
  station::Prompt lastPrompt = station::Prompt::Waiting;

  void send(station::Command command, uint32_t atMs = 0) { queue[queued++] = {atMs, command}; }

  uint32_t nowMs() override { return now; }
  void wait(uint32_t ms) override { now += ms; }
  station::Command readCommand() override {
    if (taken < queued && queue[taken].atMs <= now) {
      return queue[taken++].command;
    }
    return station::Command::None;
  }
  SensorStatus captureFinger() override {
    return now >= fingerFromMs && now < fingerUntilMs ? SensorStatus::Ok : SensorStatus::NoFinger;
  }
  SensorStatus downloadImage() override {
    now += downloadMs;
    return SensorStatus::Ok;
  }
  void sendFrame(station::Status status, bool withImage) override {
    frames++;
    images += withImage ? 1 : 0;
    lastStatus = status;
  }
  void show(station::Prompt prompt) override { lastPrompt = prompt; }
};

constexpr station::Timing kTiming = {15000, 100, 100, 10000};

void test_capture_enters_mode_and_idle_leaves_it() {
  FakePorts ports;
  station::Session session(ports, kTiming);
  ports.send(station::Command::Capture);
  TEST_ASSERT_FALSE(session.poll());
  TEST_ASSERT_TRUE(session.active());
  TEST_ASSERT_EQUAL_INT(1, ports.images);

  ports.now += kTiming.idleMs - 1;
  TEST_ASSERT_FALSE(session.poll());
  ports.now += 1;
  TEST_ASSERT_TRUE(session.poll());
  TEST_ASSERT_FALSE(session.active());
}

void test_abort_while_waiting_sends_nothing() {
  FakePorts ports;
  ports.fingerFromMs = 0xFFFFFFFFu;
  station::Session session(ports, kTiming);
  ports.send(station::Command::Capture);
  ports.send(station::Command::Abort, 500);
  TEST_ASSERT_TRUE(session.poll());
  TEST_ASSERT_FALSE(session.active());
  TEST_ASSERT_EQUAL_INT(0, ports.frames);
}

void test_abort_during_download_sends_nothing() {
  FakePorts ports;
  ports.downloadMs = 3500;
  station::Session session(ports, kTiming);
  ports.send(station::Command::Capture);
  ports.send(station::Command::Abort, 1000);
  TEST_ASSERT_TRUE(session.poll());
  TEST_ASSERT_EQUAL_INT(0, ports.frames);
}

void test_next_sample_needs_the_finger_lifted() {
  FakePorts ports;
  station::Session session(ports, kTiming);
  ports.send(station::Command::Capture);
  session.poll();
  ports.send(station::Command::Capture);  // jari tidak pernah diangkat
  session.poll();
  TEST_ASSERT_EQUAL_INT(1, ports.images);
  TEST_ASSERT_EQUAL_INT(2, ports.frames);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(station::Status::NoFinger),
                        static_cast<int>(ports.lastStatus));
}

void test_abort_between_samples_and_ping() {
  FakePorts ports;
  station::Session session(ports, kTiming);
  ports.send(station::Command::Ping);
  TEST_ASSERT_FALSE(session.poll());
  TEST_ASSERT_FALSE(session.active());  // PING saja tidak masuk mode registrasi

  ports.send(station::Command::Capture);
  session.poll();
  ports.fingerUntilMs = ports.now;  // jari diangkat
  TEST_ASSERT_FALSE(session.poll());
  TEST_ASSERT_EQUAL_INT(static_cast<int>(station::Prompt::Waiting),
                        static_cast<int>(ports.lastPrompt));
  ports.send(station::Command::Abort);
  TEST_ASSERT_TRUE(session.poll());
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
  RUN_TEST(test_capture_enters_mode_and_idle_leaves_it);
  RUN_TEST(test_abort_while_waiting_sends_nothing);
  RUN_TEST(test_abort_during_download_sends_nothing);
  RUN_TEST(test_next_sample_needs_the_finger_lifted);
  RUN_TEST(test_abort_between_samples_and_ping);
  return UNITY_END();
}
