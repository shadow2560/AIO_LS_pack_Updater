#include <switch.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>
#include <algorithm>
#include <minizip/unzip.h>

#include "FirmwareManager.hpp"
#include "TextWindow.hpp"
#include "download.hpp"
#include "main_util.h"
#include "hb_translate.hpp"
#include "ini_hekate_configs_parse.h"
#include "screenreader/ScreenReader.hpp"

extern PadState pad;
extern void printDisplay(const char* text, ...);

namespace {
	static const long FIRMWARE_LIST_MAX_SIZE = 1024 * 1024;
	static const char* FIRMWARE_DOWNLOAD_PATH = "/switch/AIO_LS_pack_Updater/firmware_download.zip";
	static const char* FIRMWARE_ROOT_PATH = "/firmwares";

	struct FirmwareZipPath {
		std::string path;
		bool directory;
	};

	bool remove_firmware_download(void) {
		if (remove(FIRMWARE_DOWNLOAD_PATH) == 0 || errno == ENOENT) return true;
		debug_log_write("FirmwareManager: impossible de supprimer l'archive temporaire %s (errno=%d).\n",
			FIRMWARE_DOWNLOAD_PATH, errno);
		return false;
	}

	bool valid_firmware_name(const char* value) {
		// Le nom de section INI est un simple nom de dossier sous /firmwares.
		if (!value || !*value || strcmp(value, ".") == 0 || strcmp(value, "..") == 0) return false;
		const size_t length = strlen(value);
		if (value[length - 1] == '.' || value[length - 1] == ' ') return false;
		for (const unsigned char* p = (const unsigned char*)value; *p; p++) {
			if (*p < 32 || *p == 127 || *p == '/' || *p == '\\' || *p == ':' || *p == '*' ||
				*p == '?' || *p == '\"' || *p == '<' || *p == '>' || *p == '|') return false;
		}
		return true;
	}

	bool valid_sha256(const char* value) {
		if (!value || !*value) return true;
		if (strlen(value) != 64) return false;
		for (size_t i = 0; i < 64; i++) {
			const char c = value[i];
			if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
				return false;
		}
		return true;
	}

	bool valid_https_url(const std::string& value) {
		if (value.size() < 8) return false;
		static const char scheme[] = "https://";
		for (size_t i = 0; i < sizeof(scheme) - 1; ++i) {
			char c = value[i];
			if (c >= 'A' && c <= 'Z') c = (char)(c + ('a' - 'A'));
			if (c != scheme[i]) return false;
		}
		return value.size() > 8;
	}

	bool same_firmware_name(const std::string& first, const std::string& second) {
		if (first.size() != second.size()) return false;
		for (size_t i = 0; i < first.size(); ++i) {
			unsigned char a = (unsigned char)first[i];
			unsigned char b = (unsigned char)second[i];
			if (a >= 'A' && a <= 'Z') a = (unsigned char)(a + ('a' - 'A'));
			if (b >= 'A' && b <= 'Z') b = (unsigned char)(b + ('a' - 'A'));
			if (a != b) return false;
		}
		return true;
	}

	bool append_firmware_ini_entry(const std::string& name, const std::string& url,
		const std::string& sha256, std::vector<FirmwareChoice>& entries) {
		if (!valid_firmware_name(name.c_str())) {
			debug_log_write("FirmwareManager: section INI ignorée (nom invalide): %s.\n", name.c_str());
			return true;
		}
		if (!valid_https_url(url)) {
			debug_log_write("FirmwareManager: section INI ignorée (URL HTTPS absente ou invalide): %s.\n", name.c_str());
			return true;
		}
		if (!valid_sha256(sha256.empty() ? NULL : sha256.c_str())) {
			debug_log_write("FirmwareManager: section INI ignorée (SHA-256 invalide): %s.\n", name.c_str());
			return true;
		}
		for (size_t i = 0; i < entries.size(); ++i) {
			if (same_firmware_name(entries[i].name, name)) {
				debug_log_write("FirmwareManager: section INI ignorée (nom dupliqué): %s.\n", name.c_str());
				return true;
			}
		}
		FirmwareChoice entry;
		entry.name = name;
		entry.url = url;
		entry.sha256 = sha256;
		entries.push_back(entry);
		return true;
	}

