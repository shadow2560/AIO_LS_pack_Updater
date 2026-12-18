#include <algorithm>
#include <dirent.h>
#include <stdio.h>
#include <string>
#include <string.h>
#include <sys/stat.h>
#include <vector>
#include <strings.h>

#include "PayloadManager.hpp"
#include "TextWindow.hpp"
#include "hb_translate.hpp"
#include "main_util.h"

namespace {
	static const char* PAYLOAD_DIRECTORY = "/bootloader/payloads";

	struct PayloadEntry {
		std::string name;
		std::string path;
	};

	static bool has_bin_extension(const char* name) {
		const size_t length = name ? strlen(name) : 0;
		return length > 4 && strcasecmp(name + length - 4, ".bin") == 0;
	}
}

PayloadSelectionResult select_payload(std::string& payloadPath) {
	payloadPath.clear();
	DIR* directory = opendir(PAYLOAD_DIRECTORY);
	if (!directory) {
		debug_log_write("PayloadManager: impossible d'ouvrir %s.\n", PAYLOAD_DIRECTORY);
		return PayloadSelectionError;
	}

	std::vector<PayloadEntry> entries;
	struct dirent* item = NULL;
	while ((item = readdir(directory)) != NULL) {
		if (!has_bin_extension(item->d_name)) continue;
		if (strcmp(item->d_name, ".") == 0 || strcmp(item->d_name, "..") == 0) continue;
		char fullPath[FS_MAX_PATH];
		const int length = snprintf(fullPath, sizeof(fullPath), "%s/%s", PAYLOAD_DIRECTORY, item->d_name);
		if (length < 0 || (size_t)length >= sizeof(fullPath)) continue;
		struct stat info = {};
		if (lstat(fullPath, &info) != 0 || !S_ISREG(info.st_mode)) continue;
		PayloadEntry entry;
		entry.name = item->d_name;
		entry.path = fullPath;
		entries.push_back(entry);
	}
	closedir(directory);

	if (entries.empty()) {
		debug_log_write("PayloadManager: aucun payload .bin exploitable dans %s.\n", PAYLOAD_DIRECTORY);
		return PayloadSelectionEmpty;
	}

	std::sort(entries.begin(), entries.end(), [](const PayloadEntry& left, const PayloadEntry& right) {
		return strcasecmp(left.name.c_str(), right.name.c_str()) < 0;
	});

	std::vector<std::string> labels;
	labels.reserve(entries.size());
	for (size_t i = 0; i < entries.size(); ++i)
		labels.push_back(entries[i].name);

	const int selected = TextWindow::Select(language_vars["lng_payload_selector_title"],
		language_vars["lng_payload_selector_window_title"], labels,
		language_vars["lng_payload_selector_help"], true);
	if (selected < 0 || (size_t)selected >= entries.size())
		return PayloadSelectionCancelled;

	payloadPath = entries[(size_t)selected].path;
	debug_log_write("PayloadManager: payload sélectionné: %s.\n", payloadPath.c_str());
	return PayloadSelectionSelected;
}
