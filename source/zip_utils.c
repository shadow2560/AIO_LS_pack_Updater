#include <string.h>
#include <switch.h>
#include "zip_utils.h"

bool zip_validate_entry_path(const char* name, bool* isDirectory) {
	if (!name || !*name || !isDirectory || name[0] == '/') return false;
	const size_t length = strlen(name);
	if (length >= FS_MAX_PATH) return false;
	for (const unsigned char* p = (const unsigned char*)name; *p; ++p) {
		if (*p < 32 || *p == 127 || *p == '\\' || *p == ':' || *p == '*' || *p == '?' ||
			*p == '"' || *p == '<' || *p == '>' || *p == '|') return false;
	}
	*isDirectory = name[length - 1] == '/';
	const char* segment = name;
	for (const char* p = name; ; ++p) {
		if (*p == '/' || *p == '\0') {
			const size_t segmentLength = (size_t)(p - segment);
			if (segmentLength == 0 && *p == '/') return false;
			if ((segmentLength == 1 && segment[0] == '.') ||
				(segmentLength == 2 && segment[0] == '.' && segment[1] == '.') ||
				(segmentLength && (segment[segmentLength - 1] == '.' || segment[segmentLength - 1] == ' '))) return false;
			if (*p == '\0') break;
			segment = p + 1;
		}
	}
	return true;
}
