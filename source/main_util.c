#include <stdio.h>
#include <ctype.h>
#include <stdarg.h>
#include <unistd.h> // chdir
#include <dirent.h> // mkdir
#include <string.h>
#include <stdlib.h>
#include <assert.h>
#include <time.h>
#include <errno.h>
#include <sys/stat.h>
#include <minizip/unzip.h>
#include <switch.h>

#include "main_util.h"
#include "DebugConfig.h"

extern void screenreader_poll_input(void);

bool debug_enabled = true;
bool beta_mode = false;
PrintConsole menu_console;
PrintConsole logs_console;
static PrintConsole* active_console = NULL;

PrintConsole* select_console(PrintConsole* console) {
	PrintConsole* previous = consoleSelect(console);
	active_console = console ? console : consoleGetDefault();
	return previous;
}

PrintConsole* get_active_console(void) {
	return active_console;
}

char CFW_URL[1003] = "https://github.com/shadow2560/switch_AIO_LS_pack/releases/latest/download/Switch_AIO_LS_pack.zip";
// char CFW_URL[1003] = "https://ls-atelier-tutos.fr/files/Switch_AIO_LS_pack/Switch_AIO_LS_pack.zip";
char pack_sha256_url[1003] = "https://ls-atelier-tutos.fr/files/Switch_AIO_LS_pack/sha256_pack.txt";
char pack_changelog_url[1003] = "https://ls-atelier-tutos.fr/files/Switch_AIO_LS_pack/changelog.html";
char CFW_URL_beta[1003] = "https://github.com/shadow2560/switch_AIO_LS_pack/archive/refs/heads/main.zip";
char pack_sha256_url_beta[1003] = "https://ls-atelier-tutos.fr/files/Switch_AIO_LS_pack/sha256_pack_beta.txt";
char pack_changelog_url_beta[1003] = "https://raw.githubusercontent.com/shadow2560/switch_AIO_LS_pack/refs/heads/main/changelog.md";
char pack_custom_files_url[1003] = "";
char pack_custom_files_url_beta[1003] = "";
char pack_custom_files_sha256_url[1003] = "";
char pack_custom_files_sha256_url_beta[1003] = "";
char pack_custom_files_subfolder_in_zip[FS_MAX_PATH] = "";
char pack_custom_files_subfolder_in_zip_beta[FS_MAX_PATH] = "";
s64 pack_custom_files_size = 10000000;
s64 pack_custom_files_size_beta = 10000000;
char pack_version_url[1003] = "https://ls-atelier-tutos.fr/files/Switch_AIO_LS_pack/pack_version.txt";
char pack_version_url_beta[1003] = "https://github.com/shadow2560/switch_AIO_LS_pack/raw/main/pack_version.txt";
char pack_version_local_filepath[FS_MAX_PATH] = "/pack_version.txt";
char pack_version_local_filepath_beta[FS_MAX_PATH] = "/pack_version.txt";
char subfolder_in_zip[FS_MAX_PATH] = "";
char subfolder_in_zip_beta[FS_MAX_PATH] = "switch_AIO_LS_pack-main/";
s64 pack_size = 1000000000;
s64 pack_size_beta = 1000000000;
char APP_URL[1003] = "https://ls-atelier-tutos.fr/files/Switch_AIO_LS_pack/AIO_LS_pack_Updater.nro";
char app_sha256_url[1003] = "https://ls-atelier-tutos.fr/files/Switch_AIO_LS_pack/sha256_AIO_LS_pack_Updater.txt";
char app_version_url[1003] = "https://ls-atelier-tutos.fr/files/Switch_AIO_LS_pack/app_version.txt";
char APP_URL_beta[1003] = "https://github.com/shadow2560/switch_AIO_LS_pack/raw/main/switch/AIO_LS_pack_Updater/AIO_LS_pack_Updater.nro";
char app_sha256_url_beta[1003] = "https://github.com/shadow2560/switch_AIO_LS_pack/raw/main/sha256_AIO_LS_pack_Updater.txt";
char app_version_url_beta[1003] = "https://github.com/shadow2560/switch_AIO_LS_pack/raw/main/app_version.txt";
char firmware_path[FS_MAX_PATH] = "/dernier_firmware_compatible";
char firmware_path_beta[FS_MAX_PATH] = "/dernier_firmware_compatible";
char firmware_list_url[1003] = "https://raw.githubusercontent.com/shadow2560/AIO_LS_pack_Updater/refs/heads/master/firmwares_list.ini";
char firmware_list_url_beta[1003] = "https://raw.githubusercontent.com/shadow2560/AIO_LS_pack_Updater/refs/heads/master/firmwares_list.ini";
char atmo_logo_dir[FS_MAX_PATH] = "logo";
char atmo_logo_dir_beta[FS_MAX_PATH] = "logo";
char hekate_nologo_file_path[FS_MAX_PATH] = "romfs:/nologo/hekate_ipl.ini";
char hekate_nologo_file_path_beta[FS_MAX_PATH] = "romfs:/nologo/hekate_ipl.ini";
int pack_files_in_zip_sha256_verify_before_copy_param = 1;
int pack_files_in_zip_sha256_verify_before_copy_param_beta = 1;
int exit_mode_param = 0;
int exit_mode_param_beta = 0;
int install_pack_hekate_autoboot_choice_time = 0;
int install_pack_hekate_autoboot_choice_time_beta = 0;
int debug_enabled_param = 0;
int debug_enabled_param_beta = 0;

