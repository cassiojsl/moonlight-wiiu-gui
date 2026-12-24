#include "net_scan.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

// The Wii U only has a few sockets
#define BATCH 12
#define TIMEOUT_MS 400

static int start_connecting(uint32_t address, uint16_t port, bool *connected)
{
  *connected = false;
  int s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (s < 0)
    return -1;
  struct sockaddr_in name;
  memset(&name, 0, sizeof(name));
  name.sin_family = AF_INET;
  name.sin_port = htons(port);
  name.sin_addr.s_addr = htonl(address);
  // A blocking attempt would take far too long
  if (fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK) < 0) {
    close(s);
    return -1;
  }
  if (connect(s, (struct sockaddr *) &name, sizeof(name)) == 0) {
    *connected = true;
  } else if (errno != EINPROGRESS && errno != EWOULDBLOCK) {
    close(s);
    return -1;
  }
  return s;
}

static bool is_connected(int s, short events)
{
  int error = 0;
  socklen_t length = sizeof(error);
  if (!(events & POLLOUT) || (events & (POLLERR | POLLHUP | POLLNVAL)))
    return false;
  return getsockopt(s, SOL_SOCKET, SO_ERROR, &error, &length) == 0 && error == 0;
}

static void scan_batch(const uint32_t *addresses, int count, uint16_t port, bool *open)
{
  struct pollfd fds[BATCH];
  int index[BATCH], waiting = 0;
  for (int i = 0; i < count; i++) {
    int s = start_connecting(addresses[i], port, &open[i]);
    if (s < 0)
      continue;
    if (open[i]) {
      close(s);
      continue;
    }
    fds[waiting] = (struct pollfd){.fd = s, .events = POLLOUT};
    index[waiting++] = i;
  }

  // Every round finishes at least one of them or ends the waiting
  while (waiting > 0 && poll(fds, waiting, TIMEOUT_MS) > 0) {
    int left = 0;
    for (int i = 0; i < waiting; i++) {
      if (fds[i].revents == 0) {
        fds[left] = fds[i];
        index[left++] = index[i];
        continue;
      }
      open[index[i]] = is_connected(fds[i].fd, fds[i].revents);
      close(fds[i].fd);
    }
    waiting = left;
  }
  for (int i = 0; i < waiting; i++)
    close(fds[i].fd);
}

void net_scan(uint32_t own_address, uint16_t port, net_scan_found_t found, net_scan_progress_t progress, void *context)
{
  uint32_t network = own_address & 0xffffff00;
  int next = 1;
  if (!progress(context, 0))
    return;
  while (next < 255) {
    uint32_t addresses[BATCH];
    bool open[BATCH] = {false};
    int count = 0;
    for (; next < 255 && count < BATCH; next++) {
      if ((network | next) != own_address)
        addresses[count++] = network | next;
    }
    scan_batch(addresses, count, port, open);
    for (int i = 0; i < count; i++) {
      if (!open[i])
        continue;
      char text[16];
      snprintf(text, sizeof(text), "%u.%u.%u.%u", (unsigned) (addresses[i] >> 24), (unsigned) (addresses[i] >> 16 & 255),
               (unsigned) (addresses[i] >> 8 & 255), (unsigned) (addresses[i] & 255));
      found(context, text);
    }
    if (!progress(context, (next - 1) * 100 / 254))
      return;
  }
}
