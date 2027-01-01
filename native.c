#include "storage.h"
#include <stdlib.h>
#include "moonbit.h"
#include <moonbow/background.h>

static void run(void *ptr) {
  StorageJob *job = ptr;
  if (!job->status) job->status = moonbow_storage_perform(job);
}

static void destroy(void *ptr) {
  wipe(ptr, sizeof(StorageJob));
  free(ptr);
}

// Only the main thread reads or allocates MoonBit objects. Input sizes are checked in storage.mbt.
MOONBIT_FFI_EXPORT void *moonbow_storage_new(int32_t op, moonbit_bytes_t name, moonbit_bytes_t group,
    int32_t access, moonbit_bytes_t data, int32_t status, int32_t persistent) {
  StorageJob *job = calloc(1, sizeof(*job));
  if (!job) abort();
  job->status = status;
  if (!status) {
    job->op = op;
    job->access = access;
    job->persistent = persistent;
    job->len = Moonbit_array_length(data);
    memcpy(job->name, name, Moonbit_array_length(name));
    memcpy(job->group, group, Moonbit_array_length(group));
    memcpy(job->data, data, job->len);
  }
  return gpui_bg_job_new(run, destroy, job);
}

MOONBIT_FFI_EXPORT moonbit_bytes_t moonbow_storage_take(void *object) {
  StorageJob *job = gpui_bg_job_data(object);
  int len = job->status == OK && job->op == READ_VALUE ? job->len : 0;
  moonbit_bytes_t result = moonbit_make_bytes_raw(len + 1);
  result[0] = (uint8_t)job->status;
  if (len) memcpy(result + 1, job->data, len);
  wipe(job->data, sizeof(job->data));
  return result;
}
