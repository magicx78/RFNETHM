// SPDX-License-Identifier: GPL-2.0-or-later
//
// sock_util.h — kleine Socket-Helfer für die TCP-Sinks.

#ifndef RFNETHM_SOCK_UTIL_H
#define RFNETHM_SOCK_UTIL_H

#include "lwip/sockets.h"

// Tote Gegenstellen (Client-Host stromlos, WLAN weg) nach rund 60 s erkennen.
// Ohne eigene Werte prüft lwIP erst nach zwei Stunden, solange blockiert die
// halboffene Verbindung einen der vier Client-Slots.
static inline void sock_enable_keepalive(int fd)
{
    int on = 1, idle_s = 30, interval_s = 10, count = 3;
    setsockopt(fd, SOL_SOCKET,  SO_KEEPALIVE,  &on,         sizeof(on));
    setsockopt(fd, IPPROTO_TCP, TCP_KEEPIDLE,  &idle_s,     sizeof(idle_s));
    setsockopt(fd, IPPROTO_TCP, TCP_KEEPINTVL, &interval_s, sizeof(interval_s));
    setsockopt(fd, IPPROTO_TCP, TCP_KEEPCNT,   &count,      sizeof(count));
}

#endif // RFNETHM_SOCK_UTIL_H
