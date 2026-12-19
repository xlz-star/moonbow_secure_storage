#include "storage.h"
#if defined(__linux__) && !defined(__ANDROID__) && !defined(__OHOS__)
#include <dlfcn.h>
#include <pthread.h>

// libsecret 的同步密码 API。Schema 和 GError 由库创建和释放，不依赖结构体布局。
typedef struct _SecretSchema Schema;
typedef struct _GError GError;
typedef struct _GCancellable Cancel;
static struct {
  Schema *(*schema_new)(const char *, int, ...);
  char *(*lookup)(const Schema *, Cancel *, GError **, ...);
  int (*store)(const Schema *, const char *, const char *, const char *, Cancel *, GError **, ...);
  int (*clear)(const Schema *, Cancel *, GError **, ...);
  void (*password_free)(char *);
  void (*error_free)(GError *);
  Schema *schema;
} secret;
static pthread_once_t initialized = PTHREAD_ONCE_INIT;

static void load_secret(void) {
  void *lib = dlopen("libsecret-1.so.0", RTLD_NOW | RTLD_LOCAL);
  if (!lib) return;
  secret.schema_new = dlsym(lib, "secret_schema_new");
  secret.lookup = dlsym(lib, "secret_password_lookup_sync");
  secret.store = dlsym(lib, "secret_password_store_sync");
  secret.clear = dlsym(lib, "secret_password_clear_sync");
  secret.password_free = dlsym(lib, "secret_password_free");
  secret.error_free = dlsym(lib, "g_error_free");
  if (!secret.schema_new || !secret.lookup || !secret.store || !secret.clear ||
      !secret.password_free || !secret.error_free) {
    dlclose(lib);
    return;
  }
  // SECRET_SCHEMA_NONE, SECRET_SCHEMA_ATTRIBUTE_STRING
  secret.schema = secret.schema_new("dev.moonbow.SecureStorage.v1", 0, "name", 0, NULL);
}

int moonbow_storage_perform(StorageJob *job) {
  if (job->group[0] || job->access) return INVALID_OPTIONS;
  pthread_once(&initialized, load_secret);
  if (!secret.schema) return UNAVAILABLE;
  GError *error = NULL;
  const char hex[] = "0123456789abcdef";
  int result = MISSING;
  if (job->op == READ_VALUE) {
    char *value = secret.lookup(secret.schema, NULL, &error, "name", job->name, NULL);
    if (value) {
      size_t size = strlen(value);
      result = CORRUPT;
      if (size <= sizeof(job->data) * 2 && !(size & 1)) {
        job->len = (int)size / 2;
        result = OK;
        for (int i = 0; i < job->len; i++) {
          const char *hi = strchr(hex, value[i * 2]);
          const char *lo = strchr(hex, value[i * 2 + 1]);
          if (!hi || !lo) { result = CORRUPT; break; }
          job->data[i] = (uint8_t)(((hi - hex) << 4) | (lo - hex));
        }
      }
      secret.password_free(value);
    }
  } else if (job->op == DELETE_VALUE) {
    if (secret.clear(secret.schema, NULL, &error, "name", job->name, NULL)) result = OK;
  } else {
    // 密码接口使用 NUL 结尾的字符串，十六进制编码保留内嵌 NUL。
    char value[2049];
    for (int i = 0; i < job->len; i++) {
      value[i * 2] = hex[job->data[i] >> 4];
      value[i * 2 + 1] = hex[job->data[i] & 15];
    }
    value[job->len * 2] = 0;
    result = secret.store(secret.schema, NULL, "Moonbow", value, NULL, &error,
                          "name", job->name, NULL) ? OK : IO_ERROR;
    wipe(value, sizeof(value));
  }
  if (error) {
    secret.error_free(error);
    return UNAVAILABLE;
  }
  return result;
}
#endif
