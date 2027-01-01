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

static inline void moonbow_storage_job_init(StorageJob *job, int op, const uint8_t *name,
    size_t name_len, const uint8_t *group, size_t group_len, int access,
    const uint8_t *data, size_t data_len, int status, int persistent) {
  job->status = status;
  if (status) return;
  job->op = op;
  job->access = access;
  job->persistent = persistent;
  job->len = (int)data_len;
  memcpy(job->name, name, name_len);
  memcpy(job->group, group, group_len);
  memcpy(job->data, data, data_len);
}

int moonbow_storage_perform(StorageJob *job);

static inline void wipe(void *ptr, size_t size) {
  volatile unsigned char *p = ptr;
  while (size--) *p++ = 0;
}

#endif
