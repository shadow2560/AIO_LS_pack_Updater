#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "sha256_utils.h"

void sha256_hash_init(Sha256Context* context) {
	if (context) sha256ContextCreate(context);
}

void sha256_hash_update(Sha256Context* context, const void* data, size_t size) {
	if (context && data && size) sha256ContextUpdate(context, data, size);
}

void sha256_hash_final(Sha256Context* context, char output[65]) {
	if (!context || !output) return;
	unsigned char hash[32];
	static const char hex[] = "0123456789abcdef";
	sha256ContextGetHash(context, hash);
	for (size_t i = 0; i < sizeof(hash); ++i) {
		output[i * 2] = hex[hash[i] >> 4];
		output[i * 2 + 1] = hex[hash[i] & 0x0F];
	}
	output[64] = '\0';
}

bool sha256_calculate_data(const void* data, size_t size, char output[65]) {
	if (!output) return false;
	output[0] = '\0';
	if (!data && size) return false;
	Sha256Context context;
	sha256_hash_init(&context);
	sha256_hash_update(&context, data, size);
	sha256_hash_final(&context, output);
	return true;
}

bool sha256_calculate_file(const char* path, char output[65], Sha256ProgressCallback callback, void* userData) {
	if (!path || !output) return false;
	output[0] = '\0';
	FILE* file = fopen(path, "rb");
	if (!file) return false;
	struct stat fileStat = {};
	const uint64_t total = stat(path, &fileStat) == 0 && fileStat.st_size > 0 ? (uint64_t)fileStat.st_size : 0;
	uint64_t processed = 0;
	unsigned char buffer[32 * 1024];
	Sha256Context context;
	sha256_hash_init(&context);
	bool success = true;
	size_t readSize;
	while ((readSize = fread(buffer, 1, sizeof(buffer), file)) > 0) {
		sha256_hash_update(&context, buffer, readSize);
		processed += readSize;
		if (callback) callback(processed, total, userData);
	}
	if (ferror(file)) success = false;
	if (fclose(file) != 0) success = false;
	if (!success) return false;
	sha256_hash_final(&context, output);
	return true;
}

bool sha256_calculate_minizip_entry(unzFile* zipFile, char output[65], uint64_t totalSize, Sha256ProgressCallback callback, void* userData) {
	if (!zipFile || !output) return false;
	output[0] = '\0';
	unsigned char buffer[8 * 1024];
	Sha256Context context;
	sha256_hash_init(&context);
	uint64_t processed = 0;
	int readSize;
	while ((readSize = unzReadCurrentFile(*zipFile, buffer, sizeof(buffer))) > 0) {
		sha256_hash_update(&context, buffer, (size_t)readSize);
		processed += (uint64_t)readSize;
		if (callback) callback(processed, totalSize, userData);
	}
	if (readSize < 0) return false;
	sha256_hash_final(&context, output);
	return true;
}
