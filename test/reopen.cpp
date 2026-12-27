// SPDX-License-Identifier: Apache-2.0
// g++ -std=c++17 -pthread -fno-access-control -Iinclude test/reopen.cpp src/can_bus.cpp -Wl,--wrap=socket,--wrap=ioctl,--wrap=bind -o /tmp/test_reopen && /tmp/test_reopen
#include "robstride_sdk/can_bus.hpp"
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <fcntl.h>
#include <cstdlib>

using namespace robstride_sdk;

static int sockets = 0;

// Keep Open and Close on real descriptors, without needing a CAN interface.
extern "C" int __wrap_socket(int, int, int)
{
  int pair[2];
  if (socketpair(AF_UNIX, SOCK_DGRAM, 0, pair) != 0) {return -1;}
  close(pair[1]);
  ++sockets;
  return pair[0];
}

extern "C" int __wrap_ioctl(int, unsigned long, ...) {return 0;}
extern "C" int __wrap_bind(int, const struct sockaddr *, socklen_t) {return 0;}

int main()
{
  CanBus bus("unused");
  if (!bus.Open()) {return EXIT_FAILURE;}
  const int fd = bus.fd_;
  const int epoll = bus.epoll_fd_;
  if (!bus.Open() || sockets != 1 || bus.fd_ != fd || bus.epoll_fd_ != epoll) {
    return EXIT_FAILURE;
  }
  bus.Close();
  if (fcntl(fd, F_GETFD) >= 0 || fcntl(epoll, F_GETFD) >= 0) {return EXIT_FAILURE;}
  if (!bus.Open() || sockets != 2) {return EXIT_FAILURE;}
  bus.Close();
}