	bool same_firmware_key(const char* first, const char* second) {
		if (!first || !second) return false;
		while (*first && *second) {
			unsigned char a = (unsigned char)*first++;
			unsigned char b = (unsigned char)*second++;
			if (a >= 'A' && a <= 'Z') a = (unsigned char)(a + ('a' - 'A'));
			if (b >= 'A' && b <= 'Z') b = (unsigned char)(b + ('a' - 'A'));
			if (a != b) return false;
		}
		return *first == '\0' && *second == '\0';
	}

	const char* find_firmware_ini_value(const Section& section, const char* key) {
		const char* result = NULL;
		for (size_t i = 0; i < section.numKeyValues; ++i) {
			if (same_firmware_key(section.keyValues[i].key, key))
				result = section.keyValues[i].value;
		}
		return result;
	}

	std::string firmware_ini_value(const char* value) {
		if (!value) return std::string();
		std::string result(value);
		if (result.size() >= 2 && result.front() == '"' && result.back() == '"')
			result = result.substr(1, result.size() - 2);
		return result;
	}

	std::string normalize_firmware_sha256(std::string value) {
		if (value.size() == 71 && value[6] == ':') {
			static const char prefix[] = "sha256";
			bool hasPrefix = true;
			for (size_t i = 0; i < 6; ++i) {
				char c = value[i];
				if (c >= 'A' && c <= 'Z') c = (char)(c + ('a' - 'A'));
				if (c != prefix[i]) hasPrefix = false;
			}
			if (hasPrefix) value.erase(0, 7);
		}
		return value;
	}

	bool parse_firmware_ini(const char* buffer, size_t bufferSize, std::vector<FirmwareChoice>& entries) {
		IniData iniData = {NULL, 0};
		if (!parseIniBuffer(buffer, bufferSize, "firmwares_list.ini", &iniData, false)) {
			debug_log_write("FirmwareManager: le parseur INI Hekate n'a pas pu analyser le catalogue en mémoire.\n");
			freeIniData(&iniData);
			return false;
		}

		for (size_t i = 0; i < iniData.numSections; ++i) {
			const Section& section = iniData.sections[i];
			const std::string name = firmware_ini_value(section.section);
			std::string url = firmware_ini_value(find_firmware_ini_value(section, "url"));
			std::string sha256 = firmware_ini_value(find_firmware_ini_value(section, "sha256"));
			if (url.empty()) {
				const char* alternateUrl = find_firmware_ini_value(section, "download_url");
				if (!alternateUrl)
					alternateUrl = find_firmware_ini_value(section, "browser_download_url");
				if (alternateUrl)
					url = firmware_ini_value(alternateUrl);
			}
			sha256 = normalize_firmware_sha256(sha256);
			append_firmware_ini_entry(name, url, sha256, entries);
		}

		const size_t parsedSections = iniData.numSections;
		freeIniData(&iniData);
		debug_log_write("FirmwareManager: parseur Hekate : %lu section(s) analysée(s), %lu entrée(s) valide(s).\n",
			(unsigned long)parsedSections, (unsigned long)entries.size());
		return true;
	}

	void sha256_to_hex(const unsigned char hash[32], char output[65]) {
		static const char hex[] = "0123456789abcdef";
		for (size_t i = 0; i < 32; ++i) {
			output[i * 2] = hex[hash[i] >> 4];
			output[i * 2 + 1] = hex[hash[i] & 0x0F];
		}
		output[64] = '\0';
	}

