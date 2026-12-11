#pragma once

#if defined(__GNUC__) || defined(__clang__)
#  define PRINTF_ATTR(fmt_idx, arg_idx) __attribute__((format(printf, fmt_idx, arg_idx)))
#  define PRINTF_FMT_PARAM
#elif defined(_MSC_VER)
#  include <sal.h>
#  define PRINTF_ATTR(fmt_idx, arg_idx)
#  define PRINTF_FMT_PARAM _Printf_format_string_
#else
#  define PRINTF_ATTR(fmt_idx, arg_idx)
#  define PRINTF_FMT_PARAM
#endif

enum LogLevel: unsigned char {
   INFO, WARNING, ERROR
};

void log(PRINTF_FMT_PARAM LogLevel level, const char *msg, ...) PRINTF_ATTR(2, 3);

#undef PRINTF_ATTR
#undef PRINTF_FMT_PARAM