int hekate_autoboot = 0;
int hekate_autoboot_lineno = -1;
int hekate_autoboot_config = 0;
int hekate_autoboot_config_lineno = -1;
bool autoconfig_enabled = false;

/* Serializes access to the shared debug log from the main and worker threads. */
static Mutex debug_log_mutex;
static bool debug_log_runtime_enabled = true;
static unsigned int debug_log_consecutive_errors;
static FILE *debug_log_file;

/* Compile-time diagnostics must keep the journal active even when the
 * user-facing debug option is disabled in the configuration. */
static bool debug_log_is_enabled(void) {
#if SCREENREADER_DEBUG || MEMORY_DIAGNOSTICS || NXLINK_DEBUG
	return true;
#else
	return debug_enabled;
#endif
}

#define DEBUG_LOG_PATH "/switch/AIO_LS_pack_Updater/debug.log"
#define DEBUG_LOG_MAX_SIZE 0x400000U

static void debug_log_report_failure(void) {
	debug_log_consecutive_errors++;
	if (debug_log_consecutive_errors > 3)
		debug_log_runtime_enabled = false;
}

/* Preserve earlier sessions, but cap the file size like LockSmith-RCM. */
void debug_log_start() {
	static const char session_marker[] =
		"\n===== AIO_LS_pack_Updater new application session =====\n";
	long file_size;
	int failed = 0;

	if (!debug_log_is_enabled() || !debug_log_runtime_enabled)
		return;

	mutexLock(&debug_log_mutex);
	if (debug_log_file) {
		mutexUnlock(&debug_log_mutex);
		return;
	}

	debug_log_file = fopen(DEBUG_LOG_PATH, "a+");
	if (!debug_log_file) {
		failed = 1;
	} else {
		if (fseek(debug_log_file, 0, SEEK_END) != 0) {
			failed = 1;
		} else {
			file_size = ftell(debug_log_file);
			if (file_size < 0) {
				failed = 1;
			} else if ((unsigned long)file_size > DEBUG_LOG_MAX_SIZE) {
				if (fclose(debug_log_file) != 0)
					failed = 1;
				debug_log_file = NULL;
				if (!failed) {
					FILE *truncate_file = fopen(DEBUG_LOG_PATH, "w");
					if (!truncate_file || fclose(truncate_file) != 0)
						failed = 1;
				}
				if (!failed)
					debug_log_file = fopen(DEBUG_LOG_PATH, "a");
				if (!debug_log_file)
					failed = 1;
			}
		}
		if (!failed && debug_log_file) {
			if (fwrite(session_marker, 1, sizeof(session_marker) - 1, debug_log_file) != sizeof(session_marker) - 1 ||
				fflush(debug_log_file) != 0)
				failed = 1;
		}
	}
	if (failed) {
		if (debug_log_file) {
			fclose(debug_log_file);
			debug_log_file = NULL;
		}
		debug_log_report_failure();
	} else {
		debug_log_consecutive_errors = 0;
	}
	mutexUnlock(&debug_log_mutex);
}