	bool calculate_firmware_file_sha256(const char* path, char output[65], bool announceProgress) {
		if (!path || !output) return false;
		output[0] = '\0';
		FILE* file = fopen(path, "rb");
		if (!file) return false;
		struct stat fileStat = {};
		const bool hasSize = stat(path, &fileStat) == 0 && fileStat.st_size > 0;
		const unsigned long long totalSize = hasSize ? (unsigned long long)fileStat.st_size : 0;
		unsigned long long processed = 0;
		unsigned int lastSpeechPercent = 0;
		unsigned char buffer[32 * 1024];
		unsigned char hash[32];
		Sha256Context context;
		sha256ContextCreate(&context);
		bool success = true;
		size_t readSize;
		while ((readSize = fread(buffer, 1, sizeof(buffer), file)) > 0) {
			sha256ContextUpdate(&context, buffer, readSize);
			processed += readSize;
			ScreenReader::PollInput(&pad);
			if (announceProgress && hasSize) {
				const unsigned int percent = (unsigned int)((processed * 100ULL) / totalSize);
				if (percent >= lastSpeechPercent + 25 || processed == totalSize) {
					char progressMessage[128];
					snprintf(progressMessage, sizeof(progressMessage), language_vars["lng_firmware_sha256_progress"].c_str(), percent);
					ScreenReader::SpeakContextAfterCurrent(language_vars["lng_screenreader_context_operation"],
						progressMessage, "");
					lastSpeechPercent = percent;
				}
			}
		}
		if (ferror(file)) success = false;
		if (fclose(file) != 0) success = false;
		if (!success) return false;
		sha256ContextGetHash(&context, hash);
		sha256_to_hex(hash, output);
		if (announceProgress && (!hasSize || lastSpeechPercent < 100)) {
			char progressMessage[128];
			snprintf(progressMessage, sizeof(progressMessage), language_vars["lng_firmware_sha256_progress"].c_str(), 100U);
			ScreenReader::SpeakContextAfterCurrent(language_vars["lng_screenreader_context_operation"],
				progressMessage, "");
		}
		return true;
	}

	bool make_directories(const char* path) {
		char buffer[FS_MAX_PATH];
		const size_t length = strlen(path);
		if (!length || length >= sizeof(buffer)) return false;
		memcpy(buffer, path, length + 1);
		for (size_t i = 1; i < length; i++) {
			if (buffer[i] == '/') {
				buffer[i] = '\0';
				if (mkdir(buffer, 0777) != 0 && errno != EEXIST) return false;
				buffer[i] = '/';
			}
		}
		if (mkdir(buffer, 0777) != 0 && errno != EEXIST) return false;
		struct stat st;
		return stat(buffer, &st) == 0 && S_ISDIR(st.st_mode);
	}

