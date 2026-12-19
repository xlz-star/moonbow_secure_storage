#include "storage.h"
#if defined(__APPLE__)
#include <TargetConditionals.h>
#include <CoreFoundation/CoreFoundation.h>
#include <Security/Security.h>

int moonbow_storage_perform(StorageJob *job) {
  const CFStringRef accessibility[] = {
    kSecAttrAccessibleAfterFirstUnlockThisDeviceOnly, kSecAttrAccessibleWhenUnlockedThisDeviceOnly,
    kSecAttrAccessibleAfterFirstUnlock, kSecAttrAccessibleWhenUnlocked
  };
  CFMutableDictionaryRef query = CFDictionaryCreateMutable(NULL, 0,
      &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
  CFStringRef name = CFStringCreateWithCString(NULL, job->name, kCFStringEncodingUTF8);
  CFDictionarySetValue(query, kSecClass, kSecClassGenericPassword);
  CFDictionarySetValue(query, kSecAttrService, CFSTR("dev.moonbow.securestorage.v1"));
  CFDictionarySetValue(query, kSecAttrAccount, name);
  CFRelease(name);
  if (job->group[0]) {
    CFStringRef group = CFStringCreateWithCString(NULL, job->group, kCFStringEncodingUTF8);
#if TARGET_OS_OSX
    // 共享组需要受签名权限约束的数据保护钥匙串。
    CFDictionarySetValue(query, kSecUseDataProtectionKeychain, kCFBooleanTrue);
#endif
    CFDictionarySetValue(query, kSecAttrAccessGroup, group);
    CFRelease(group);
  }
  OSStatus status;
  if (job->op == READ_VALUE) {
    CFDictionarySetValue(query, kSecReturnData, kCFBooleanTrue);
    CFDictionarySetValue(query, kSecMatchLimit, kSecMatchLimitOne);
    CFTypeRef result = NULL;
    status = SecItemCopyMatching(query, &result);
    if (status == errSecSuccess) {
      CFIndex len = CFDataGetLength(result);
      if (len > (CFIndex)sizeof(job->data)) status = errSecDecode;
      else {
        job->len = (int)len;
        if (len) CFDataGetBytes(result, CFRangeMake(0, len), job->data);
        if (len == 1 && job->data[0] == 0xff) job->len = 0;
      }
      CFRelease(result);
    }
  } else if (job->op == DELETE_VALUE) {
    status = SecItemDelete(query);
  } else {
    // macOS 传统钥匙串更新为零字节时可能保留旧值。0xff 不属于合法 UTF-8。
    if (!job->len) job->data[0] = 0xff;
    CFDataRef data = CFDataCreate(NULL, job->data, job->len ? job->len : 1);
    const void *keys[] = { kSecValueData, kSecAttrAccessible };
    const void *values[] = { data, accessibility[job->access] };
    CFDictionaryRef attributes = CFDictionaryCreate(NULL, keys, values, 2,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    status = SecItemUpdate(query, attributes);
    if (status == errSecItemNotFound) {
      CFDictionarySetValue(query, kSecValueData, data);
      CFDictionarySetValue(query, kSecAttrAccessible, accessibility[job->access]);
      status = SecItemAdd(query, NULL);
    }
    CFRelease(attributes);
    CFRelease(data);
  }
  CFRelease(query);
  switch (status) {
    case errSecSuccess: return OK;
    case errSecItemNotFound: return MISSING;
    case errSecNotAvailable: return UNAVAILABLE;
    case errSecInteractionNotAllowed: case errSecAuthFailed: case errSecMissingEntitlement: return DENIED;
    case errSecDecode: return CORRUPT;
    default: return IO_ERROR;
  }
}
#endif
