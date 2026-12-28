#pragma once
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
// sendto() landet im Test statt im Netz.
ssize_t stub_sendto(int s, const void *b, size_t n, int f, const struct sockaddr *a, socklen_t l);
#define sendto stub_sendto