/* Keep the log open for the whole application session to avoid repeated SD opens. */
void debug_log_write(const char *text, ...) {
	int write_result;
	int flush_result;
	va_list v;

	if (!debug_log_is_enabled() || !debug_log_runtime_enabled || !text)
		return;

	mutexLock(&debug_log_mutex);
	if (!debug_log_file) {
		debug_log_report_failure();
		mutexUnlock(&debug_log_mutex);
		return;
	}

	va_start(v, text);
	write_result = vfprintf(debug_log_file, text, v);
	va_end(v);
	/* Flush each message so diagnostics remain available after a crash. */
	flush_result = fflush(debug_log_file);
	if (write_result < 0 || flush_result != 0) {
		clearerr(debug_log_file);
		debug_log_report_failure();
	} else {
		debug_log_consecutive_errors = 0;
	}
	mutexUnlock(&debug_log_mutex);
}


void debug_log_stop() {
	int flush_result = 0;
	int close_result = 0;

	mutexLock(&debug_log_mutex);
	if (debug_log_file) {
		flush_result = fflush(debug_log_file);
		close_result = fclose(debug_log_file);
		debug_log_file = NULL;
	}
	if (flush_result != 0 || close_result != 0)
		debug_log_report_failure();
	mutexUnlock(&debug_log_mutex);
}

void to_lowercase(char *str) {
	if (!str) return;
	while (*str) {
		*str = tolower((unsigned char)*str);
		str++;
	}
}

void to_uppercase(char *str) {
	if (!str) return;
	while (*str) {
		*str = tolower((unsigned char)*str);
		str++;
	}
}

bool strcmp_ignore_case(const char *s1, const char *s2) {
	if (!s1 || !s2) return false;
	while (*s1 && *s2) {
		if (tolower((unsigned char)*s1) != tolower((unsigned char)*s2)) {
			return false;
		}
		s1++;
		s2++;
	}
	return true;
}

bool custom_cp(char *filein, char *fileout) {
	FILE *exein, *exeout;
	debug_log_write("Copie du fichier \"%s\" vers la destination \"%s\"\n", filein, fileout);
	exein = fopen(filein, "rb");
	if (exein == NULL) {
		/* handle error */
		perror("file open for reading");
		debug_log_write("Erreur d'ouverture du fichier source.\n");
		return false;
	}
	exeout = fopen(fileout, "wb");
	if (exeout == NULL) {
		/* handle error */
		perror("file open for writing");
		debug_log_write("Erreur d'ouverture du fichier cible.\n");
		return false;
	}
	size_t n, m;
	unsigned char buff[8192];
	do {
		n = fread(buff, 1, sizeof buff, exein);
		if (n) m = fwrite(buff, 1, n, exeout);
		else   m = 0;
	}
	while ((n > 0) && (n == m));
	if (m) {
		perror("copy");
		debug_log_write("Erreur de copie.\n");
		return false;
	}
	if (fclose(exeout)) {
		perror("close output file");
		debug_log_write("Erreur de fermeture du fichier source.\n");
		return false;
	}
	if (fclose(exein)) {
		perror("close input file");
		debug_log_write("Erreur de fermeture du fichier cible.\n");
		return false;
	}
	return true;
}

