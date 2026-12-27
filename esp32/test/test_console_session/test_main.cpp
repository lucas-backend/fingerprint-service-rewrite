// Uji konsol WiFi (password dan penyusunan baris): pio test -e native

#include <ConsoleSession.h>
#include <string.h>
#include <unity.h>

namespace {

using Event = ConsoleSession::Event;

Event type(ConsoleSession &session, const char *text) {
  Event last = Event::None;
  for (; *text != '\0'; text++) {
    const Event event = session.feed(static_cast<uint8_t>(*text));
    if (event != Event::None) {
      last = event;
    }
  }
  return last;
}

void test_correct_password_then_command() {
  ConsoleSession session("rahasia123");
  TEST_ASSERT_TRUE(type(session, "rahasia123\r\n") == Event::Accepted);
  TEST_ASSERT_TRUE(session.authenticated());
  TEST_ASSERT_TRUE(type(session, "status\r\n") == Event::Command);
  TEST_ASSERT_EQUAL_STRING("status", session.line());
}

void test_nothing_runs_before_login() {
  ConsoleSession session("rahasia123");
  TEST_ASSERT_TRUE(type(session, "restart\n") == Event::Rejected);
  TEST_ASSERT_FALSE(session.authenticated());
}

void test_locks_after_three_failures_even_across_connections() {
  ConsoleSession session("rahasia123");
  TEST_ASSERT_TRUE(type(session, "a\n") == Event::Rejected);
  session.reset();
  TEST_ASSERT_TRUE(type(session, "b\n") == Event::Rejected);
  session.reset();
  TEST_ASSERT_TRUE(type(session, "c\n") == Event::Locked);
}

void test_password_must_match_exactly() {
  ConsoleSession session("rahasia123");
  TEST_ASSERT_TRUE(type(session, "rahasia12\n") == Event::Rejected);
  TEST_ASSERT_TRUE(type(session, "rahasia1234\n") == Event::Rejected);
}

void test_overlong_line_is_not_truncated_into_a_match() {
  char password[ConsoleSession::kMaxLine + 1];
  memset(password, 'x', ConsoleSession::kMaxLine);
  password[ConsoleSession::kMaxLine] = '\0';
  ConsoleSession session(password);
  type(session, password);
  TEST_ASSERT_TRUE(type(session, "extra\n") == Event::Rejected);
}

void test_telnet_negotiation_is_ignored() {
  ConsoleSession session("rahasia123");
  const uint8_t negotiation[] = {255, 251, 31, 255, 253, 3, 255, 250, 31, 0, 80, 0, 24, 255, 240};
  for (size_t i = 0; i < sizeof(negotiation); i++) {
    TEST_ASSERT_TRUE(session.feed(negotiation[i]) == Event::None);
  }
  TEST_ASSERT_TRUE(type(session, "rahasia123\r") == Event::Accepted);
}

void test_backspace_edits_the_line() {
  ConsoleSession session("rahasia123");
  TEST_ASSERT_TRUE(type(session, "rahasiax\b123\n") == Event::Accepted);
}

}  // namespace

void setUp() {}
void tearDown() {}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_correct_password_then_command);
  RUN_TEST(test_nothing_runs_before_login);
  RUN_TEST(test_locks_after_three_failures_even_across_connections);
  RUN_TEST(test_password_must_match_exactly);
  RUN_TEST(test_overlong_line_is_not_truncated_into_a_match);
  RUN_TEST(test_telnet_negotiation_is_ignored);
  RUN_TEST(test_backspace_edits_the_line);
  UNITY_END();
  return 0;
}
