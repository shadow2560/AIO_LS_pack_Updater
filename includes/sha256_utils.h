#ifndef _SHA256_UTILS_H_
#define _SHA256_UTILS_H_

#include <switch.h>
#include <stddef.h>
#include <stdint.h>
#include <minizip/unzip.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*Sha256ProgressCallback)(uint64_t processed, uint64_t total, void* userData);

void sha256_hash_init(Sha256Context* context);
void sha256_hash_update(Sha256Context* context, const void* data, size_t size);
void sha256_hash_final(Sha256Context* context, char output[65]);
bool sha256_calculate_data(const void* data, size_t size, char output[65]);
bool sha256_calculate_file(const char* path, char output[65], Sha256ProgressCallback callback, void* userData);
bool sha256_calculate_minizip_entry(unzFile* zipFile, char output[65], uint64_t totalSize, Sha256ProgressCallback callback, void* userData);

#ifdef __cplusplus
}
#endif

#endif
