// Uji keputusan suara dan LCD dari respon server: pio test -e native

#include <GateResult.h>
#include <stdio.h>
#include <unity.h>

namespace {

void assertTrack(VoiceTrack expected, const GateDecision &decision) {
  TEST_ASSERT_EQUAL_INT(static_cast<int>(expected),
                        static_cast<int>(decision.track));
}

// Bentuk respon identify backend limen: data identify dari layanan
// fingerprint, ditambah objek attendance dari pencatatan absensi.
const char *kRecorded =
    "{\"data\":{\"success\":true,\"matched\":true,\"score\":88.5,"
    "\"externalUserId\":\"550e8400-e29b-41d4-a716-446655440000\","
    "\"fullName\":\"Siswa Contoh\",\"attendance\":{\"recorded\":true,"
    "\"duplicate\":false,\"status\":\"hadir\",\"date\":\"2026-12-29\","
    "\"checkInAt\":\"2026-12-29T00:52:00Z\",\"lateMinutes\":0,"
    "\"reason\":null}},\"meta\":{\"requestId\":\"req-1\"}}";

void test_recorded_check_in_plays_welcome() {
  const GateDecision decision = decideIdentifySound(200, kRecorded);
  assertTrack(VoiceTrack::Welcome, decision);
  TEST_ASSERT_EQUAL_STRING("Siswa Contoh", decision.displayLine1);
  TEST_ASSERT_EQUAL_STRING("Hadir", decision.displayLine2);
}

void test_late_check_in_shows_late_minutes_on_lcd() {
  const char *body =
      "{\"data\":{\"success\":true,\"matched\":true,"
      "\"fullName\":\"Siswa Terlambat Sekali\",\"attendance\":{"
      "\"recorded\":true,\"duplicate\":false,\"status\":\"terlambat\","
      "\"lateMinutes\":20,\"reason\":null}}}";
  const GateDecision decision = decideIdentifySound(200, body);
  assertTrack(VoiceTrack::Welcome, decision);
  // Nama dipotong menjadi 16 karakter LCD.
  TEST_ASSERT_EQUAL_STRING("Siswa Terlambat ", decision.displayLine1);
  TEST_ASSERT_EQUAL_STRING("Terlambat 20 mnt", decision.displayLine2);
}

void test_unknown_and_duplicate_lcd_text() {
  const GateDecision unknown = decideIdentifySound(
      200, "{\"data\":{\"matched\":false,\"attendance\":null}}");
  TEST_ASSERT_EQUAL_STRING("Tidak dikenal", unknown.displayLine1);
  TEST_ASSERT_EQUAL_STRING("Coba lagi", unknown.displayLine2);

  const GateDecision duplicate = decideIdentifySound(
      200,
      "{\"data\":{\"matched\":true,\"fullName\":\"Siswa Contoh\","
      "\"attendance\":{\"recorded\":false,\"duplicate\":true,"
      "\"reason\":\"ALREADY_RECORDED\"}}}");
  TEST_ASSERT_EQUAL_STRING("Siswa Contoh", duplicate.displayLine1);
  TEST_ASSERT_EQUAL_STRING("Sudah absen", duplicate.displayLine2);
}

void test_save_failed_lcd_text() {
  const GateDecision decision = decideIdentifySound(
      200,
      "{\"data\":{\"matched\":true,\"fullName\":\"Siswa Contoh\","
      "\"attendance\":{\"recorded\":false,\"duplicate\":false,"
      "\"reason\":\"SAVE_FAILED\"}}}");
  assertTrack(VoiceTrack::None, decision);
  TEST_ASSERT_EQUAL_STRING("Gagal tersimpan", decision.displayLine1);
  TEST_ASSERT_EQUAL_STRING("Coba lagi", decision.displayLine2);
}

void test_not_matched_plays_unknown_finger() {
  const char *body =
      "{\"data\":{\"success\":true,\"matched\":false,\"score\":12.0,"
      "\"candidateCount\":3,\"attendance\":null}}";
  assertTrack(VoiceTrack::UnknownFinger, decideIdentifySound(200, body));
}

void test_duplicate_plays_already_present() {
  const char *body =
      "{\"data\":{\"success\":true,\"matched\":true,\"attendance\":{"
      "\"recorded\":false,\"duplicate\":true,\"status\":\"hadir\","
      "\"reason\":\"ALREADY_RECORDED\"}}}";
  assertTrack(VoiceTrack::AlreadyPresentToday,
              decideIdentifySound(200, body));
}

void test_check_out_event_plays_goodbye() {
  const char *body =
      "{\"data\":{\"success\":true,\"matched\":true,\"attendance\":{"
      "\"recorded\":true,\"duplicate\":false,\"eventType\":\"check_out\","
      "\"checkOutAt\":\"2026-12-29T08:05:00Z\",\"reason\":null}}}";
  assertTrack(VoiceTrack::Goodbye, decideIdentifySound(200, body));
}

void test_check_out_at_recorded_plays_goodbye() {
  const char *body =
      "{\"data\":{\"success\":true,\"matched\":true,\"attendance\":{"
      "\"recorded\":true,\"duplicate\":false,"
      "\"checkOutAt\":\"2026-12-29T08:05:00Z\",\"reason\":null}}}";
  assertTrack(VoiceTrack::Goodbye, decideIdentifySound(200, body));
}

void test_after_cutoff_is_not_treated_as_check_out() {
  // Server hanya mencatat event setelah jam tutup, bukan check_out,
  // jadi firmware tidak boleh memutar "absen berhasil, sampai jumpa".
  const char *body =
      "{\"data\":{\"success\":true,\"matched\":true,\"attendance\":{"
      "\"recorded\":false,\"duplicate\":false,\"checkInAt\":null,"
      "\"reason\":\"AFTER_CUTOFF\"}}}";
  assertTrack(VoiceTrack::None, decideIdentifySound(200, body));
}

void test_unrecorded_reasons_play_nothing() {
  const char *reasons[] = {"SAVE_FAILED", "DISABLED", "NOT_STUDENT",
                           "USER_INACTIVE", "NON_SCHOOL_DAY"};
  for (const char *reason : reasons) {
    char body[256];
    snprintf(body, sizeof(body),
             "{\"data\":{\"success\":true,\"matched\":true,"
             "\"attendance\":{\"recorded\":false,\"duplicate\":false,"
             "\"reason\":\"%s\"}}}",
             reason);
    assertTrack(VoiceTrack::None, decideIdentifySound(200, body));
  }
}

void test_matched_without_attendance_plays_nothing() {
  const char *body =
      "{\"data\":{\"success\":true,\"matched\":true,\"attendance\":null}}";
  assertTrack(VoiceTrack::None, decideIdentifySound(200, body));
}

void test_server_error_plays_nothing() {
  assertTrack(VoiceTrack::None, decideIdentifySound(500, kRecorded));
  assertTrack(VoiceTrack::None, decideIdentifySound(0, ""));
  assertTrack(VoiceTrack::None, decideIdentifySound(200, ""));
  assertTrack(VoiceTrack::None, decideIdentifySound(200, nullptr));
}

void test_enroll_success_plays_registration_success() {
  const char *body =
      "{\"success\":true,\"subjectId\":1,\"fingerprintId\":2,"
      "\"externalUserId\":\"550e8400-e29b-41d4-a716-446655440000\","
      "\"templateSize\":1234}";
  assertTrack(VoiceTrack::EnrollmentSuccess, decideEnrollSound(200, body));
}

void test_enroll_failure_plays_nothing() {
  assertTrack(VoiceTrack::None,
              decideEnrollSound(401, "{\"success\":false}"));
  assertTrack(VoiceTrack::None,
              decideEnrollSound(200, "{\"success\":false}"));
  assertTrack(VoiceTrack::None, decideEnrollSound(0, ""));
}

}  // namespace

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_recorded_check_in_plays_welcome);
  RUN_TEST(test_late_check_in_shows_late_minutes_on_lcd);
  RUN_TEST(test_unknown_and_duplicate_lcd_text);
  RUN_TEST(test_save_failed_lcd_text);
  RUN_TEST(test_not_matched_plays_unknown_finger);
  RUN_TEST(test_duplicate_plays_already_present);
  RUN_TEST(test_check_out_event_plays_goodbye);
  RUN_TEST(test_check_out_at_recorded_plays_goodbye);
  RUN_TEST(test_after_cutoff_is_not_treated_as_check_out);
  RUN_TEST(test_unrecorded_reasons_play_nothing);
  RUN_TEST(test_matched_without_attendance_plays_nothing);
  RUN_TEST(test_server_error_plays_nothing);
  RUN_TEST(test_enroll_success_plays_registration_success);
  RUN_TEST(test_enroll_failure_plays_nothing);
  return UNITY_END();
}
