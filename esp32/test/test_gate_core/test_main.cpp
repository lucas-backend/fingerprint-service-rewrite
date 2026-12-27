// Uji alur gerbang, teks LCD, dan pembacaan balasan server: pio test -e native

#include <Feedback.h>
#include <GateController.h>
#include <IdentifyResult.h>
#include <LcdText.h>
#include <string.h>
#include <unity.h>

namespace {

constexpr GateTiming kTiming = {200, 2000, 100, 3000};

class FakePorts : public GatePorts {
 public:
  uint32_t now = 1000;
  SensorStatus finger = SensorStatus::NoFinger;
  SensorStatus download = SensorStatus::Ok;
  bool isOnline = true;
  ScanResult reply;
  int identifyCalls = 0;
  int sounds = 0;
  GateEvent last = GateEvent::Booting;
  char detail[64] = "";

  uint32_t nowMs() override { return now; }
  void wait(uint32_t ms) override { now += ms; }
  SensorStatus captureFinger() override { return finger; }
  SensorStatus downloadImage() override { return download; }
  bool online() override { return isOnline; }
  ScanResult identify() override {
    identifyCalls++;
    return reply;
  }
  void show(GateEvent event, const char *text, bool withSound) override {
    last = event;
    strncpy(detail, text, sizeof(detail) - 1);
    if (withSound && feedbackFor(event).track != 0) {
      sounds++;
    }
  }
};

// Menjalankan gerbang selama `ms` waktu tiruan.
void run(GateController &gate, FakePorts &ports, uint32_t ms) {
  for (uint32_t elapsed = 0; elapsed < ms; elapsed += 50) {
    gate.tick();
    ports.now += 50;
  }
}

void assertEvent(GateEvent expected, GateEvent actual) {
  TEST_ASSERT_EQUAL_INT(static_cast<int>(expected), static_cast<int>(actual));
}

FakePorts matchedPorts() {
  FakePorts ports;
  ports.reply.outcome = ScanResult::Outcome::Matched;
  strcpy(ports.reply.fullName, "Budi");
  return ports;
}

void test_idle_shows_ready() {
  FakePorts ports;
  GateController gate(ports, kTiming);
  run(gate, ports, 1000);
  assertEvent(GateEvent::Ready, ports.last);
  TEST_ASSERT_EQUAL_INT(0, ports.sounds);
}

void test_finger_held_is_scanned_once_and_name_is_cleared() {
  FakePorts ports = matchedPorts();
  GateController gate(ports, kTiming);
  ports.finger = SensorStatus::Ok;
  run(gate, ports, 500);
  assertEvent(GateEvent::Matched, ports.last);
  TEST_ASSERT_EQUAL_STRING("Budi", ports.detail);

  run(gate, ports, 10000);
  TEST_ASSERT_EQUAL_INT(1, ports.identifyCalls);
  assertEvent(GateEvent::LiftFinger, ports.last);
  TEST_ASSERT_EQUAL_STRING("", ports.detail);
  TEST_ASSERT_EQUAL_INT(2, ports.sounds);  // membaca + dikenali, tidak berulang
}

void test_next_finger_is_scanned_after_removal() {
  FakePorts ports = matchedPorts();
  GateController gate(ports, kTiming);
  ports.finger = SensorStatus::Ok;
  run(gate, ports, 500);
  ports.finger = SensorStatus::NoFinger;
  run(gate, ports, 600);
  ports.finger = SensorStatus::Ok;
  run(gate, ports, 400);
  TEST_ASSERT_EQUAL_INT(2, ports.identifyCalls);
}

void test_brief_lift_does_not_rescan() {
  FakePorts ports = matchedPorts();
  GateController gate(ports, kTiming);
  ports.finger = SensorStatus::Ok;
  run(gate, ports, 500);
  ports.finger = SensorStatus::NoFinger;
  run(gate, ports, 150);  // paling banyak satu pembacaan kosong
  ports.finger = SensorStatus::Ok;
  run(gate, ports, 1000);
  TEST_ASSERT_EQUAL_INT(1, ports.identifyCalls);
}

void test_returns_to_ready_after_hold() {
  FakePorts ports = matchedPorts();
  GateController gate(ports, kTiming);
  ports.finger = SensorStatus::Ok;
  run(gate, ports, 500);
  ports.finger = SensorStatus::NoFinger;
  run(gate, ports, 1000);
  assertEvent(GateEvent::Matched, ports.last);  // nama masih tampil
  run(gate, ports, 3000);
  assertEvent(GateEvent::Ready, ports.last);
}

void test_broken_image_is_not_sent() {
  FakePorts ports = matchedPorts();
  GateController gate(ports, kTiming);
  ports.finger = SensorStatus::Ok;
  ports.download = SensorStatus::WrongImageSize;
  run(gate, ports, 500);
  TEST_ASSERT_EQUAL_INT(0, ports.identifyCalls);
  assertEvent(GateEvent::ReadFailed, ports.last);
}

void test_offline_scan_is_not_sent() {
  FakePorts ports = matchedPorts();
  GateController gate(ports, kTiming);
  ports.isOnline = false;
  run(gate, ports, 500);
  assertEvent(GateEvent::NetworkDown, ports.last);
  TEST_ASSERT_EQUAL_INT(0, ports.sounds);  // diam saat tidak ada jari
  ports.finger = SensorStatus::Ok;
  run(gate, ports, 500);
  TEST_ASSERT_EQUAL_INT(1, ports.sounds);
  TEST_ASSERT_EQUAL_INT(0, ports.identifyCalls);
}

void test_sensor_failure_and_recovery() {
  FakePorts ports;
  GateController gate(ports, kTiming);
  ports.finger = SensorStatus::NoResponse;
  run(gate, ports, 10000);
  assertEvent(GateEvent::SensorFailed, ports.last);
  TEST_ASSERT_EQUAL_INT(1, ports.sounds);
  ports.finger = SensorStatus::NoFinger;
  run(gate, ports, 2500);
  assertEvent(GateEvent::Ready, ports.last);
}

void test_works_across_millis_rollover() {
  FakePorts ports = matchedPorts();
  ports.now = 0xFFFFFF00u;
  GateController gate(ports, kTiming);
  gate.tick();
  ports.finger = SensorStatus::Ok;
  run(gate, ports, 1000);
  TEST_ASSERT_EQUAL_INT(1, ports.identifyCalls);
}

void assertOutcome(ScanResult::Outcome expected, int status, const char *body) {
  TEST_ASSERT_EQUAL_INT(static_cast<int>(expected),
                        static_cast<int>(parseIdentifyResult(status, body).outcome));
}

void test_parses_server_replies() {
  const ScanResult matched = parseIdentifyResult(
      200, "{\"data\":{\"matched\":true,\"fullName\":\"Ni Made Ayu\",\"score\":88.1},\"meta\":{}}");
  TEST_ASSERT_EQUAL_STRING("Ni Made Ayu", matched.fullName);
  assertOutcome(ScanResult::Outcome::NotMatched, 200, "{\"data\":{\"matched\":false}}");
  assertOutcome(ScanResult::Outcome::ServerError, 200, "<html>");
  assertOutcome(ScanResult::Outcome::ServerError, 200, "{\"data\":{}}");
  assertOutcome(ScanResult::Outcome::DeviceRejected, 401, "");
  assertOutcome(ScanResult::Outcome::ServerError, 502, "{\"error\":{}}");
  assertOutcome(ScanResult::Outcome::ServerError, 429, "");
  assertOutcome(ScanResult::Outcome::NetworkDown, -1, "");
  assertOutcome(ScanResult::Outcome::ServerError, -11, "");
}

void test_long_name_is_not_cut_inside_a_character() {
  char body[200] = "{\"data\":{\"matched\":true,\"fullName\":\"";
  for (int i = 0; i < 40; i++) {
    strcat(body, "\xC3\xA9");
  }
  strcat(body, "\"}}");
  TEST_ASSERT_EQUAL_UINT(62, strlen(parseIdentifyResult(200, body).fullName));
}

void assertLine(const char *expected, const char *input) {
  char line[kLcdColumns + 1];
  formatLcdLine(input, line);
  TEST_ASSERT_EQUAL_STRING(expected, line);
}

void test_formats_lcd_lines() {
  assertLine("Budi            ", "Budi");
  assertLine("I Made Dipa Rama", "I Made Dipa Rama Artike");
  assertLine("Jose D'Arc ?    ", "Jos\xC3\xA9 D\xE2\x80\x99" "Arc \xE4\xB8\xAD");
  assertLine("?               ", "\xC3");
}

void test_all_fixed_texts_fit_the_screen() {
  for (int i = 0; i <= static_cast<int>(GateEvent::LiftFinger); i++) {
    const Feedback feedback = feedbackFor(static_cast<GateEvent>(i));
    TEST_ASSERT_TRUE(strlen(feedback.line1) <= kLcdColumns);
    TEST_ASSERT_TRUE(feedback.line2 == nullptr || strlen(feedback.line2) <= kLcdColumns);
  }
}

}  // namespace

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_idle_shows_ready);
  RUN_TEST(test_finger_held_is_scanned_once_and_name_is_cleared);
  RUN_TEST(test_next_finger_is_scanned_after_removal);
  RUN_TEST(test_brief_lift_does_not_rescan);
  RUN_TEST(test_returns_to_ready_after_hold);
  RUN_TEST(test_broken_image_is_not_sent);
  RUN_TEST(test_offline_scan_is_not_sent);
  RUN_TEST(test_sensor_failure_and_recovery);
  RUN_TEST(test_works_across_millis_rollover);
  RUN_TEST(test_parses_server_replies);
  RUN_TEST(test_long_name_is_not_cut_inside_a_character);
  RUN_TEST(test_formats_lcd_lines);
  RUN_TEST(test_all_fixed_texts_fit_the_screen);
  return UNITY_END();
}
