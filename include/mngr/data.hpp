#pragma once
#include <raylib.h>

enum LogLevel: unsigned char {
   INFO, WARNING, ERROR
};

void log(LogLevel level, const char *msg, ...)
#if defined(__GNUC__) || defined(__clang__)
__attribute__((format(printf, 2, 3)));
#endif

void loadData();