bool copy_directory_recursive(const char *source, const char *destination, bool include_source) {
	debug_log_write("Début de la copie récursive du répertoire \"%s\" vers \"%s\" (include_source: %d).\n", source, destination, include_source);

	struct stat statbuf;
	if (stat(source, &statbuf) != 0) {
		perror("stat source directory");
		debug_log_write("Erreur d'accès au répertoire source.\n");
		return false;
	}

	if (!S_ISDIR(statbuf.st_mode)) {
		fprintf(stderr, "Source is not a directory: %s\n", source);
		return false;
	}

	// Buffer pour le chemin racine
	char destination_root[FS_MAX_PATH];
	if (include_source) {
		const char *source_basename = strrchr(source, '/');
		if (!source_basename) source_basename = source;
		else source_basename++;

		if (snprintf(destination_root, FS_MAX_PATH, "%s/%s", destination, source_basename) >= FS_MAX_PATH) {
			fprintf(stderr, "Chemin destination trop long.\n");
			return false;
		}

		mkdir(destination_root, statbuf.st_mode);
	} else {
		strncpy(destination_root, destination, FS_MAX_PATH - 1);
		destination_root[FS_MAX_PATH - 1] = '\0'; // Toujours null-terminer
	}

	// Parcourir le contenu du répertoire source
	DIR *dir = opendir(source);
	if (!dir) {
		perror("opendir source");
		debug_log_write("Erreur d'ouverture du répertoire source.\n");
		return false;
	}

	struct dirent *entry;
	while ((entry = readdir(dir)) != NULL) {
		// Ignorer les entrées spéciales "." et ".."
		if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, "..")) {
			continue;
		}

		char source_path[FS_MAX_PATH];
		char destination_path[FS_MAX_PATH];

		// Construire les chemins source et destination
		if (snprintf(source_path, FS_MAX_PATH, "%s/%s", source, entry->d_name) >= FS_MAX_PATH ||
			snprintf(destination_path, FS_MAX_PATH, "%s/%s", destination_root, entry->d_name) >= FS_MAX_PATH) {
			fprintf(stderr, "Chemin trop long pour %s ou %s.\n", source, entry->d_name);
			closedir(dir);
			return false;
		}

		// Vérifier si l'entrée est un répertoire ou un fichier
		if (stat(source_path, &statbuf) == 0) {
			if (S_ISDIR(statbuf.st_mode)) {
				// Créer le sous-dossier dans la destination
				mkdir(destination_path, statbuf.st_mode);

				// Appel récursif pour copier le contenu du sous-dossier
				if (!copy_directory_recursive(source_path, destination_path, true)) {
					closedir(dir);
					return false;
				}
			} else if (S_ISREG(statbuf.st_mode)) {
				// Copier le fichier
				if (!custom_cp(source_path, destination_path)) {
					closedir(dir);
					return false;
				}
			}
		} else {
			perror("stat entry");
			debug_log_write("Erreur lors de l'analyse d'une entrée du répertoire source.\n");
		}
	}

	closedir(dir);
	return true;
}

#include <switch.h>
#include <string.h>
#include <stdio.h>

static bool to_sd_fs_path(const char *in, char *out, size_t out_sz) {
	if (!in || !out || out_sz < 2) return false;

	const char *p = in;
	if (strncmp(p, "sdmc:/", 6) == 0) {
		p += 5;
	}

	if (*p != '/') {
		int n = snprintf(out, out_sz, "/%s", p);
		if (n <= 0 || (size_t)n >= out_sz) return false;
	} else {
		int n = snprintf(out, out_sz, "%s", p);
		if (n <= 0 || (size_t)n >= out_sz) return false;
	}
	if (!strcmp(out, "/")) return false;
	const char *segment = out + 1;
	for (const char *cursor = segment; ; ++cursor) {
		if (*cursor == '/' || *cursor == '\0') {
			size_t segment_length = (size_t)(cursor - segment);
			if ((segment_length == 1 && segment[0] == '.') ||
				(segment_length == 2 && segment[0] == '.' && segment[1] == '.')) return false;
			if (*cursor == '\0') break;
			segment = cursor + 1;
		}
	}
	return true;
}

Result removeDir_on_sd(const char* path)
{
	if (!path) return MAKERESULT(Module_Libnx, LibnxError_BadInput);
	debug_log_write("Suppression du dossier \"%s\".\n", path);
    char fs_path[FS_MAX_PATH];
	if (!to_sd_fs_path(path, fs_path, sizeof(fs_path))) {
		return MAKERESULT(Module_Libnx, LibnxError_BadInput);
	}
	Result ret = 0;
	FsFileSystem *fs = fsdevGetDeviceFileSystem("sdmc");
	if (!fs) {
		debug_log_write("Erreur: filesystem sdmc non monté.\n");
		return MAKERESULT(Module_Libnx, LibnxError_NotInitialized);
	}
	FsDirEntryType entry_type = (FsDirEntryType)-1;
	Result entry_type_ret = fsFsGetEntryType(fs, fs_path, &entry_type);
	debug_log_write("FS bas niveau: chemin=\"%s\", GetEntryType rc=0x%08X, type=%d.\n",
		fs_path, entry_type_ret, (int)entry_type);
	ret = fsFsDeleteDirectoryRecursively(fs, fs_path);
	debug_log_write("FS bas niveau: DeleteDirectoryRecursively chemin=\"%s\", rc=0x%08X.\n",
		fs_path, ret);
	if (R_FAILED(ret)) {
		return ret;
	}
	return 0;
}

