#ifndef MOONBOW_SECURE_STORAGE_H
#define MOONBOW_SECURE_STORAGE_H

#include <stdint.h>
#include <string.h>

enum { READ_VALUE, WRITE_VALUE, DELETE_VALUE };
enum { OK, MISSING, UNAVAILABLE, DENIED, CORRUPT, IO_ERROR, INVALID_OPTIONS };
typedef struct {
  int op, access, status, len;
  int persistent;
  char name[256], group[256];
  uint8_t data[1024];
} StorageJob;

int moonbow_storage_perform(StorageJob *job);

static inline void wipe(void *ptr, size_t size) {
  volatile unsigned char *p = ptr;
  while (size--) *p++ = 0;
}

#endif
