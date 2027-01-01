#ifndef MOONBOW_SECURE_STORAGE_ATTRS_H
#define MOONBOW_SECURE_STORAGE_ATTRS_H

#include "storage.h"

#if defined(__OHOS__)
#include <asset/asset_api.h>
#else
// 主机测试用的最小声明，名称、类型和常量值与 OHOS Asset Store Kit 的
// asset_api.h / asset_type.h 一致。实际构建 OHOS 时使用 NDK 头文件。
#include <stdbool.h>

typedef enum {
  ASSET_TYPE_BOOL = 0x1 << 28,
  ASSET_TYPE_NUMBER = 0x2 << 28,
  ASSET_TYPE_BYTES = 0x3 << 28,
} Asset_TagType;

typedef enum {
  ASSET_TAG_SECRET = ASSET_TYPE_BYTES | 0x01,
  ASSET_TAG_ALIAS = ASSET_TYPE_BYTES | 0x02,
  ASSET_TAG_ACCESSIBILITY = ASSET_TYPE_NUMBER | 0x03,
  ASSET_TAG_IS_PERSISTENT = ASSET_TYPE_BOOL | 0x11,
  ASSET_TAG_RETURN_TYPE = ASSET_TYPE_NUMBER | 0x40,
  ASSET_TAG_CONFLICT_RESOLUTION = ASSET_TYPE_NUMBER | 0x44,
} Asset_Tag;

typedef struct {
  uint32_t size;
  uint8_t *data;
} Asset_Blob;

typedef union {
  uint32_t u32;
  bool boolean;
  Asset_Blob blob;
} Asset_Value;

typedef struct {
  uint32_t tag;
  Asset_Value value;
} Asset_Attr;

enum {
  ASSET_RETURN_ALL = 0,
  ASSET_ACCESSIBILITY_DEVICE_FIRST_UNLOCKED = 1,
  ASSET_CONFLICT_OVERWRITE = 0,
};
#endif

#define MOONBOW_STORAGE_OHOS_ATTRS_MAX 5

// 按 op 和 persistent 生成传给 OH_Asset_Query/Add/Remove 的属性，返回属性个数。
// 顺序固定：ALIAS 在最前；READ 附带 RETURN_TYPE；WRITE 附带 SECRET、ACCESSIBILITY、
// CONFLICT_RESOLUTION，persistent 非零时再附带 IS_PERSISTENT=true；DELETE 只用 ALIAS。
// ohos.c 的属性都来自这里，主机测试也调用同一个函数。
static inline int moonbow_storage_ohos_attrs(StorageJob *job, Asset_Attr attrs[MOONBOW_STORAGE_OHOS_ATTRS_MAX]) {
  attrs[0] = (Asset_Attr){
    .tag = ASSET_TAG_ALIAS,
    .value.blob = { (uint32_t)strlen(job->name), (uint8_t *)job->name },
  };
  if (job->op == READ_VALUE) {
    attrs[1] = (Asset_Attr){
      .tag = ASSET_TAG_RETURN_TYPE,
      .value.u32 = ASSET_RETURN_ALL,
    };
    return 2;
  }
  if (job->op == DELETE_VALUE) return 1;
  attrs[1] = (Asset_Attr){
    .tag = ASSET_TAG_SECRET,
    .value.blob = { (uint32_t)(job->len ? job->len : 1), job->data },
  };
  attrs[2] = (Asset_Attr){
    .tag = ASSET_TAG_ACCESSIBILITY,
    .value.u32 = ASSET_ACCESSIBILITY_DEVICE_FIRST_UNLOCKED,
  };
  attrs[3] = (Asset_Attr){
    .tag = ASSET_TAG_CONFLICT_RESOLUTION,
    .value.u32 = ASSET_CONFLICT_OVERWRITE,
  };
  if (!job->persistent) return 4;
  attrs[4] = (Asset_Attr){
    .tag = ASSET_TAG_IS_PERSISTENT,
    .value.boolean = true,
  };
  return 5;
}

#endif