int remove_directory(const char *path) {
	if (!path || !*path) return -1;
	const size_t path_len = strlen(path);
	if (path_len >= FS_MAX_PATH || !strcmp(path, "/") || !strcmp(path, ".") ||
		!strcmp(path, "..") || !strcmp(path, "./") || !strcmp(path, "../") ||
		!strcmp(path, "sdmc:/") || !strcmp(path, "sdmc:") ||
		!strcmp(path, "/firmwares") || !strcmp(path, "firmwares") ||
		!strcmp(path, "sdmc:/firmwares") || path[path_len - 1] == '/') return -1;
	const char *segment = path;
	for (const char *cursor = path; ; ++cursor) {
		if (*cursor == '/' || *cursor == '\0') {
			const size_t segment_length = (size_t)(cursor - segment);
			if ((segment_length == 1 && segment[0] == '.') ||
				(segment_length == 2 && segment[0] == '.' && segment[1] == '.')) return -1;
			if (*cursor == '\0') break;
			segment = cursor + 1;
		}
	}

	struct stat root_stat;
	if (lstat(path, &root_stat) != 0 || !S_ISDIR(root_stat.st_mode) || S_ISLNK(root_stat.st_mode))
		return -1;

	debug_log_write("Suppression du dossier \"%s\".\n", path);
	DIR *d = opendir(path);
	if (!d) return -1;
	int result = 0;
	struct dirent *entry;
	char child_path[FS_MAX_PATH];
	for (;;) {
		errno = 0;
		entry = readdir(d);
		if (!entry) {
			if (errno != 0) result = -1;
			break;
		}
		if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, "..")) continue;
		screenreader_poll_input();
		const int child_len = snprintf(child_path, sizeof(child_path), "%s/%s", path, entry->d_name);
		if (child_len < 0 || (size_t)child_len >= sizeof(child_path)) {
			result = -1;
			break;
		}
		struct stat child_stat;
		if (lstat(child_path, &child_stat) != 0) {
			result = -1;
			break;
		}
		if (S_ISDIR(child_stat.st_mode) && !S_ISLNK(child_stat.st_mode)) {
			if (remove_directory(child_path) != 0) {
				result = -1;
				break;
			}
		} else if (unlink(child_path) != 0) {
			result = -1;
			break;
		}
	}
	if (closedir(d) != 0 && result == 0) result = -1;
	if (result == 0 && rmdir(path) != 0) result = -1;
	if (result != 0) debug_log_write("Echec de suppression du dossier \"%s\" (errno=%d).\n", path, errno);
	return result;
}

char * substr(char *s, int x, int y) {
	char * ret = (char*) malloc(strlen(s) + 1);
	char * p = ret;
	char * q = &s[x];

	assert(ret != NULL);

	while(x  < y) {
	*p++ = *q++;
		x ++; 
	}

	*p++ = '\0';

	return ret;
}

// function directly taken from Atmosphere
u32 ParseHexInteger(const char *s) {
	u32 x = 0;
	if (s[0] == '0' && s[1] == 'x') {
		s += 2;
	}

	while (true) {
		const char c = *(s++);

		if (c == '\x00') {
			return x;
		} else {
			x <<= 4;

			if ('0' <= c && c <= '9') {
				x |= (c - '0');
			} else if ('a' <= c && c <= 'f') {
				x |= (c - 'a') + 10;
			} else if ('A' <= c && c <= 'F') {
				x |= (c - 'A') + 10;
			}
		}
	}
}

bool isApplet() {
	AppletType at = appletGetAppletType();
	return at != AppletType_Application && at != AppletType_SystemApplication;
}

u64 get_app_titleid() {
	pmdmntInitialize();
	pminfoInitialize();
	u64 m_pid = 0;
	u64 m_tid = 0;
	pmdmntGetApplicationProcessId(&m_pid);
	pminfoGetProgramId(&m_tid, m_pid);
	pminfoExit();
	pmdmntExit();
	return m_tid;
}

u64 GetCurrentApplicationId() {
	u64 app_id = 0;
	svcGetInfo(&app_id, InfoType_ProgramId, CUR_PROCESS_HANDLE, 0);
	return app_id;
}

bool titleid_curently_launched(u64 titleid) {
	if (get_app_titleid() == titleid) {
		return true;
	} else {
		return false;
	}
}

