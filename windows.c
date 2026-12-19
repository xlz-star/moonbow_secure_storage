#include "storage.h"
#if defined(_WIN32)
#include <windows.h>
#include <wincred.h>
#pragma comment(lib, "advapi32.lib")

int moonbow_storage_perform(StorageJob *job) {
  if (job->group[0] || job->access) return INVALID_OPTIONS;
  // Credential Manager 的名称不区分大小写。编码每一个字节以保留原键的大小写。
  WCHAR target[544] = L"Moonbow/";
  const WCHAR hex[] = L"0123456789abcdef";
  int pos = 8;
  for (const unsigned char *s = (const unsigned char *)job->name; *s; ++s) {
    target[pos++] = hex[*s >> 4];
    target[pos++] = hex[*s & 15];
  }
  target[pos] = 0;
  if (job->op == READ_VALUE) {
    PCREDENTIALW cred = NULL;
    if (CredReadW(target, CRED_TYPE_GENERIC, 0, &cred)) {
      int result = CORRUPT;
      if (cred->CredentialBlobSize <= sizeof(job->data)) {
        job->len = (int)cred->CredentialBlobSize;
        if (job->len) memcpy(job->data, cred->CredentialBlob, job->len);
        result = OK;
      }
      CredFree(cred);
      return result;
    }
  } else if (job->op == DELETE_VALUE) {
    if (CredDeleteW(target, CRED_TYPE_GENERIC, 0)) return OK;
  } else {
    CREDENTIALW cred = {0};
    cred.Type = CRED_TYPE_GENERIC;
    cred.Persist = CRED_PERSIST_LOCAL_MACHINE;
    cred.TargetName = target;
    cred.CredentialBlob = job->data;
    cred.CredentialBlobSize = (DWORD)job->len;
    if (CredWriteW(&cred, 0)) return OK;
  }
  switch (GetLastError()) {
    case ERROR_NOT_FOUND: return MISSING;
    case ERROR_NO_SUCH_LOGON_SESSION: return UNAVAILABLE;
    case ERROR_ACCESS_DENIED: return DENIED;
    default: return IO_ERROR;
  }
}
#endif
