#ifndef LYRALAB_EXTENSION_H
#define LYRALAB_EXTENSION_H

#include <stdint.h>

#if defined(_WIN32)
#define LYRA_EXPORT __declspec(dllexport)
#define LYRA_CALL __cdecl
#else
#define LYRA_EXPORT __attribute__((visibility("default")))
#define LYRA_CALL
#endif

#ifdef __cplusplus
#define LYRA_EXTERN_C extern "C"
extern "C" {
#else
#define LYRA_EXTERN_C extern
#endif

#define LYRA_EXTENSION_ABI_V1 1u
#define LYRA_EXTENSION_ENTRY "lyra_extension_query"
#define LYRA_CALL_TOOL 1u
#define LYRA_CALL_SELECTION 2u
#define LYRA_OK 0
#define LYRA_ERROR 1
#define LYRA_MAX_MANIFEST_BYTES 32768u
#define LYRA_MAX_ARGUMENT_BYTES 65536u
#define LYRA_MAX_RESULT_BYTES 262144u
#define LYRA_MAX_INIT_COUNT 64u
#define LYRA_DEFAULT_INIT_ID 0

/* Borrowed UTF-8. Size is in bytes, without a terminator. */
typedef struct LyraStringView {
  const char *data;
  uint32_t size;
} LyraStringView;

#define LYRA_LITERAL(s) {(s), (uint32_t)(sizeof(s) - 1u)}

/* Each successful activation starts with NULL state. Only the extension owns
   it. A later init, invocation or shutdown receives the most recent value. */
typedef struct LyraInitContextV1 {
  uint32_t structSize;
  uint32_t abiVersion;
  int32_t id;
  uint32_t index;
  void *state;
} LyraInitContextV1;

typedef int32_t(LYRA_CALL *LyraInitFnV1)(LyraInitContextV1 *context);
typedef void(LYRA_CALL *LyraShutdownV1)(void *state);

/* The host merges arrays in installation order and stable-sorts by id.
   Equal IDs and repeated function pointers are both valid. */
typedef struct LyraInitV1 {
  int32_t id;
  LyraInitFnV1 init;
} LyraInitV1;

#define LYRA_INIT_AT(stage, fn) {(stage), (fn)}
#define LYRA_INIT(fn) LYRA_INIT_AT(LYRA_DEFAULT_INIT_ID, fn)

typedef struct LyraCallV1 {
  uint32_t structSize;
  uint32_t kind;
  LyraStringView name; /* Local operation name, without the host prefix. */
  LyraStringView argumentsJson;
} LyraCallV1;

typedef struct LyraHostV1 {
  uint32_t structSize;
  uint32_t abiVersion;
  void *state;
  void *context;
  /* Returns 1 for a string argument. Its bytes live until invoke returns. */
  int32_t(LYRA_CALL *readString)(void *context, LyraStringView key,
                                 LyraStringView *out);
  /* Call exactly once, including on error. The host copies the bytes here. */
  int32_t(LYRA_CALL *writeResult)(void *context, LyraStringView text);
} LyraHostV1;

/* Synchronous, on the calling thread. Return LYRA_OK or LYRA_ERROR.
   Do not retain pointers or let exceptions escape across this boundary. */
typedef int32_t(LYRA_CALL *LyraInvokeV1)(const LyraHostV1 *host,
                                         const LyraCallV1 *call);

typedef struct LyraExtensionV1 {
  uint32_t structSize;
  uint32_t abiVersion;
  LyraStringView manifestJson;
  uint32_t initCount;
  const LyraInitV1 *inits;
  LyraInvokeV1 invoke;
  LyraShutdownV1 shutdown;
} LyraExtensionV1;

/* Export lyra_extension_query. Return NULL for unsupported versions.
   The descriptor and manifest must remain valid until library unload. */
typedef const LyraExtensionV1 *(LYRA_CALL *LyraExtensionQuery)(uint32_t abi);

#ifdef __cplusplus
}
#endif

/* Define once at file scope. Pass arrays, never pointers, to these macros. */
#define LYRA_DEFINE_EXTENSION_V1(manifest, count, list, handler, cleanup)      \
  LYRA_EXTERN_C LYRA_EXPORT const LyraExtensionV1 *LYRA_CALL                   \
  lyra_extension_query(uint32_t abi) {                                         \
    static const LyraExtensionV1 descriptor = {sizeof(LyraExtensionV1),        \
                                               LYRA_EXTENSION_ABI_V1,          \
                                               LYRA_LITERAL(manifest),         \
                                               (count),                        \
                                               (list),                         \
                                               (handler),                      \
                                               (cleanup)};                     \
    return abi == LYRA_EXTENSION_ABI_V1 ? &descriptor : 0;                     \
  }

#define LYRA_EXTENSION_V1(manifest, handler)                                   \
  LYRA_DEFINE_EXTENSION_V1(manifest, 0, 0, handler, 0)

#define LYRA_EXTENSION_WITH_INIT_V1(manifest, list, handler, cleanup)          \
  LYRA_DEFINE_EXTENSION_V1(manifest, sizeof(list) / sizeof((list)[0]), list,   \
                           handler, cleanup)

#endif
