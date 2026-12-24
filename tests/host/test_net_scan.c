#include "test.h"
#include "net_scan.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#define PORT 18989

static char found[8][16];
static int found_count, last_progress;
static bool stop;

static int serve(const char *address) {
  int s = socket(AF_INET, SOCK_STREAM, 0), on = 1;
  struct sockaddr_in name = {.sin_family = AF_INET, .sin_port = htons(PORT)};
  setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
  inet_pton(AF_INET, address, &name.sin_addr);
  CHECK_INT(bind(s, (struct sockaddr *) &name, sizeof(name)), 0);
  CHECK_INT(listen(s, 5), 0);
  return s;
}

static void on_found(void *context, const char *address) {
  CHECK(found_count < 8);
  strcpy(found[found_count++], address);
}

static bool on_progress(void *context, int percent) {
  CHECK(percent >= last_progress && percent <= 100);
  last_progress = percent;
  return !stop;
}

static void scan(void) {
  found_count = last_progress = 0;
  // The scan covers 127.0.0.1 to 127.0.0.254, except for 127.0.0.5
  net_scan(0x7f000005, PORT, on_found, on_progress, NULL);
}

static void test_finds_everything(void) {
  int first = serve("127.0.0.1"), own = serve("127.0.0.5"), middle = serve("127.0.0.77"), last = serve("127.0.0.254");
  scan();
  CHECK_INT(found_count, 3);
  CHECK_STR(found[0], "127.0.0.1");
  CHECK_STR(found[1], "127.0.0.77");
  CHECK_STR(found[2], "127.0.0.254");
  CHECK_INT(last_progress, 100);
  close(first);
  close(own);
  close(middle);
  close(last);
}

static void test_finds_nothing(void) {
  scan();
  CHECK_INT(found_count, 0);
  CHECK_INT(last_progress, 100);
}

static void test_stop(void) {
  int last = serve("127.0.0.254");
  stop = true;
  scan();
  stop = false;
  CHECK_INT(found_count, 0);
  CHECK(last_progress < 100);
  close(last);
}

static void test_sockets_are_closed(void) {
  int before = dup(0);
  close(before);
  scan();
  int after = dup(0);
  close(after);
  CHECK_INT(after, before);
}

int main(void) {
  RUN(test_finds_everything);
  RUN(test_finds_nothing);
  RUN(test_stop);
  RUN(test_sockets_are_closed);
  return 0;
}