	bool safe_zip_entry(const char* name, bool& isDirectory) {
		if (!name || !*name || name[0] == '/') return false;
		const size_t length = strlen(name);
		if (length >= FS_MAX_PATH) return false;
		for (const unsigned char* p = (const unsigned char*)name; *p; ++p) {
			if (*p < 32 || *p == 127 || *p == '\\' || *p == ':' || *p == '*' || *p == '?' ||
				*p == '\"' || *p == '<' || *p == '>' || *p == '|') return false;
		}
		isDirectory = name[length - 1] == '/';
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

	bool extract_firmware_zip(const char* zipPath, const char* destination) {
		unzFile archive = unzOpen64(zipPath);
		if (!archive) return false;
		unz_global_info64 globalInfo = {};
		if (unzGetGlobalInfo64(archive, &globalInfo) != UNZ_OK || !globalInfo.number_entry ||
			globalInfo.number_entry > 50000 || unzGoToFirstFile(archive) != UNZ_OK) {
			unzClose(archive);
			return false;
		}
		std::vector<FirmwareZipPath> paths;
		paths.reserve((size_t)globalInfo.number_entry);
		size_t totalPathBytes = 0;

		// Premier passage : valider toutes les entrees et verifier l'espace SD
		// disponible avant de commencer l'extraction.
		ZPOS64_T totalUncompressed = 0;
		char entryName[FS_MAX_PATH];
		for (ZPOS64_T i = 0; i < globalInfo.number_entry; ++i) {
			unz_file_info64 info = {};
			entryName[0] = '\0';
			if (unzGetCurrentFileInfo64(archive, &info, entryName, sizeof(entryName), NULL, 0, NULL, 0) != UNZ_OK ||
				info.size_filename >= sizeof(entryName)) {
				unzClose(archive);
				return false;
			}
			entryName[info.size_filename] = '\0';
			if (strlen(entryName) != info.size_filename || (info.flag & (1 | 0x40))) {
				unzClose(archive);
				return false;
			}
			bool isDirectory = false;
			if (!safe_zip_entry(entryName, isDirectory)) {
				unzClose(archive);
				return false;
			}
			const unsigned int unixMode = (unsigned int)(info.external_fa >> 16);
			const unsigned int fileType = unixMode & S_IFMT;
			if ((fileType != 0 && fileType != S_IFREG && fileType != S_IFDIR) ||
				(fileType == S_IFDIR && !isDirectory) || (fileType == S_IFREG && isDirectory) ||
				(isDirectory && info.uncompressed_size != 0)) {
				unzClose(archive);
				return false;
			}
			totalPathBytes += info.size_filename;
			if (totalPathBytes > 2 * 1024 * 1024) {
				unzClose(archive);
				return false;
			}
			FirmwareZipPath path;
			path.path.assign(entryName, info.size_filename);
			if (isDirectory) path.path.resize(path.path.size() - 1);
			for (size_t j = 0; j < path.path.size(); ++j) {
				unsigned char c = (unsigned char)path.path[j];
				if (c >= 'A' && c <= 'Z') path.path[j] = (char)(c + ('a' - 'A'));
			}
			path.directory = isDirectory;
			paths.push_back(path);
			if (info.uncompressed_size > (ZPOS64_T)(~(ZPOS64_T)0) - totalUncompressed) {
				unzClose(archive);
				return false;
			}
			totalUncompressed += info.uncompressed_size;
			if (i + 1 < globalInfo.number_entry && unzGoToNextFile(archive) != UNZ_OK) {
				unzClose(archive);
				return false;
			}
		}
		std::sort(paths.begin(), paths.end(), [](const FirmwareZipPath& a, const FirmwareZipPath& b) {
			return a.path < b.path;
		});
		for (size_t i = 1; i < paths.size(); ++i) {
			const std::string& previous = paths[i - 1].path;
			const std::string& current = paths[i].path;
			if (previous == current || (!paths[i - 1].directory && current.size() > previous.size() &&
				current.compare(0, previous.size(), previous) == 0 && current[previous.size()] == '/')) {
			unzClose(archive);
			return false;
			}
		}

		FsFileSystem* sdFs = fsdevGetDeviceFileSystem("sdmc");
		s64 freeBytes = 0;
		if (!sdFs || R_FAILED(fsFsGetFreeSpace(sdFs, "/", &freeBytes))) {
			debug_log_write("FirmwareManager: impossible de determiner l'espace libre sur la SD.\n");
			unzClose(archive);
			return false;
		}
		if (freeBytes < 0 || totalUncompressed > (ZPOS64_T)freeBytes ||
			(ZPOS64_T)freeBytes - totalUncompressed < 2 * 1024 * 1024) {
			debug_log_write("FirmwareManager: espace SD insuffisant pour extraire l'archive (%llu octets requis).\n",
				(unsigned long long)totalUncompressed);
			unzClose(archive);
			return false;
		}

		if (unzGoToFirstFile(archive) != UNZ_OK) {
			unzClose(archive);
			return false;
		}
		bool success = true;
		char outputPath[FS_MAX_PATH];
		char buffer[32 * 1024];
		ZPOS64_T processedUncompressed = 0;
		unsigned int lastExtractionPercent = 0;
		unsigned int lastExtractionSpeechPercent = 0;
		printDisplay(language_vars["lng_firmware_extract_started"].c_str());
		printDisplay("\n");
		ScreenReader::SpeakContextAfterCurrent(language_vars["lng_screenreader_context_extraction"],
			language_vars["lng_firmware_extract_started"], "");
		for (ZPOS64_T i = 0; success && i < globalInfo.number_entry; ++i) {
			unz_file_info64 info = {};
			entryName[0] = '\0';
			if (unzGetCurrentFileInfo64(archive, &info, entryName, sizeof(entryName), NULL, 0, NULL, 0) != UNZ_OK ||
				info.size_filename >= sizeof(entryName)) {
				success = false;
				break;
			}
			entryName[info.size_filename] = '\0';
			bool isDirectory = false;
			if (strlen(entryName) != info.size_filename || !safe_zip_entry(entryName, isDirectory)) {
				success = false;
				break;
			}
			const int written = snprintf(outputPath, sizeof(outputPath), "%s/%s", destination, entryName);
			if (written < 0 || (size_t)written >= sizeof(outputPath)) {
				success = false;
				break;
			}
			if (isDirectory) {
				if (!make_directories(outputPath)) success = false;
			} else {
				char parent[FS_MAX_PATH];
				strncpy(parent, outputPath, sizeof(parent) - 1);
				parent[sizeof(parent) - 1] = '\0';
				char* slash = strrchr(parent, '/');
				if (!slash) { success = false; break; }
				*slash = '\0';
				if (!make_directories(parent) || unzOpenCurrentFile(archive) != UNZ_OK) {
					success = false;
					break;
				}
				FILE* output = fopen(outputPath, "wb");
				if (!output) {
					unzCloseCurrentFile(archive);
					success = false;
					break;
				}
				Sha256Context sourceHash;
				sha256ContextCreate(&sourceHash);
				int readSize;
				bool writeSuccess = true;
				while ((readSize = unzReadCurrentFile(archive, buffer, sizeof(buffer))) > 0) {
					sha256ContextUpdate(&sourceHash, buffer, (size_t)readSize);
					processedUncompressed += (ZPOS64_T)readSize;
					if (fwrite(buffer, 1, (size_t)readSize, output) != (size_t)readSize) {
						writeSuccess = false;
						break;
					}
					ScreenReader::PollInput(&pad);
					if (totalUncompressed) {
						const unsigned int percent = (unsigned int)((processedUncompressed * 100ULL) / totalUncompressed);
						if (percent >= lastExtractionPercent + 5 || processedUncompressed == totalUncompressed) {
							lastExtractionPercent = percent;
							printDisplay(language_vars["lng_firmware_extract_progress"].c_str(), percent);
							printDisplay("\n");
							if (percent >= lastExtractionSpeechPercent + 20 || processedUncompressed == totalUncompressed) {
								char progressMessage[128];
								snprintf(progressMessage, sizeof(progressMessage), language_vars["lng_firmware_extract_progress"].c_str(), percent);
								ScreenReader::SpeakContextAfterCurrent(language_vars["lng_screenreader_context_extraction"],
									progressMessage, "");
								lastExtractionSpeechPercent = percent;
							}
						}
					}
				}
				if (readSize < 0) writeSuccess = false;
				if (fflush(output) != 0) writeSuccess = false;
				if (fclose(output) != 0) writeSuccess = false;
				// unzCloseCurrentFile also checks the entry CRC.
				if (unzCloseCurrentFile(archive) != UNZ_OK) writeSuccess = false;
				unsigned char sourceHashBytes[32];
				char expectedSha256[65] = "";
				if (writeSuccess) {
					sha256ContextGetHash(&sourceHash, sourceHashBytes);
					sha256_to_hex(sourceHashBytes, expectedSha256);
				}
				char actualSha256[65] = "";
				if (!writeSuccess || !calculate_firmware_file_sha256(outputPath, actualSha256, false) ||
					strcmp(expectedSha256, actualSha256) != 0) {
					debug_log_write("FirmwareManager: vérification SHA-256 après extraction échouée pour %s.\n", outputPath);
					success = false;
				}
			}
			if (i + 1 < globalInfo.number_entry && unzGoToNextFile(archive) != UNZ_OK) success = false;
		}
		if (unzClose(archive) != UNZ_OK) success = false;
		if (success) {
			printDisplay(language_vars["lng_firmware_extract_finished"].c_str());
			printDisplay("\n");
			ScreenReader::SpeakContextAfterCurrent(language_vars["lng_screenreader_context_extraction"],
				language_vars["lng_firmware_extract_finished"], "");
		} else {
			ScreenReader::SpeakContextAfterCurrent(language_vars["lng_screenreader_context_extraction"],
				language_vars["lng_screenreader_extraction_failed"], "");
		}
		return success;
	}
}

FirmwareSelectionResult select_external_firmware(FirmwareChoice& choice) {
	choice = FirmwareChoice();
	const char* listUrl = beta_mode ? firmware_list_url_beta : firmware_list_url;
	if (!listUrl || !*listUrl) {
		debug_log_write("FirmwareManager: URL de la liste INI absente.\n");
		return FirmwareSelectionError;
	}
	MemoryStruct_t catalog = {NULL, 0, (size_t)FIRMWARE_LIST_MAX_SIZE};
	if (!downloadInMemory((char*)listUrl, &catalog, OFF, true)) {
		debug_log_write("FirmwareManager: échec du téléchargement en mémoire ou taille invalide de la liste INI.\n");
		free(catalog.memory);
		return FirmwareSelectionError;
	}

	std::vector<FirmwareChoice> entries;
	if (!parse_firmware_ini(catalog.memory, catalog.size, entries)) {
		debug_log_write("FirmwareManager: échec de lecture ou d'analyse du catalogue INI.\n");
		free(catalog.memory);
		return FirmwareSelectionError;
	}
	free(catalog.memory);
	catalog.memory = NULL;
	std::vector<std::string> labels;
	labels.push_back(language_vars["lng_firmware_use_pack"]);
	for (size_t i = 0; i < entries.size(); ++i)
		labels.push_back(entries[i].name);
	if (entries.empty()) {
		debug_log_write("FirmwareManager: aucune entrée valide dans la liste INI.\n");
		return FirmwareSelectionError;
	}

	const int selected = TextWindow::Select(language_vars["lng_firmware_selector_title"],
		language_vars["lng_firmware_selector_window_title"], labels);
	if (selected <= 0)
		return selected == 0 ? FirmwareSelectionPack : FirmwareSelectionError;
	if ((size_t)selected > entries.size())
		return FirmwareSelectionError;
	choice = entries[(size_t)selected - 1];
	debug_log_write("FirmwareManager: firmware externe sélectionné: %s.\n", choice.name.c_str());
	return FirmwareSelectionExternal;
}

bool prepare_external_firmware(const FirmwareChoice& choice, std::string& firmwarePath) {
	firmwarePath.clear();
	if (!valid_firmware_name(choice.name.c_str()) || choice.url.compare(0, 8, "https://") != 0 ||
		!valid_sha256(choice.sha256.empty() ? NULL : choice.sha256.c_str())) return false;
	char destination[FS_MAX_PATH];
	const int pathLength = snprintf(destination, sizeof(destination), "%s/%s", FIRMWARE_ROOT_PATH, choice.name.c_str());
	if (pathLength < 0 || (size_t)pathLength >= sizeof(destination)) return false;
	if (!remove_firmware_download()) return false;
	if (!downloadFile(choice.url.c_str(), FIRMWARE_DOWNLOAD_PATH, OFF, true)) {
		remove_firmware_download();
		return false;
	}
	if (!choice.sha256.empty()) {
		char actualSha256[65] = "";
		debug_log_write("FirmwareManager: vérification SHA-256 de %s.\n", choice.name.c_str());
		printDisplay(language_vars["lng_calculate_sha256_of_downloaded_file"].c_str());
		printDisplay("\n");
		ScreenReader::SpeakContextAfterCurrent(language_vars["lng_screenreader_context_operation"],
			language_vars["lng_calculate_sha256_of_downloaded_file"], "");
		if (!calculate_firmware_file_sha256(FIRMWARE_DOWNLOAD_PATH, actualSha256, true) || strlen(actualSha256) != 64 ||
			strcmp_ignore_case(choice.sha256.c_str(), actualSha256) != true) {
			debug_log_write("FirmwareManager: SHA-256 incorrect pour %s (attendu=%s, obtenu=%s).\n",
				choice.name.c_str(), choice.sha256.c_str(), actualSha256);
			remove_firmware_download();
			return false;
		}
		printDisplay(language_vars["lng_firmware_sha256_finished"].c_str());
		printDisplay("\n");
		ScreenReader::SpeakContextAfterCurrent(language_vars["lng_screenreader_context_operation"],
			language_vars["lng_firmware_sha256_finished"], "");
	}
	// Create the dedicated root before touching the selected firmware folder.
	if (!make_directories(FIRMWARE_ROOT_PATH)) {
		remove_firmware_download();
		return false;
	}
	// Ne supprimer l'ancienne extraction qu'une fois le nouvel ZIP téléchargé
	// et, lorsqu'elle existe, son empreinte vérifiée.
	DIR* oldDirectory = opendir(destination);
	if (oldDirectory) {
		closedir(oldDirectory);
		if (remove_directory(destination) != 0) {
			remove_firmware_download();
			return false;
		}
	} else {
		struct stat st;
		if (stat(destination, &st) == 0) {
			remove_firmware_download();
			return false;
		}
	}
	if (!make_directories(destination) || !extract_firmware_zip(FIRMWARE_DOWNLOAD_PATH, destination)) {
		debug_log_write("FirmwareManager: extraction du firmware %s impossible.\n", choice.name.c_str());
		if (remove_directory(destination) != 0)
			debug_log_write("FirmwareManager: nettoyage incomplet du dossier %s après échec.\n", destination);
		remove_firmware_download();
		return false;
	}
	if (!remove_firmware_download()) {
		debug_log_write("FirmwareManager: firmware extrait mais archive temporaire toujours présente.\n");
		return false;
	}
	firmwarePath = destination;
	debug_log_write("FirmwareManager: firmware %s extrait dans %s.\n", choice.name.c_str(), destination);
	return true;
}
