#include "logging.h"
#include <pthread.h>

// log_msg is called concurrently from civetweb worker threads, the health
// checker thread and the main thread; serialize the writes so that lines
// from concurrent calls cannot interleave on stderr.
static pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;

void log_msg(log_level_t level, const char *fmt, ...)
{
  const char *level_str = "";
  switch (level)
  {
  case LOG_INFO:
    level_str = "INFO";
    break;
  case LOG_WARN:
    level_str = "WARN";
    break;
  case LOG_ERROR:
    level_str = "ERROR";
    break;
  }

  va_list args;
  va_start(args, fmt);
  pthread_mutex_lock(&log_mutex);
  fprintf(stderr, "[%s] ", level_str);
  vfprintf(stderr, fmt, args);
  fprintf(stderr, "\n");
  pthread_mutex_unlock(&log_mutex);
  va_end(args);
}
