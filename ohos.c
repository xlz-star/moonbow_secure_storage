#include "storage.h"
#if defined(__OHOS__)
#include "storage_attrs.h"

int moonbow_storage_perform(StorageJob *job) {
  if (job->group[0] || job->access) return INVALID_OPTIONS;
  // Secret 必须有 1 到 1024 字节。0xff 不会出现在合法 UTF-8 中。
  if (job->op == WRITE_VALUE && !job->len) job->data[0] = 0xff;
  Asset_Attr attrs[MOONBOW_STORAGE_OHOS_ATTRS_MAX];
  int count = moonbow_storage_ohos_attrs(job, attrs);
  int32_t status;
  if (job->op == READ_VALUE) {
    Asset_ResultSet set = {0};
    status = OH_Asset_Query(attrs, count, &set);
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
    status = OH_Asset_Remove(attrs, count);
  } else {
    status = OH_Asset_Add(attrs, count);
  }
  switch (status) {
    case ASSET_SUCCESS: return OK;
    case ASSET_NOT_FOUND: return MISSING;
    case ASSET_PERMISSION_DENIED: case ASSET_ACCESS_DENIED: return DENIED;
    default: return IO_ERROR;
  }
}
#endif
