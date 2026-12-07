// Testes do interpretador (pio test -e native). Cobrem as tabelas da seção 5 do architecture.md.
#include <protocol.h>
#include <string.h>
#include <unity.h>

void setUp() {}
void tearDown() {}

static Command cmd;

static void assertOk(const char* line, CommandType type, int value) {
  TEST_ASSERT_EQUAL_INT_MESSAGE((int)ParseError::None, (int)parseCommand(line, cmd), line);
  TEST_ASSERT_EQUAL_INT_MESSAGE((int)type, (int)cmd.type, line);
  TEST_ASSERT_EQUAL_INT_MESSAGE(value, cmd.value, line);
}

static void assertErr(const char* line, ParseError expected) {
  TEST_ASSERT_EQUAL_INT_MESSAGE((int)expected, (int)parseCommand(line, cmd), line);
}

// Alimenta o LineReader com o texto todo e devolve o status do último byte
static LineStatus feedAll(LineReader& r, const char* text) {
  LineStatus st = LineStatus::Pending;
  for (const char* p = text; *p; p++) st = r.feed(*p);
  return st;
}

// ---- comandos válidos ----

void test_ping_status() {
  assertOk("PING", CommandType::Ping, 0);
  assertOk("STATUS", CommandType::Status, 0);
}

void test_shot_usb() {
  assertOk("SHOT:CLICK", CommandType::ShotClick, 0);
  assertOk("USB:ON", CommandType::UsbOn, 0);
  assertOk("USB:OFF", CommandType::UsbOff, 0);
}

void test_zoom_default_and_value() {
  assertOk("ZOOM:IN", CommandType::ZoomIn, 500);
  assertOk("ZOOM:OUT", CommandType::ZoomOut, 500);
  assertOk("ZOOM:IN:1200", CommandType::ZoomIn, 1200);
  assertOk("ZOOM:OUT:300", CommandType::ZoomOut, 300);
  assertOk("ZOOM:HOME", CommandType::ZoomHome, 0);
}

void test_zoom_range_limits() {
  assertOk("ZOOM:IN:50", CommandType::ZoomIn, 50);
  assertOk("ZOOM:OUT:5000", CommandType::ZoomOut, 5000);
  assertErr("ZOOM:IN:49", ParseError::Value);
  assertErr("ZOOM:OUT:5001", ParseError::Value);
  assertErr("ZOOM:IN:0", ParseError::Value);
  assertErr("ZOOM:IN:99999999", ParseError::Value);
}

void test_case_and_whitespace() {
  assertOk("ping", CommandType::Ping, 0);
  assertOk("Zoom:In:700", CommandType::ZoomIn, 700);
  assertOk("usb:off\r", CommandType::UsbOff, 0);
  assertOk("  SHOT:CLICK  ", CommandType::ShotClick, 0);
  assertOk("status\r\n", CommandType::Status, 0);
}

// ---- erros ----

void test_error_format() {
  assertErr("ZOOM:", ParseError::Format);
  assertErr(":IN", ParseError::Format);
  assertErr("ZOOM::500", ParseError::Format);
  assertErr("ZOOM:IN:500:1", ParseError::Format);
  assertErr("A:B:C:D", ParseError::Format);
  assertErr("ZOOM", ParseError::Format);
  assertErr("USB", ParseError::Format);
  assertErr("PING:X", ParseError::Format);
  assertErr("STATUS:ALL", ParseError::Format);
}

void test_error_target() {
  assertErr("FOO", ParseError::Target);
  assertErr("FOO:BAR", ParseError::Target);
  assertErr("LED:ON", ParseError::Target);
}

void test_error_action() {
  assertErr("ZOOM:SIDE", ParseError::Action);
  assertErr("ZOOM:RESET", ParseError::Action);  // comando antigo, deixou de existir
  assertErr("SHOT:PRESS", ParseError::Action);
  assertErr("USB:TOGGLE", ParseError::Action);
}

void test_error_value() {
  assertErr("ZOOM:IN:abc", ParseError::Value);
  assertErr("ZOOM:IN:-5", ParseError::Value);
  assertErr("ZOOM:IN:5a", ParseError::Value);
  assertErr("ZOOM:IN:500.0", ParseError::Value);
  assertErr("ZOOM:IN: 500", ParseError::Value);
  assertErr("ZOOM:HOME:100", ParseError::Value);
  assertErr("SHOT:CLICK:1", ParseError::Value);
  assertErr("USB:ON:5", ParseError::Value);
}

void test_empty_line_is_ignored() {
  assertErr("", ParseError::Empty);
  assertErr("   ", ParseError::Empty);
  assertErr("\r", ParseError::Empty);
}

