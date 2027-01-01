#include "storage.h"
#if defined(__OHOS__)
#include <asset/asset_api.h>

int moonbow_storage_perform(StorageJob *job) {
  if (job->group[0] || job->access) return INVALID_OPTIONS;
  Asset_Attr attrs[] = {
    { .tag = ASSET_TAG_ALIAS, .value.blob = { (uint32_t)strlen(job->name), (uint8_t *)job->name } },
    { .tag = ASSET_TAG_RETURN_TYPE, .value.u32 = ASSET_RETURN_ALL },
    { .tag = ASSET_TAG_ACCESSIBILITY, .value.u32 = ASSET_ACCESSIBILITY_DEVICE_FIRST_UNLOCKED },
    { .tag = ASSET_TAG_CONFLICT_RESOLUTION, .value.u32 = ASSET_CONFLICT_OVERWRITE },
    { .tag = ASSET_TAG_IS_PERSISTENT, .value.boolean = true },
  };
  int32_t status;
  if (job->op == READ_VALUE) {
    Asset_ResultSet set = {0};
    status = OH_Asset_Query(attrs, 2, &set);
    if (status == ASSET_SUCCESS) {
      Asset_Attr *item = set.count == 1 ? OH_Asset_ParseAttr(&set.results[0], ASSET_TAG_SECRET) : NULL;
      int result = CORRUPT;
      if (item && item->value.blob.size && item->value.blob.size <= sizeof(job->data)) {
        Asset_Blob blob = item->value.blob;
        job->len = blob.size == 1 && blob.data[0] == 0xff ? 0 : (int)blob.size;
        memcpy(job->data, blob.data, job->len);
        result = OK;
      }
      OH_Asset_FreeResultSet(&set);
      return result;
    }
  } else if (job->op == DELETE_VALUE) {
    status = OH_Asset_Remove(attrs, 1);
  } else {
    // Secret 必须有 1 到 1024 字节。0xff 不会出现在合法 UTF-8 中。
    if (!job->len) job->data[0] = 0xff;
    attrs[1].tag = ASSET_TAG_SECRET;
    attrs[1].value.blob.size = job->len ? job->len : 1;
    attrs[1].value.blob.data = job->data;
    status = OH_Asset_Add(attrs, job->persistent ? 5 : 4);
  }
  switch (status) {
    case ASSET_SUCCESS: return OK;
    case ASSET_NOT_FOUND: return MISSING;
    case ASSET_PERMISSION_DENIED: case ASSET_ACCESS_DENIED: return DENIED;
    default: return IO_ERROR;
  }
}
#endif
