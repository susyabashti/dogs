#define _GNU_SOURCE
#include <sys/personality.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>

int main(void)
{
  long p = personality(0xffffffffUL);
  printf("first=%ld errno=%s\n", p, strerror(errno));
  long q = personality(p | ADDR_NO_RANDOMIZE);
  printf("second=%ld errno=%s\n", q, strerror(errno));
  return 0;
}