u32 get_battery_charge() {
		u32 charge;
	Result rc = psmInitialize();
	if (!R_FAILED(rc)) {
		rc = psmGetBatteryChargePercentage(&charge);
		if (!R_FAILED(rc)) {
			psmExit();
			return(charge);
		} else {
			psmExit();
			return -1;
		}
	}
	return -1;
}

int GetChargerType() {
	Result rc = psmInitialize();
	if (!R_FAILED(rc)) {
		PsmChargerType charger_type;
		if (R_FAILED(rc = psmGetChargerType(&charger_type))) {
			psmExit();;
			return -1;
		}
		if (charger_type == PsmChargerType_EnoughPower) {
			psmExit();;
			return 0; // "Official charger or dock";
		} else if (charger_type == PsmChargerType_LowPower) {
			psmExit();;
			return 1; // "USB-C charger";
		} else if (charger_type == PsmChargerType_Unconnected) {
			psmExit();;
			return 2; // "Charger no connected";
		} else {
			psmExit();;
			return 3; // "unknown result";
		}
	}
	return -1;
}

s64 get_sd_size_left() {
	s64 fs_sd_size;
	FsFileSystem *fs_sd;
	fs_sd = fsdevGetDeviceFileSystem("sdmc");
	fsFsGetFreeSpace(fs_sd, "/", &fs_sd_size);
	// fsFsClose(fs_sd);
	// nsInitialize();
	// nsGetFreeSpaceSize(NcmStorageId_SdCard, fs_sd_size);
	// nsExit();
		// printf("%ld\n", fs_sd_size);
		return fs_sd_size;
}

bool is_emummc() {
	u32 ExosphereEmummcType		   = 65007;
	Result rc = 0;
	u64 is_emummc;
	splInitialize();
	if (R_FAILED(rc = splGetConfig((SplConfigItem)(ExosphereEmummcType), &is_emummc))) {
		debug_log_write("Erreur de détection du status de l'emummc.\n");
	}
	splExit();
	if (!is_emummc) {
		return false;
	} else {
		return true;
	}
}

/*
typedef enum {
		EMUMMC_TYPE_NONE      = 0,
	EMUMMC_TYPE_PARTITION = 1,
	EMUMMC_TYPE_FILE      = 2,
} EmummcType;

typedef struct {
	u32 type;
	u32 reserved;
	u64 reserved2;
} EmummcBaseConfig;

typedef struct {
	u64 start_sector;
	u64 sector_count;
} EmummcPartitionConfig;

void smcAmsGetEmunandConfig(EmummcPaths* out)
{
	SecmonArgs args;
	memset(&args, 0, sizeof(args));
	memset(out, 0, sizeof(*out));

	u8 user_page[0x1000] __attribute__((aligned(0x1000)));
	memset(user_page, 0, sizeof(user_page));

	args.X[0] = 0xF0000404;   // SmcGetEmummcConfig
	args.X[1] = 0;            // EmummcMmc_Nand
	args.X[2] = (u64)user_page;

	svcCallSecureMonitor(&args);

	const u8 *inline_buf = (const u8 *)&args.X[1];
	const EmummcBaseConfig *base =
		(const EmummcBaseConfig *)inline_buf;

	out->type = base->type;
	out->start_sector = 0;

	if (base->type == EMUMMC_TYPE_PARTITION) {
		const EmummcPartitionConfig *part =
			(const EmummcPartitionConfig *)(inline_buf + sizeof(EmummcBaseConfig));
		out->start_sector = part->start_sector;
	}

	memcpy(out->path,
		   user_page,
		   sizeof(out->path));

	memcpy(out->nintendo,
		   user_page + sizeof(out->path),
		   sizeof(out->nintendo));
}
*/

void smcAmsGetEmunandConfig(EmummcPaths* out_paths) {
	SecmonArgs args = {};
	args.X[0] = 0xF0000404; // smcAmsGetEmunandConfig
	args.X[1] = 0; // EXO_EMUMMC_MMC_NAND
	args.X[2] = (u64)out_paths; // out path
	svcCallSecureMonitor(&args);
}

