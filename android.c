#include "storage.h"
#if defined(__ANDROID__)
#include <moonbow/jni.h>

int moonbow_storage_perform(StorageJob *job) {
  if (job->group[0] || job->access) return INVALID_OPTIONS;
  int attached = 0, result = UNAVAILABLE;
  JNIEnv *env = moonbow_jni_attach(&attached);
  if (!env) return result;
  if ((*env)->PushLocalFrame(env, 8) < 0) goto done;
  jclass cls = moonbow_jni_class(env, "dev.moonbow.securestorage.SecureStoragePlugin");
  if (!cls) goto pop;
  jmethodID execute = (*env)->GetStaticMethodID(env, cls, "execute", "(I[B[B)[B");
  if (!execute) goto pop;
  result = IO_ERROR;
  int size = (int)strlen(job->name);
  jbyteArray name = (*env)->NewByteArray(env, size);
  if (!name) goto pop;
  jbyteArray value = (*env)->NewByteArray(env, job->len);
  if (!value) goto pop;
  (*env)->SetByteArrayRegion(env, name, 0, size, (const jbyte *)job->name);
  (*env)->SetByteArrayRegion(env, value, 0, job->len, (const jbyte *)job->data);
  jbyteArray reply = (*env)->CallStaticObjectMethod(env, cls, execute, job->op, name, value);
  if ((*env)->ExceptionCheck(env) || !reply) goto pop;
  int n = (*env)->GetArrayLength(env, reply);
  if (n < 1 || n > 1025) goto pop;
  jbyte status;
  (*env)->GetByteArrayRegion(env, reply, 0, 1, &status);
  result = status;
  if (n > 1) {
    job->len = n - 1;
    (*env)->GetByteArrayRegion(env, reply, 1, job->len, (jbyte *)job->data);
  }
pop:
  (*env)->PopLocalFrame(env, NULL);
done:
  if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
  moonbow_jni_detach(attached);
  return result;
}
#endif
