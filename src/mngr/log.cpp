#include "mngr/log.hpp"
#include <cstdarg>
#include <cstdio>

void log(LogLevel level, const char *msg, ...) {
   switch (level) {
   case INFO: printf("INFO [S2D]: "); break;
   case WARNING: printf("WARNING [S2D]: "); break;
   case ERROR: printf("ERROR [S2D]: "); break;
   default: break;
   }

   va_list args;
   va_start(args, msg);
   vprintf(msg, args);
   va_end(args);
}
