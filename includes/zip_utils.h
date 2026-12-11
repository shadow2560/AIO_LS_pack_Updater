#ifndef _ZIP_UTILS_H_
#define _ZIP_UTILS_H_

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

bool zip_validate_entry_path(const char* name, bool* isDirectory);

#ifdef __cplusplus
}
#endif

#endif
