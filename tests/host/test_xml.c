#include "test.h"
#include "../../libgamestream/errors.h"
#include "../../libgamestream/set_error.h"
#include "../../libgamestream/xml.h"

static PAPP_LIST parse(const char *xml) {
  PAPP_LIST list = NULL;
  CHECK_INT(xml_applist((char *) xml, strlen(xml), &list), 0);
  return list;
}

static void test_order_of_host(void) {
  PAPP_LIST list = parse("<root><App><AppTitle>Desktop</AppTitle><ID>1</ID></App>"
                         "<App><AppTitle>Steam Big Picture</AppTitle><ID>2</ID></App></root>");
  CHECK_STR(list->name, "Desktop");
  CHECK_INT(list->id, 1);
  CHECK_STR(list->next->name, "Steam Big Picture");
  CHECK_INT(list->next->id, 2);
  CHECK(list->next->next == NULL);
  xml_applist_free(list);
}

static void test_title_last(void) {
  PAPP_LIST list = parse("<root><App><ID>1</ID><AppTitle>Jogo &amp; Música</AppTitle></App></root>");
  CHECK_STR(list->name, "Jogo & Música");
  xml_applist_free(list);
}

static void test_empty_values(void) {
  PAPP_LIST list = parse("<root><App><IsHdrSupported/><AppTitle></AppTitle><ID/></App><App/></root>");
  CHECK_STR(list->name, "");
  CHECK_INT(list->id, 0);
  CHECK(list->next->name == NULL);
  xml_applist_free(list);
  xml_applist_free(parse("<root/>"));
}

static void test_status_message(void) {
  const char *failed = "<root status_code=\"503\"/>";
  const char *reason = "<root status_code=\"503\" status_message=\"Failed to start the app\"/>";
  const char *fine = "<root status_code=\"200\"/>";
  gs_set_error(GS_IO_ERROR, "an older error");
  CHECK_INT(xml_status((char *) fine, strlen(fine)), GS_OK);
  CHECK_INT(xml_status((char *) failed, strlen(failed)), GS_ERROR);
  CHECK_STR(gs_get_error_message(), "Bad status 503");
  CHECK_INT(xml_status((char *) reason, strlen(reason)), GS_ERROR);
  CHECK_STR(gs_get_error_message(), "Bad status 503: Failed to start the app");
}

int main(void) {
  RUN(test_order_of_host);
  RUN(test_title_last);
  RUN(test_empty_values);
  RUN(test_status_message);
  return 0;
}