bool get_sha256_file(const char* filepath, char* ret) {
	if (!filepath || !ret) return false;
	ret[0] = '\0';
	FILE *file = fopen(filepath, "rb");
	if (file == NULL) return false;
	unsigned char sha256_hash[32];
	unsigned char buf[8 * 1024];
	Sha256Context ctx;
	sha256ContextCreate(&ctx);
	size_t readSize;
	while ((readSize = fread(buf, 1, sizeof(buf), file)) > 0)
		sha256ContextUpdate(&ctx, buf, readSize);
	bool success = !ferror(file);
	if (fclose(file) != 0) success = false;
	if (!success) return false;
	sha256ContextGetHash(&ctx, sha256_hash);
	static const char hex[] = "0123456789abcdef";
	for (size_t i = 0; i < sizeof(sha256_hash); i++) {
		ret[i * 2] = hex[sha256_hash[i] >> 4];
		ret[i * 2 + 1] = hex[sha256_hash[i] & 0x0F];
	}
	ret[64] = '\0';
	return true;
}

void get_sha256_data(void* datas, size_t size, char* ret) {
	// ret = "";
	// FILE* file=fmemopen(datas, size, "r");
	unsigned char sha256_hash[32];
	const size_t CHUNK = 512 * 1024;
	char *buf = (char *) malloc(CHUNK);
	if (!buf) {
		debug_log_write("Erreur malloc dans get_sha256_data\n");
		strcpy(ret, "");
		return;
	}
	// char * buf = (char *) malloc(512);
	Sha256Context ctx;
	sha256ContextCreate(&ctx);
	// size_t i;
	// while((i = fread(buf, 1, CHUNK, file)) > 0) {
		// sha256ContextUpdate(&ctx, buf, i);
	// }
	sha256ContextUpdate(&ctx, datas, size);
	sha256ContextGetHash(&ctx, sha256_hash);
	// free(buf);
	// fclose(file);
	char tmp[3];
	ret[0] = '\0';
	for (int j = 0; j < 32; j++) {
		sprintf(tmp, "%02x", sha256_hash[j]);
		strcat(ret, tmp);
	}
}

bool get_sha256_data_for_minizip_opened_file(unzFile* zfile, char* ret) {
	if (!zfile || !ret) return false;
	ret[0] = '\0';
	unsigned char sha256_hash[32];
	unsigned char buf[8 * 1024];
	Sha256Context ctx;
	sha256ContextCreate(&ctx);
	int readSize;
	while ((readSize = unzReadCurrentFile(*zfile, buf, sizeof(buf))) > 0)
		sha256ContextUpdate(&ctx, buf, (size_t)readSize);
	if (readSize < 0) return false;
	sha256ContextGetHash(&ctx, sha256_hash);
	static const char hex[] = "0123456789abcdef";
	for (size_t i = 0; i < sizeof(sha256_hash); i++) {
		ret[i * 2] = hex[sha256_hash[i] >> 4];
		ret[i * 2 + 1] = hex[sha256_hash[i] & 0x0F];
	}
	ret[64] = '\0';
	return true;
}

bool module_is_running(u64 module) {
	pmdmntInitialize();
	u64 pid = 0;
	if (R_FAILED(pmdmntGetProcessId(&pid, module))) {
		pmdmntExit();
		return false;
	}
	pmdmntExit();
	return pid > 0;
}

void close_module(u64 module) {
	if (module_is_running(module)) {
		pmshellInitialize();
		pmshellTerminateProgram(module);
		pmshellExit();
	}
}

SetSysFirmwareVersion int_get_fw_version() {
	setsysInitialize();
	Result ret = 0;
	SetSysFirmwareVersion ver;
	if (R_FAILED(ret = setsysGetFirmwareVersion(&ver))) {
		setsysExit();
		return ver;
	}
	return ver;
	setsysExit();
}

bool internet_is_connected() {
	nifmInitialize(NifmServiceType_User);
	NifmInternetConnectionStatus status;
	nifmGetInternetConnectionStatus(NULL, NULL, &status);
	if (status == NifmInternetConnectionStatus_Connected) {
		nifmExit();
		return true;
	}
	nifmExit();
	return false;
}

int create_empty_file(const char *path) {
	struct stat st;
	if (stat(path, &st) == 0) {
		if (S_ISDIR(st.st_mode)) {
			if (remove_directory(path) != 0) {
				return -1;
			}
		}
	}
	FILE *f = fopen(path, "w");
	if (!f) {
		return -1;
	}
	fclose(f);
	debug_log_write("Fichier vide \"%s\" créé.\n", path);
	return 0;
}