void test_parse_rejects_line_over_64() {
  char line[66];
  memset(line, 'A', 65);
  line[65] = '\0';
  assertErr(line, ParseError::Format);
}

void test_error_text() {
  TEST_ASSERT_EQUAL_STRING("ERRO FORMATO", errorText(ParseError::Format));
  TEST_ASSERT_EQUAL_STRING("ERRO ALVO", errorText(ParseError::Target));
  TEST_ASSERT_EQUAL_STRING("ERRO ACAO", errorText(ParseError::Action));
  TEST_ASSERT_EQUAL_STRING("ERRO VALOR", errorText(ParseError::Value));
}

// ---- estimativa do zoom ----

void test_zoom_accumulate() {
  int z = 0;
  z = zoomAccumulate(z, CommandType::ZoomIn, 500);
  TEST_ASSERT_EQUAL_INT(500, z);
  z = zoomAccumulate(z, CommandType::ZoomIn, 300);
  TEST_ASSERT_EQUAL_INT(800, z);
  z = zoomAccumulate(z, CommandType::ZoomOut, 200);
  TEST_ASSERT_EQUAL_INT(600, z);
  z = zoomAccumulate(z, CommandType::ZoomOut, 5000);
  TEST_ASSERT_EQUAL_INT(0, z);  // piso em 0
  z = zoomAccumulate(1234, CommandType::ZoomHome, 0);
  TEST_ASSERT_EQUAL_INT(0, z);
  z = zoomAccumulate(700, CommandType::UsbOn, 0);
  TEST_ASSERT_EQUAL_INT(700, z);
}

// ---- leitor de linha ----

void test_reader_lf_and_crlf() {
  LineReader r;
  TEST_ASSERT_EQUAL_INT((int)LineStatus::Ready, (int)feedAll(r, "PING\n"));
  TEST_ASSERT_EQUAL_STRING("PING", r.line());

  TEST_ASSERT_EQUAL_INT((int)LineStatus::Ready, (int)feedAll(r, "USB:ON\r"));
  TEST_ASSERT_EQUAL_STRING("USB:ON", r.line());
  // o \n que sobra do \r\n vira linha vazia, que o parse ignora
  TEST_ASSERT_EQUAL_INT((int)LineStatus::Ready, (int)r.feed('\n'));
  assertErr(r.line(), ParseError::Empty);
}

void test_reader_64_accepted() {
  LineReader r;
  char line[66];
  memset(line, 'X', 64);
  line[64] = '\n';
  line[65] = '\0';
  TEST_ASSERT_EQUAL_INT((int)LineStatus::Ready, (int)feedAll(r, line));
  TEST_ASSERT_EQUAL_size_t(64, strlen(r.line()));
}

void test_reader_65_overflow_then_recovers() {
  LineReader r;
  char line[80];
  memset(line, 'X', 70);
  line[70] = '\n';
  line[71] = '\0';
  TEST_ASSERT_EQUAL_INT((int)LineStatus::Overflow, (int)feedAll(r, line));
  // a linha seguinte é lida normalmente
  TEST_ASSERT_EQUAL_INT((int)LineStatus::Ready, (int)feedAll(r, "STATUS\n"));
  TEST_ASSERT_EQUAL_STRING("STATUS", r.line());
}

void test_reader_overflow_crlf_gives_single_error() {
  LineReader r;
  char line[80];
  memset(line, 'X', 70);
  line[70] = '\0';
  feedAll(r, line);
  TEST_ASSERT_EQUAL_INT((int)LineStatus::Overflow, (int)r.feed('\r'));
  TEST_ASSERT_EQUAL_INT((int)LineStatus::Ready, (int)r.feed('\n'));
  assertErr(r.line(), ParseError::Empty);  // não gera segunda resposta
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_ping_status);
  RUN_TEST(test_shot_usb);
  RUN_TEST(test_zoom_default_and_value);
  RUN_TEST(test_zoom_range_limits);
  RUN_TEST(test_case_and_whitespace);
  RUN_TEST(test_error_format);
  RUN_TEST(test_error_target);
  RUN_TEST(test_error_action);
  RUN_TEST(test_error_value);
  RUN_TEST(test_empty_line_is_ignored);
  RUN_TEST(test_parse_rejects_line_over_64);
  RUN_TEST(test_error_text);
  RUN_TEST(test_zoom_accumulate);
  RUN_TEST(test_reader_lf_and_crlf);
  RUN_TEST(test_reader_64_accepted);
  RUN_TEST(test_reader_65_overflow_then_recovers);
  RUN_TEST(test_reader_overflow_crlf_gives_single_error);
  return UNITY_END();
}
