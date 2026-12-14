#pragma once
#include "SRU/file.hpp"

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

void loadData();
void loadBlockData(const std::vector<Header> &headers);
void loadLiquidData(const std::vector<Header> &headers);
void loadFurnitureData(const std::vector<Header> &headers);
void loadItemData(const std::vector<Header> &headers);
void loadDropTableData(const std::vector<Header> &headers);
void loadRecipeData(const std::vector<Header> &headers);

void initParticles();
