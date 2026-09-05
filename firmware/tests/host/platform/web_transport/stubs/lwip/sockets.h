#pragma once
/// @file
/// @brief Use native POSIX socket semantics for the target HTTP transport integration test.
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#define LWIP_IPV6 1
