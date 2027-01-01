#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "storage.h"
#include "storage_attrs.h"

static StorageJob make_job(int op, int persistent, const char *name, const char *data) {
  StorageJob job;
  memset(&job, 0, sizeof(job));
  job.op = op;
  job.persistent = persistent;
  strcpy(job.name, name);
  int len = (int)strlen(data);
  memcpy(job.data, data, (size_t)len);
  job.len = len;
  return job;
}

static void test_job_init(void) {
  const char *name = "moonbow:v1:7:servicekey";
  const char *data = "value";
  StorageJob job;
  memset(&job, 0, sizeof(job));
  moonbow_storage_job_init(&job, WRITE_VALUE, (const uint8_t *)name, strlen(name),
      (const uint8_t *)"", 0, 2, (const uint8_t *)data, strlen(data), 0, 1);
  assert(job.status == OK);
  assert(job.op == WRITE_VALUE);
  assert(job.access == 2);
  assert(job.persistent == 1);
  assert(job.len == 5);
  assert(strcmp(job.name, name) == 0);
  assert(job.group[0] == 0);
  assert(memcmp(job.data, data, 5) == 0);

  memset(&job, 0x5a, sizeof(job));
  moonbow_storage_job_init(&job, READ_VALUE, (const uint8_t *)"x", 1, (const uint8_t *)"", 0,
      0, (const uint8_t *)"", 0, INVALID_OPTIONS, 1);
  assert(job.status == INVALID_OPTIONS);
  assert(job.op == 0x5a5a5a5a);
  assert(job.persistent == 0x5a5a5a5a);
  assert(job.len == 0x5a5a5a5a);
}

static void test_write_attrs(void) {
  StorageJob job = make_job(WRITE_VALUE, 0, "moonbow:v1:7:servicekey", "value");
  Asset_Attr attrs[MOONBOW_STORAGE_OHOS_ATTRS_MAX];
  memset(attrs, 0, sizeof(attrs));
  attrs[4].tag = 0xdeadbeef;
  int count = moonbow_storage_ohos_attrs(&job, attrs);
  assert(count == 4);
  assert(attrs[0].tag == ASSET_TAG_ALIAS);
  assert(attrs[0].value.blob.size == strlen(job.name));
  assert(attrs[0].value.blob.data == (uint8_t *)job.name);
  assert(attrs[1].tag == ASSET_TAG_SECRET);
  assert(attrs[1].value.blob.size == 5);
  assert(attrs[1].value.blob.data == job.data);
  assert(memcmp(attrs[1].value.blob.data, "value", 5) == 0);
  assert(attrs[2].tag == ASSET_TAG_ACCESSIBILITY);
  assert(attrs[2].value.u32 == ASSET_ACCESSIBILITY_DEVICE_FIRST_UNLOCKED);
  assert(attrs[3].tag == ASSET_TAG_CONFLICT_RESOLUTION);
  assert(attrs[3].value.u32 == ASSET_CONFLICT_OVERWRITE);
  assert(attrs[4].tag == 0xdeadbeef);
  for (int i = 0; i < count; i++) assert(attrs[i].tag != ASSET_TAG_IS_PERSISTENT);

  job = make_job(WRITE_VALUE, 1, "moonbow:v1:7:servicekey", "value");
  memset(attrs, 0, sizeof(attrs));
  count = moonbow_storage_ohos_attrs(&job, attrs);
  assert(count == 5);
  assert(attrs[0].tag == ASSET_TAG_ALIAS);
  assert(attrs[1].tag == ASSET_TAG_SECRET);
  assert(attrs[2].tag == ASSET_TAG_ACCESSIBILITY);
  assert(attrs[3].tag == ASSET_TAG_CONFLICT_RESOLUTION);
  assert(attrs[4].tag == ASSET_TAG_IS_PERSISTENT);
  assert(attrs[4].value.boolean == true);

  job = make_job(WRITE_VALUE, 1, "moonbow:v1:7:servicekey", "");
  count = moonbow_storage_ohos_attrs(&job, attrs);
  assert(count == 5);
  assert(attrs[1].tag == ASSET_TAG_SECRET);
  assert(attrs[1].value.blob.size == 1);
  assert(attrs[1].value.blob.data == job.data);
}

static void test_read_delete_attrs(void) {
  for (int persistent = 0; persistent <= 1; persistent++) {
    StorageJob job = make_job(READ_VALUE, persistent, "moonbow:v1:7:servicekey", "");
    Asset_Attr attrs[MOONBOW_STORAGE_OHOS_ATTRS_MAX];
    memset(attrs, 0, sizeof(attrs));
    int count = moonbow_storage_ohos_attrs(&job, attrs);
    assert(count == 2);
    assert(attrs[0].tag == ASSET_TAG_ALIAS);
    assert(attrs[0].value.blob.size == strlen(job.name));
    assert(attrs[1].tag == ASSET_TAG_RETURN_TYPE);
    assert(attrs[1].value.u32 == ASSET_RETURN_ALL);

    job = make_job(DELETE_VALUE, persistent, "moonbow:v1:7:servicekey", "");
    memset(attrs, 0, sizeof(attrs));
    count = moonbow_storage_ohos_attrs(&job, attrs);
    assert(count == 1);
    assert(attrs[0].tag == ASSET_TAG_ALIAS);
    assert(attrs[0].value.blob.size == strlen(job.name));
  }
}

int main(void) {
  test_job_init();
  test_write_attrs();
  test_read_delete_attrs();
  puts("ohos_attrs_test: ok");
  return 0;
}
