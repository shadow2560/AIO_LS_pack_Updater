#include <stdio.h>
#include <stdarg.h>
#include <unistd.h> // chdir
#include <dirent.h> // mkdir
#include <switch.h>
#include <string.h>
#include <string>
#include <stdlib.h>
#include <time.h>
#include <sys/stat.h>

#include <filesystem>
#include <vector>
#include "contents_install/sdInstall.hpp"
#include "contents_install/hos/hos_Titles.hpp"
#include "contents_install/util/util.hpp"

#include "main_util.h"
#include "sha256_utils.h"
#include "hb_translate.hpp"
#include "download.hpp"
#include "ini_hekate_configs_parse.h"
#include "90dns_setter.hpp"
#include "90dns_tester.hpp"
#include "unzip.hpp"
#include "reboot_to_payload.hpp"
#include "PayloadManager.hpp"
#include "firmwares_install/daybreak-cli.hpp"
#include "firmwares_install/ams_su.h"
#include "firmwares_install/FirmwareManager.hpp"
#include "main_config.h"
#include "web_launch.h"
#include "ntp.hpp"
#include "screenreader/ScreenReader.hpp"
#include "TextWindow.hpp"
#include "MemoryDiagnostics.h"
#include "DebugConfig.h"

extern u32 __nx_applet_exit_mode;
extern u64 __nx_vi_layer_id;
const u64 hbmenu_title_id = 0x0104444444441001;
const u64 app_title_id = 0x0157ba2eaeab0000;

#define ROOT					"/"
#define APP_PATH				"/switch/" APP_TITLE "/"
#define APP_OUTPUT			  "/switch/" APP_TITLE "/" APP_TITLE ".nro"

// #define APP_VERSION			 "6.50.00"
#define CURSOR_LIST_MAX		 9
#define CURSOR_LIST_MAX_ERISTA	 10
#define UP_APP		  0
#define UP_CFW		  1
#define UP_FW		  2
#define UP_HBMENU_INSTALL		  3
#define UP_90DNS		  4
#define UP_ATMO_PROTECT_CONFIGS		  5
#define UP_APP_INSTALL		  6
#define UP_PARENTAL_RESET		  7
#define UP_SYNC_TIME		  8
#define UP_RESET		 9
#define UP_PAYLOAD		 10
const char *OPTION_LIST[CURSOR_LIST_MAX_ERISTA+1];

char pack_version[30];
char last_pack_version[30];
char pack_sha256[65];
char custom_files_pack_sha256[65];
char app_sha256[65];
char last_app_version[30];
char firmware_version[50];
char atmosphere_version[50];
char emummc_value[50];
char emummc_type[50];
EmummcPaths emummc_paths{};
char fusee_gelee_patch[50];
char console_model[50];
u64 console_id = 0;
SetSysSerialNumber console_serial;
// bool sd_is_exfat;
bool console_is_erista = false;

static int get_menu_max_cursor() {
	return console_is_erista ? CURSOR_LIST_MAX_ERISTA : CURSOR_LIST_MAX;
}

autoconfig_configuration autoconfig_config;

PadState pad;

#if MEMORY_DIAGNOSTICS
static void MemoryDiagnosticsLogPostDaybreakMemory(const char *stage) {
	MemoryDiagnosticsLogMemory(stage);
}
#endif

extern "C" void screenreader_poll_input(void) {
	ScreenReader::PollInput(&pad);
}

void printDisplay(const char *text, ...);

typedef struct {
	unsigned int lastDisplayPercent;
	unsigned int lastSpeechPercent;
} MainSha256Progress;

static void main_sha256_progress(uint64_t processed, uint64_t total, void* userData) {
	MainSha256Progress* progress = (MainSha256Progress*)userData;
	if (!progress || !total) return;
	ScreenReader::PollInput(&pad);
	const unsigned int percent = (unsigned int)((processed * 100ULL) / total);
	if (percent >= progress->lastDisplayPercent + 10 || processed >= total) {
		printDisplay(language_vars["lng_sha256_calculation_progress"].c_str(), percent);
		printDisplay("\n");
		progress->lastDisplayPercent = percent;
	}
	if (percent >= progress->lastSpeechPercent + 25 || processed >= total) {
		char progressMessage[128];
		snprintf(progressMessage, sizeof(progressMessage), language_vars["lng_sha256_calculation_progress"].c_str(), percent);
		ScreenReader::SpeakContextAfterCurrent(language_vars["lng_screenreader_context_operation"], progressMessage, "");
		progress->lastSpeechPercent = percent;
	}
}

static bool calculate_downloaded_file_sha256(const char* path, char output[65], bool showProgress) {
	if (showProgress) {
		ScreenReader::SpeakContextAfterCurrent(language_vars["lng_screenreader_context_operation"], language_vars["lng_calculate_sha256_of_downloaded_file"], "");
		printDisplay(language_vars["lng_calculate_sha256_of_downloaded_file"].c_str());
		printDisplay("\n");
	}
	MainSha256Progress progress = {};
	return sha256_calculate_file(path, output, showProgress ? main_sha256_progress : NULL, &progress);
}

/* ConsoleFont custom_font;
custom_font->gfx=;
custom_font->asciiOffset=;
custom_font->numChars=;
custom_font->tileWidth=;
custom_font->tileHeight=;
*/

/* Ancien rendu statique du menu principal, conservé pour référence :
void refreshScreen(int cursor, bool announceSelection = true) {
	select_console(&menu_console);
	consoleClear();
	if (!beta_mode) {
		printf("\x1B[36m");
		printf(language_vars["lng_title"].c_str(), APP_TITLE, APP_VERSION, APP_AUTHOR);
	} else {
		printf("\x1B[31m");
		printf(language_vars["lng_title_beta"].c_str(), APP_TITLE, APP_VERSION, APP_AUTHOR);
	}
	if (debug_enabled) {
		printf(" - Debug");
	}
	printf("\x1B[37m\n\n");
	if (!beta_mode) {
		printf(language_vars["lng_minus_menu"].c_str());
	} else {
		printf(language_vars["lng_minus_menu_beta"].c_str());
	}
	printf("\n\n");
	printf(language_vars["lng_rs_menu"].c_str());
	printf("\n\n");
	printf(language_vars["lng_plus_menu"].c_str());
	printf("\n\n");

	const int menuMaxCursor = get_menu_max_cursor();
	for (int i = 0; i <= menuMaxCursor; i++) {
		if (cursor == i) {
			if (i == 0) {
				printf("\x1B[31m%s\x1B[37m\n\n", OPTION_LIST[i]);
			} else if (i == menuMaxCursor) {
				printf("\n\x1B[31m%s\x1B[37m", OPTION_LIST[i]);
			} else {
				printf("\n\x1B[31m%s\x1B[37m\n\n", OPTION_LIST[i]);
			}
			if (announceSelection)
				ScreenReader::SpeakContext("", (std::string)OPTION_LIST[i], language_vars["lng_screenreader_main_menu_help"], cursor + 1, menuMaxCursor + 1);
		} else {
			if (i == menuMaxCursor) {
				printf("%s", OPTION_LIST[i]);
			} else {
				printf("%s\n", OPTION_LIST[i]);
			}
		}
	}
	consoleUpdate(&menu_console);
}
*/

struct MainMenuDisplayLine {
	std::string text;
	bool selected;
};

static int mainMenuViewportFirstRow = 0;
static int mainMenuViewportHeight = 0;
static int mainMenuScrollOffset = 0;
static bool mainMenuTopScrollMarker = false;
static bool mainMenuBottomScrollMarker = false;
static std::vector<MainMenuDisplayLine> mainMenuRenderedRows;
static std::vector<MainMenuDisplayLine> mainMenuLayoutLines;
static std::vector<MainMenuDisplayLine> mainMenuVisibleRows;
static std::vector<int> mainMenuOptionStartRows;
static std::vector<int> mainMenuOptionEndRows;

static size_t main_menu_utf8_sequence_length(const unsigned char* text) {
	if ((text[0] & 0x80) == 0) return 1;
	if ((text[0] & 0xE0) == 0xC0 && text[1] && (text[1] & 0xC0) == 0x80) return 2;
	if ((text[0] & 0xF0) == 0xE0 && text[1] && text[2] &&
		(text[1] & 0xC0) == 0x80 && (text[2] & 0xC0) == 0x80) return 3;
	if ((text[0] & 0xF8) == 0xF0 && text[1] && text[2] && text[3] &&
		(text[1] & 0xC0) == 0x80 && (text[2] & 0xC0) == 0x80 &&
		(text[3] & 0xC0) == 0x80) return 4;
	return 1;
}

static void append_main_menu_option_lines(std::vector<MainMenuDisplayLine>& rows,
	const char* text, bool selected, int width) {
	if (!text || width <= 0) return;

	std::string line;
	int cells = 0;
	bool endedWithNewline = false;
	const unsigned char* current = (const unsigned char*)text;
	while (*current) {
		if (*current == '\r') {
			current++;
			continue;
		}
		if (*current == '\n') {
			rows.push_back({line, selected});
			line.clear();
			cells = 0;
			endedWithNewline = true;
			current++;
			continue;
		}

		const size_t sequenceLength = main_menu_utf8_sequence_length(current);
		if (cells >= width) {
			rows.push_back({line, selected});
			line.clear();
			cells = 0;
		}
		line.append((const char*)current, sequenceLength);
		current += sequenceLength;
		cells++;
		endedWithNewline = false;
	}
	if (!endedWithNewline || rows.empty())
		rows.push_back({line, selected});
}

static void build_main_menu_layout(int cursor) {
	const int menuMaxCursor = get_menu_max_cursor();
	std::vector<MainMenuDisplayLine>& menuLines = mainMenuLayoutLines;
	menuLines.clear();
	mainMenuOptionStartRows.assign((size_t)menuMaxCursor + 1, 0);
	mainMenuOptionEndRows.assign((size_t)menuMaxCursor + 1, 0);
	const int width = menu_console.windowWidth;

	for (int i = 0; i <= menuMaxCursor; i++) {
		const bool selected = (i == cursor);
		mainMenuOptionStartRows[(size_t)i] = (int)menuLines.size();
		append_main_menu_option_lines(menuLines, OPTION_LIST[i], selected, width);
		mainMenuOptionEndRows[(size_t)i] = (int)menuLines.size();
	}
}

static int get_main_menu_content_rows(int scrollOffset, bool* showTopMarker = NULL,
	bool* showBottomMarker = NULL) {
	if (mainMenuViewportHeight <= 0)
		return 0;
	const bool showTop = scrollOffset > 0;
	int availableRows = mainMenuViewportHeight - (showTop ? 1 : 0);
	if (availableRows < 1)
		availableRows = 1;
	const bool showBottom = !mainMenuLayoutLines.empty() &&
		(int)mainMenuLayoutLines.size() - scrollOffset > availableRows;
	if (showBottom && availableRows > 1)
		availableRows--;
	if (showTopMarker)
		*showTopMarker = showTop;
	if (showBottomMarker)
		*showBottomMarker = showBottom;
	return availableRows;
}

static void align_main_menu_viewport(int cursor) {
	if (mainMenuViewportHeight <= 0 || mainMenuOptionStartRows.empty())
		return;

	const int menuMaxCursor = get_menu_max_cursor();
	int firstVisibleOption = 0;
	while (firstVisibleOption < menuMaxCursor &&
		mainMenuOptionEndRows[(size_t)firstVisibleOption] <= mainMenuScrollOffset)
		firstVisibleOption++;
	mainMenuScrollOffset = mainMenuOptionStartRows[(size_t)firstVisibleOption];

	const int selectedStart = mainMenuOptionStartRows[(size_t)cursor];
	const int selectedEnd = mainMenuOptionEndRows[(size_t)cursor];
	if (selectedStart < mainMenuScrollOffset) {
		mainMenuScrollOffset = selectedStart;
	} else if (selectedEnd > mainMenuScrollOffset + get_main_menu_content_rows(mainMenuScrollOffset)) {
		/* Move only as far as necessary, snapping to an option boundary. This
		 * keeps the selected option complete while retaining preceding options. */
		int alignedStart = selectedStart;
		for (int i = cursor; i >= 0; i--) {
			const int candidate = mainMenuOptionStartRows[(size_t)i];
			if (selectedEnd - candidate > get_main_menu_content_rows(candidate))
				break;
			alignedStart = candidate;
		}
		mainMenuScrollOffset = alignedStart;
	}
}

static void refresh_main_menu_options(int cursor, bool announceSelection = true, bool forceRedraw = false) {
	select_console(&menu_console);

	const int menuMaxCursor = get_menu_max_cursor();
	if (cursor < 0) cursor = 0;
	if (cursor > menuMaxCursor) cursor = menuMaxCursor;

	const int viewportFirstRow = mainMenuViewportFirstRow;
	build_main_menu_layout(cursor);
	std::vector<MainMenuDisplayLine>& menuLines = mainMenuLayoutLines;
	/* Keep the viewport aligned to complete option blocks. An option is never
	 * allowed to start above or finish below the visible menu area. */
	align_main_menu_viewport(cursor);
	bool showTopMarker = false;
	bool showBottomMarker = false;
	const int contentRows = get_main_menu_content_rows(mainMenuScrollOffset,
		&showTopMarker, &showBottomMarker);
	if (contentRows <= 0)
		return;

	std::vector<MainMenuDisplayLine>& visibleRows = mainMenuVisibleRows;
	visibleRows.clear();
	visibleRows.resize((size_t)contentRows, {std::string(), false});
	const int viewportEnd = mainMenuScrollOffset + contentRows;
	for (int option = 0; option <= menuMaxCursor; option++) {
		const int optionStart = mainMenuOptionStartRows[(size_t)option];
		const int optionEnd = mainMenuOptionEndRows[(size_t)option];
		if (optionStart < mainMenuScrollOffset || optionEnd > viewportEnd)
			continue;
		for (int line = optionStart; line < optionEnd; line++) {
			const int visibleRow = line - mainMenuScrollOffset;
			visibleRows[(size_t)visibleRow] = menuLines[(size_t)line];
		}
	}
	const bool markerLayoutChanged = mainMenuTopScrollMarker != showTopMarker ||
		mainMenuBottomScrollMarker != showBottomMarker;
	bool screenChanged = forceRedraw || markerLayoutChanged ||
		mainMenuRenderedRows.size() != visibleRows.size();
	/* The header is left untouched; only changed rows in the menu viewport are drawn. */
	for (int row = 0; row < contentRows; row++) {
		const MainMenuDisplayLine& next = visibleRows[(size_t)row];
		const bool rowChanged = forceRedraw || markerLayoutChanged || row >= (int)mainMenuRenderedRows.size() ||
			next.text != mainMenuRenderedRows[(size_t)row].text ||
			next.selected != mainMenuRenderedRows[(size_t)row].selected;
		if (!rowChanged) continue;

		printf("\x1B[%d;1H\x1B[2K", viewportFirstRow + (showTopMarker ? 1 : 0) + row);
		if (!next.text.empty()) {
			if (next.selected)
				printf("\x1B[31m%s\x1B[37m", next.text.c_str());
			else
				printf("\x1B[37m%s", next.text.c_str());
		}
		screenChanged = true;
	}

	/* Scroll markers use dedicated rows and can never overwrite option text. */
	if (showTopMarker) {
		printf("\x1B[%d;%dH\x1B[2K\x1B[36m^\x1B[37m",
			viewportFirstRow, menu_console.windowWidth > 1 ? (menu_console.windowWidth + 1) / 2 : 1);
	}
	if (showBottomMarker) {
		printf("\x1B[%d;%dH\x1B[2K\x1B[36mv\x1B[37m",
			viewportFirstRow + (showTopMarker ? 1 : 0) + contentRows,
			menu_console.windowWidth > 1 ? (menu_console.windowWidth + 1) / 2 : 1);
	}

	if (screenChanged) {
		printf("\x1B[37m");
		consoleUpdate(&menu_console);
	}
	mainMenuRenderedRows.swap(visibleRows);
	mainMenuTopScrollMarker = showTopMarker;
	mainMenuBottomScrollMarker = showBottomMarker;

	if (announceSelection) {
		ScreenReader::SpeakContext("", (std::string)OPTION_LIST[cursor],
			language_vars["lng_screenreader_main_menu_help"], cursor + 1, menuMaxCursor + 1);
	}
}

/* Move between variable-height pages. Marker rows reduce the number of
 * available option rows, and every option remains an indivisible block. */
static int get_main_menu_page_target(int cursor, int direction) {
	if (mainMenuViewportHeight <= 0 || direction == 0)
		return cursor;

	const int menuMaxCursor = get_menu_max_cursor();
	if (cursor < 0 || cursor > menuMaxCursor)
		return cursor;

	build_main_menu_layout(cursor);
	int target = -1;
	if (direction > 0) {
		const int pageBoundary = mainMenuScrollOffset + get_main_menu_content_rows(mainMenuScrollOffset);
		for (int i = 0; i <= menuMaxCursor; i++) {
			if (mainMenuOptionEndRows[(size_t)i] > pageBoundary) {
				target = i;
				break;
			}
		}
	} else {
		int pageOffset = 0;
		int previousPageOffset = 0;
		while (pageOffset < mainMenuScrollOffset) {
			const int pageBoundary = pageOffset + get_main_menu_content_rows(pageOffset);
			int nextOption = -1;
			for (int i = 0; i <= menuMaxCursor; i++) {
				if (mainMenuOptionEndRows[(size_t)i] > pageBoundary) {
					nextOption = i;
					break;
				}
			}
			if (nextOption < 0)
				break;
			const int nextPageOffset = mainMenuOptionStartRows[(size_t)nextOption];
			if (nextPageOffset == mainMenuScrollOffset) {
				previousPageOffset = pageOffset;
				break;
			}
			if (nextPageOffset > mainMenuScrollOffset)
				break;
			if (nextPageOffset <= pageOffset)
				break;
			previousPageOffset = pageOffset;
			pageOffset = nextPageOffset;
		}
		for (int i = 0; i <= menuMaxCursor; i++) {
			if (mainMenuOptionStartRows[(size_t)i] == previousPageOffset) {
				target = i;
				break;
			}
		}
	}
	if (target < 0 || target == cursor)
		return cursor;

	mainMenuScrollOffset = mainMenuOptionStartRows[(size_t)target];

	return target;
}

void refreshScreen(int cursor, bool announceSelection = true) {
	select_console(&menu_console);
	consoleClear();
	if (!beta_mode) {
		printf("\x1B[36m");
		printf(language_vars["lng_title"].c_str(), APP_TITLE, APP_VERSION, APP_AUTHOR);
	} else {
		printf("\x1B[31m");
		printf(language_vars["lng_title_beta"].c_str(), APP_TITLE, APP_VERSION, APP_AUTHOR);
	}
	if (debug_enabled) {
		printf(" - Debug");
	}
	printf("\x1B[37m\n\n");
	if (!beta_mode) {
		printf(language_vars["lng_minus_menu"].c_str());
	} else {
		printf(language_vars["lng_minus_menu_beta"].c_str());
	}
	printf("\n\n");
	printf(language_vars["lng_rs_menu"].c_str());
	printf("\n\n");
	printf(language_vars["lng_plus_menu"].c_str());
	printf("\n\n");

	mainMenuViewportFirstRow = menu_console.cursorY;
	mainMenuViewportHeight = menu_console.windowHeight - mainMenuViewportFirstRow + 1;
	if (mainMenuViewportHeight < 0)
		mainMenuViewportHeight = 0;
	mainMenuScrollOffset = 0;
	mainMenuRenderedRows.clear();
	refresh_main_menu_options(cursor, announceSelection, true);
}

void printDisplay(const char *text, ...) {
	va_list v;
	va_start(v, text);
	vfprintf(stdout, text, v);
	va_end(v);
	consoleUpdate(&logs_console);
}

static std::string nextQuestionSpeechContext;

static void set_next_question_speech_context(const std::string& context) {
	nextQuestionSpeechContext = context;
}

static void append_speech_line(std::string& text, const std::string& line) {
	if (line.empty())
		return;
	if (!text.empty()) {
		const char last = text[text.size() - 1];
		if (last == '.' || last == '!' || last == '?' || last == ':' || last == ';')
			text += " ";
		else
			text += ". ";
	}
	text += line;
}

static std::string build_firmware_recap_speech(bool aggressiveClean, bool cleanModules,
	const FirmwareChoice* externalFirmware = NULL) {
	std::string text;
	append_speech_line(text, language_vars["lng_install_pack_recap_begin"]);
	if (externalFirmware) {
		char firmwareRecap[512];
		snprintf(firmwareRecap, sizeof(firmwareRecap), language_vars["lng_firmware_recap_external"].c_str(),
			externalFirmware->name.c_str());
		append_speech_line(text, firmwareRecap);
	}
	append_speech_line(text, language_vars[aggressiveClean ? "lng_install_pack_recap_agressive_clean" : "lng_install_pack_recap_not_agressive_clean"]);
	append_speech_line(text, language_vars[cleanModules ? "lng_install_pack_recap_clean_modules" : "lng_install_pack_recap_not_clean_modules"]);
	return text;
}

static std::string build_pack_update_speech() {
	char message[512];
	snprintf(message, sizeof(message), language_vars["lng_pack_have_update"].c_str(), pack_version, last_pack_version);
	return std::string(message);
}

static void speak_formatted_message(const char* format, va_list args, const std::string& choices = "") {
	va_list length_args;
	va_copy(length_args, args);
	const int speech_length = vsnprintf(NULL, 0, format, length_args);
	va_end(length_args);
	if (speech_length <= 0) {
		nextQuestionSpeechContext.clear();
		return;
	}

	std::string speech_text(static_cast<size_t>(speech_length) + 1, '\0');
	va_list format_args;
	va_copy(format_args, args);
	vsnprintf(&speech_text[0], speech_text.size(), format, format_args);
	va_end(format_args);
	speech_text.resize(static_cast<size_t>(speech_length));
	if (!nextQuestionSpeechContext.empty()) {
		std::string contextualText = nextQuestionSpeechContext;
		append_speech_line(contextualText, speech_text);
		speech_text.swap(contextualText);
		nextQuestionSpeechContext.clear();
	}
	if (!choices.empty())
		speech_text += ". " + choices;
	ScreenReader::SpeakContext(language_vars["lng_screenreader_context_question"], speech_text, "");
}

static std::string format_screenreader_choices(const char* key, const char* first,
	const char* second, const char* third = NULL) {
	char message[512];
	if (third)
		snprintf(message, sizeof(message), language_vars[key].c_str(), first, second, third);
	else
		snprintf(message, sizeof(message), language_vars[key].c_str(), first, second);
	return std::string(message);
}

static void announce_main_menu_return(int cursor, bool interruptCurrent = false) {
	const int menuMaxCursor = get_menu_max_cursor();
	if (cursor < 0 || cursor > menuMaxCursor)
		return;
	if (interruptCurrent) {
		ScreenReader::SpeakContext(language_vars["lng_screenreader_context_main_menu"],
			(std::string)OPTION_LIST[cursor], language_vars["lng_screenreader_main_menu_help"],
			cursor + 1, menuMaxCursor + 1);
	} else {
		ScreenReader::SpeakContextAfterCurrent(language_vars["lng_screenreader_context_main_menu"],
			(std::string)OPTION_LIST[cursor], language_vars["lng_screenreader_main_menu_help"],
			cursor + 1, menuMaxCursor + 1);
	}
}

static void speak_operation_message(const std::string& message, bool waitForSpeech = false) {
	if (waitForSpeech) {
		ScreenReader::SpeakContext(language_vars["lng_screenreader_context_operation"],
			message, "", -1, -1, true);
	} else {
		ScreenReader::SpeakContextAfterCurrent(language_vars["lng_screenreader_context_operation"],
			message, "");
	}
}

void set_consoles_default_size() {
	PrintConsole* temp;
	consoleSetWindow(&menu_console, 0, 0, 80, 26);
	consoleSetWindow(&logs_console, 0, 27, 80, 18);
	temp = select_console(&menu_console);
	consoleClear();
	select_console(&logs_console);
	consoleClear();
	select_console(temp);
	consoleUpdate(&menu_console);
	consoleUpdate(&logs_console);
		//  logs_console.windowWidth = 80;
	// logs_console.windowHeight = 18;
		// logs_console.windowX = 0;
	// logs_console.windowY = 27;
}

void fullscreen_menu() {
	consoleSetWindow(&logs_console, 0, 0, 0, 0);
	//  logs_console.windowWidth = 0;
	// logs_console.windowHeight = 0;
	// logs_console.windowX = 0;
	// logs_console.windowY = 0;
	select_console(&menu_console);
	consoleSetWindow(&menu_console, 0, 0, 80, 43);
	consoleClear();
	consoleUpdate(&menu_console);
	consoleUpdate(&logs_console);
}

/* Ancien chemin d’affichage de l’aide, conservé pour référence et comparaison :
void help_menu() {
	int helpPage = 0;
	bool horizontalStickEngaged = false;
	auto renderHelpPage = [&]() {
		select_console(&menu_console);
		consoleClear();
		if (!beta_mode) {
			printf("\x1B[36m");
			printf(language_vars["lng_title"].c_str(), APP_TITLE, APP_VERSION, APP_AUTHOR);
		} else {
			printf("\x1B[31m");
			printf(language_vars["lng_title_beta"].c_str(), APP_TITLE, APP_VERSION, APP_AUTHOR);
		}
		if (debug_enabled)
			printf(" - Debug");
		printf("\x1B[37m\n\n");
		if (helpPage == 0) {
			printf("%s\n\n", language_vars["lng_help_page_general"].c_str());
			printf("%s\n", language_vars["lng_move_menu"].c_str());
			printf("%s\n", language_vars["lng_a_menu"].c_str());
			printf("%s\n\n", language_vars["lng_minus_menu_switch"].c_str());
			printf("%s\n", language_vars["lng_x_menu"].c_str());
			printf("%s\n", language_vars["lng_y_menu"].c_str());
			printf("%s\n", language_vars["lng_ls_menu"].c_str());
			printf("%s\n", language_vars["lng_l_r_menu"].c_str());
			printf("%s\n", language_vars["lng_zl_zr_menu"].c_str());
			printf("%s\n", language_vars["lng_l_zl_menu"].c_str());
			printf("%s\n", language_vars["lng_r_zr_menu"].c_str());
			printf("%s\n", language_vars["lng_l_zr_menu"].c_str());
			printf("%s\n", language_vars["lng_r_zl_menu"].c_str());
		} else {
			printf("%s\n\n", language_vars["lng_help_page_screenreader"].c_str());
			printf("%s\n\n", language_vars["lng_screenreader_help_title"].c_str());
			printf("%s\n", language_vars["lng_screenreader_help_zl_minus"].c_str());
			printf("%s\n", language_vars["lng_screenreader_help_l_minus"].c_str());
			printf("%s\n", language_vars["lng_screenreader_help_zl_y"].c_str());
			printf("%s\n", language_vars["lng_screenreader_help_zl_x"].c_str());
			printf("%s\n", language_vars["lng_screenreader_help_zl_rate"].c_str());
			printf("%s\n", language_vars["lng_screenreader_help_zl_language"].c_str());
			printf("%s\n", language_vars["lng_screenreader_help_zl_reset"].c_str());
			printf("%s\n", language_vars["lng_screenreader_help_zr_y"].c_str());
			printf("%s\n", language_vars["lng_screenreader_help_zr_b"].c_str());
			printf("%s\n", language_vars["lng_screenreader_help_zr_pitch"].c_str());
			printf("%s\n", language_vars["lng_screenreader_help_zr_pitch_range"].c_str());
			printf("%s\n", language_vars["lng_screenreader_help_r_word_gap"].c_str());
			printf("%s\n", language_vars["lng_screenreader_help_r_intonation"].c_str());
			printf("%s\n", language_vars["lng_screenreader_help_r_punctuation"].c_str());
			printf("%s\n", language_vars["lng_screenreader_help_l_voice_variant"].c_str());
			printf("%s\n", language_vars["lng_screenreader_help_l_position"].c_str());
			printf("%s\n", language_vars["lng_screenreader_help_l_navigation"].c_str());
			printf("\n%s\n", language_vars["lng_screenreader_help_virtual_title"].c_str());
			printf("%s\n", language_vars["lng_screenreader_help_virtual_read_lines"].c_str());
			printf("%s\n", language_vars["lng_screenreader_help_virtual_page"].c_str());
			printf("%s\n", language_vars["lng_screenreader_help_virtual_console"].c_str());
			printf("%s\n", language_vars["lng_screenreader_help_virtual_switch_console"].c_str());
			printf("%s\n", language_vars["lng_screenreader_help_virtual_repeat_line"].c_str());
			printf("%s\n", language_vars["lng_screenreader_help_virtual_read_to_end"].c_str());
		}
		printf("\n%s\n", language_vars["lng_help_switch_screens"].c_str());
		printf("%s\n\n", language_vars["lng_plus_menu"].c_str());
		printf("%s", language_vars["lng_press_b_to_go_back"].c_str());
		consoleUpdate(&menu_console);
	};
	renderHelpPage();
	ScreenReader::SpeakContext(language_vars["lng_screenreader_context_help"],
		language_vars["lng_help_page_general"], "", -1, -1, true);
	ScreenReader::ReadConsole(&menu_console, 2);
	while(1) {
		padUpdate(&pad);
		u64 kDown = padGetButtonsDown(&pad);
		const u64 buttonsHeld = padGetButtons(&pad);
		const u64 helpModifiers = HidNpadButton_L | HidNpadButton_R |
			HidNpadButton_ZL | HidNpadButton_ZR;
		int helpDirection = 0;
		const u64 dpadHorizontal = kDown & (HidNpadButton_Left | HidNpadButton_Right);
		if (!(buttonsHeld & helpModifiers) &&
			(dpadHorizontal == HidNpadButton_Left || dpadHorizontal == HidNpadButton_Right)) {
			helpDirection = dpadHorizontal == HidNpadButton_Right ? 1 : -1;
			kDown &= ~(HidNpadButton_Left | HidNpadButton_Right);
		}
		else {
			const HidAnalogStickState leftStick = padGetStickPos(&pad, 0);
			const HidAnalogStickState rightStick = padGetStickPos(&pad, 1);
			const int leftDirection = leftStick.x > 16000 ? 1 : leftStick.x < -16000 ? -1 : 0;
			const int rightDirection = rightStick.x > 16000 ? 1 : rightStick.x < -16000 ? -1 : 0;
			const bool horizontalStickActive = leftDirection != 0 || rightDirection != 0;
			if (!horizontalStickActive)
				horizontalStickEngaged = false;
			else if (!horizontalStickEngaged) {
				horizontalStickEngaged = true;
				if (!(buttonsHeld & helpModifiers)) {
					if (leftDirection == 0 || rightDirection == 0 || leftDirection == rightDirection)
						helpDirection = leftDirection != 0 ? leftDirection : rightDirection;
				}
			}
		}
		if (helpDirection != 0) {
			const int nextPage = helpDirection > 0 ? 1 : 0;
			if (nextPage != helpPage) {
				helpPage = nextPage;
				renderHelpPage();
				ScreenReader::SpeakContext(language_vars["lng_screenreader_context_help"],
					language_vars[helpPage == 0 ? "lng_help_page_general" : "lng_help_page_screenreader"],
					"", -1, -1, true);
				ScreenReader::ReadConsole(&menu_console, 2);
			}
		}
		ScreenReader::HandleInput(&pad, kDown);
		if (ScreenReader::IsVirtualReviewActive()) continue;
		if (kDown & HidNpadButton_StickR) {
			ScreenReader::Interrupt();
			test_secondary_display_layer();
			ScreenReader::Speak("Retour à l'aide. La console d'origine ne doit pas avoir été redessinée.");
		}
		if (kDown & HidNpadButton_B) {
			ScreenReader::Interrupt();
			break;
		}
	}
	consoleClear();
	consoleUpdate(&menu_console);
	set_consoles_default_size();
}

*/

static bool display_changelog(const char* baseUrl) {
	if (!baseUrl || !baseUrl[0]) return false;
	if (isApplet()) {
		printDisplay(language_vars["lng_error_changelog_display_applet"].c_str());
		return false;
	}
	if (!internet_is_connected()) {
		printDisplay(language_vars["lng_error_no_internet_connection_for_function"].c_str());
		return false;
	}

	const std::string fallbackUrl(baseUrl);
	std::string localizedUrl = fallbackUrl;
	const std::string language = get_translation_language();
	const size_t query = localizedUrl.find_first_of("?#");
	const size_t pathEnd = query == std::string::npos ? localizedUrl.size() : query;
	const size_t slash = localizedUrl.rfind('/', pathEnd);
	const size_t dot = localizedUrl.rfind('.', pathEnd);
	std::string selectedUrl;
	if (!language.empty() && dot != std::string::npos && (slash == std::string::npos || dot > slash))
		localizedUrl.insert(dot, "_" + language);
	selectedUrl = localizedUrl;

	MemoryStruct_t downloaded = {NULL, 0, 2 * 8 * 1024 * 1024};
	std::vector<char> requestUrl(localizedUrl.begin(), localizedUrl.end());
	requestUrl.push_back('\0');
	bool success = downloadInMemory(requestUrl.data(), &downloaded, OFF, false);
	if (!success && localizedUrl != fallbackUrl) {
		debug_log_write("Changelog localisé indisponible (%s), tentative du fallback.\n", localizedUrl.c_str());
		free(downloaded.memory);
		downloaded.memory = NULL;
		downloaded.size = 0;
		selectedUrl = fallbackUrl;
		requestUrl.assign(fallbackUrl.begin(), fallbackUrl.end());
		requestUrl.push_back('\0');
		success = downloadInMemory(requestUrl.data(), &downloaded, OFF, false);
	}
	if (!success || !downloaded.memory || downloaded.size == 0) {
		free(downloaded.memory);
		debug_log_write("Impossible de télécharger le changelog (%s).\n", fallbackUrl.c_str());
		printDisplay(language_vars["lng_error_changelog_download"].c_str());
		return false;
	}

	std::vector<std::vector<std::string>> documents(1);
	documents[0].push_back(std::string(downloaded.memory, downloaded.size));
	free(downloaded.memory);
	char globalTitle[256];
	if (!beta_mode) snprintf(globalTitle, sizeof(globalTitle), language_vars["lng_title"].c_str(), APP_TITLE, APP_VERSION, APP_AUTHOR);
	else snprintf(globalTitle, sizeof(globalTitle), language_vars["lng_title_beta"].c_str(), APP_TITLE, APP_VERSION, APP_AUTHOR);
	if (debug_enabled && strlen(globalTitle) + 8 < sizeof(globalTitle)) strcat(globalTitle, " - Debug");
	debug_log_write("Affichage du changelog téléchargé (%s, %d octets).\n", selectedUrl.c_str(), (int)documents[0][0].size());
	/* Ancienne méthode de consultation via le navigateur système, conservée pour référence :
	 * web_launch(baseUrl);
	 * Elle peut être réactivée ici si le retour au WebApplet est souhaité.
	 */
	return TextWindow::Show(globalTitle, language_vars["lng_changelog_title"], documents, true);
}

void help_menu() {
	char globalTitle[256];
	if (!beta_mode)
		snprintf(globalTitle, sizeof(globalTitle), language_vars["lng_title"].c_str(), APP_TITLE, APP_VERSION, APP_AUTHOR);
	else
		snprintf(globalTitle, sizeof(globalTitle), language_vars["lng_title_beta"].c_str(), APP_TITLE, APP_VERSION, APP_AUTHOR);
	if (debug_enabled) {
		const size_t length = strlen(globalTitle);
		if (length + 8 < sizeof(globalTitle))
			strcat(globalTitle, " - Debug");
	}

	std::vector<std::vector<std::string>> tabs(2);
	tabs[0].push_back(language_vars["lng_help_page_general"]);
	tabs[0].push_back(language_vars["lng_move_menu"]);
	tabs[0].push_back(language_vars["lng_a_menu"]);
	tabs[0].push_back(language_vars["lng_minus_menu_switch"]);
	tabs[0].push_back(language_vars["lng_x_menu"]);
	tabs[0].push_back(language_vars["lng_y_menu"]);
	tabs[0].push_back(language_vars["lng_ls_menu"]);
	tabs[0].push_back(language_vars["lng_l_r_menu"]);
	tabs[0].push_back(language_vars["lng_zl_zr_menu"]);
	tabs[0].push_back(language_vars["lng_l_zl_menu"]);
	tabs[0].push_back(language_vars["lng_r_zr_menu"]);
	tabs[0].push_back(language_vars["lng_l_zr_menu"]);
	tabs[0].push_back(language_vars["lng_r_zl_menu"]);

	tabs[1].push_back(language_vars["lng_help_page_screenreader"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_title"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_zl_minus"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_l_minus"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_zl_y"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_zl_x"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_zl_rate"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_zl_language"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_zl_reset"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_zr_y"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_zr_b"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_zr_pitch"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_zr_pitch_range"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_r_word_gap"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_r_intonation"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_r_punctuation"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_l_voice_variant"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_l_position"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_l_navigation"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_virtual_title"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_virtual_read_lines"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_virtual_page"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_virtual_console"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_virtual_switch_console"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_virtual_repeat_line"]);
	tabs[1].push_back(language_vars["lng_screenreader_help_virtual_read_to_end"]);

	TextWindow::Show(globalTitle, language_vars["lng_textwindow_title"], tabs);
}

int appInit() {
	appletLockExit();
	// menu_console = consoleGetDefault();
	consoleInit(&menu_console);
	if (isApplet()) {
		// Use an RGB background: this libnx console uses custom-color flags,
		// so assigning the ANSI palette index 4 directly is not valid.
		consoleSetBackgroundColorRgb(&menu_console, 0, 0, 255);
	}
	/*
	logs_console.font = menu_console->font;
	logs_console.renderer = NULL;
	logs_console.cursorX = 0;
	logs_console.cursorY = 0;
	logs_console.prevCursorX = 0;
	logs_console.prevCursorY = 0;
	//
	logs_console.consoleWidth = 80;
	logs_console.consoleHeight = 18;
	logs_console.windowX = 0;
	logs_console.windowY = 27;
	logs_console.windowWidth = 80;
	logs_console.windowHeight = 18;
	logs_console.bg = 0;
	//
	logs_console.tabSize = 3;
	logs_console.fg = 7;
	logs_console.flags = 0;
	*/
	consoleInit(&logs_console);
	set_consoles_default_size();
	consoleEnableTextBuffer(&menu_console);
	consoleEnableTextBuffer(&logs_console);
	consoleConfigureTextBufferHistory(&menu_console, false, CONSOLE_TEXT_HISTORY_DEFAULT_LINES);
	consoleConfigureTextBufferHistory(&logs_console, true, 2000);
	select_console(&menu_console);
	// menu_console->font = default_font_bin;
	// consoleSetFont(menu_console, custom_font);
	socketInitializeDefault();
	// nxlinkStdio();
	padConfigureInput(1, HidNpadStyleSet_NpadStandard);
	romfsInit();	//Init of romfs
// hiddbgInitialize();
// appletBeginBlockingHomeButton(0);
appletSetAutoSleepDisabled(true);
// hiddbgDeactivateHomeButton();
	chdir(ROOT);
	mkdir(APP_PATH, 0777);
	return 0;
}

void logs_console_clear() {
	select_console(&logs_console);
	consoleClear();
	consoleUpdate(&logs_console);
	select_console(&menu_console);
}

#if CONSOLE_HISTORY_TESTS
static void logs_console_history_test(bool clearHistory, int lineCount, const char *label) {
	select_console(&logs_console);
	if (clearHistory)
		consoleClear();
	for (int i = 0; i < lineCount; i++) {
		const int currentLine = consoleGetTextHistoryLineCount(&logs_console) + logs_console.cursorY;
		u64 generation = 0;
		u64 lineId = 0;
		const unsigned long long consoleLine = consoleGetTextBufferLineId(&logs_console, currentLine, &generation, &lineId) ?
			(unsigned long long)lineId + 1ULL : (unsigned long long)currentLine + 1ULL;
		printf("[TEST HISTORIQUE %s] ligne console %llu (test %02d/%02d)\n",
			label, consoleLine, i + 1, lineCount);
	}
	consoleUpdate(&logs_console);
	select_console(&menu_console);
	ScreenReader::SpeakContext(language_vars["lng_screenreader_context_operation"],
		std::string("Test de l'historique : ") + label + ". " + std::to_string(lineCount) + " lignes ajoutées.", "");
}
#endif

void appExit() {
	ScreenReader::SpeakAndWait(language_vars["lng_screenreader_app_close"], false);
	ScreenReader::Shutdown();
	amssuReleaseTransferMemoryBuffer();
	debug_log_write("Fermeture de l'application.\n\n-----------------------------\n\n");
	debug_log_stop();
	
	// appletEndBlockingHomeButton();
	appletSetAutoSleepDisabled(false);
	// hiddbgExit();
	socketExit();
	romfsExit();
	consoleExit(&logs_console);
	consoleExit(&menu_console);
	appletUnlockExit();
}

void get_version_pack() {
	FILE *pack_version_file;
	pack_version_file = fopen(pack_version_local_filepath, "r");
	if (pack_version_file == NULL) {
		return;
	}
		char * buffer = (char *) malloc( 30 );
		fgets(buffer, 30, pack_version_file);
		int i = 0;
		while (1) {
			if (buffer[i] == '\n' || buffer[i] == '\0') {
				break;
			} else {
				pack_version[i] = buffer[i];
			}
			i++;
		}
		pack_version[i] = '\0';
		free( buffer );
	fclose(pack_version_file);
}

void get_last_version_pack() {
	FILE *pack_version_file;
	bool res;
	select_console(&logs_console);
	if (!beta_mode) {
		res = downloadInMemory(pack_version_url, &file_dl_in_memory, OFF, false);
	} else {
		res = downloadInMemory(pack_version_url_beta, &file_dl_in_memory, OFF, false);
	}
	if (res) {
		logs_console_clear();
		pack_version_file = fmemopen(file_dl_in_memory.memory, file_dl_in_memory.size, "r");
		if (pack_version_file == NULL) {
			select_console(&menu_console);
			free(file_dl_in_memory.memory);
			file_dl_in_memory.size = 0;
			return;
		}
		char * buffer = (char *) malloc( 30 );
		fgets(buffer, 30, pack_version_file);
		int i = 0;
		while (1) {
			if (buffer[i] == '\n' || buffer[i] == '\0') {
				break;
			} else {
				last_pack_version[i] = buffer[i];
			}
			i++;
		}
		last_pack_version[i] = '\0';
		free(buffer);
		fclose(pack_version_file);
		free(file_dl_in_memory.memory);
		file_dl_in_memory.size = 0;
	}
	select_console(&menu_console);
}

void get_last_sha256_custom_files_pack() {
	FILE *pack_sha256_file;
	bool res;

	char *url = beta_mode ? pack_custom_files_sha256_url_beta : pack_custom_files_sha256_url;
	if (strcmp(url, "") == 0) {
		custom_files_pack_sha256[0] = '\0';
		return;
	}

	res = downloadInMemory(url, &file_dl_in_memory, OFF, false);
	if (!res) {
		file_dl_in_memory.memory = NULL;
		file_dl_in_memory.size = 0;
		custom_files_pack_sha256[0] = '\0';
		return;
	}

	pack_sha256_file = fmemopen(file_dl_in_memory.memory, file_dl_in_memory.size, "r");
	if (pack_sha256_file == NULL) {
		free(file_dl_in_memory.memory);
		file_dl_in_memory.memory = NULL;
		file_dl_in_memory.size = 0;
		custom_files_pack_sha256[0] = '\0';
		return;
	}

	char buffer[65] = {0};
	if (fgets(buffer, sizeof(buffer), pack_sha256_file)) {
		strncpy(custom_files_pack_sha256, buffer, 64);
		custom_files_pack_sha256[64] = '\0';
		char *newline = strchr(custom_files_pack_sha256, '\n');
		if (newline) *newline = '\0';
	} else {
		custom_files_pack_sha256[0] = '\0';
	}

	fclose(pack_sha256_file);
	free(file_dl_in_memory.memory);
	file_dl_in_memory.memory = NULL;
	file_dl_in_memory.size = 0;
}

void get_last_sha256_pack() {
	FILE *pack_sha256_file;
	bool res;

	char *url = beta_mode ? pack_sha256_url_beta : pack_sha256_url;
	if (strcmp(url, "") == 0) {
		pack_sha256[0] = '\0';
		return;
	}

	res = downloadInMemory(url, &file_dl_in_memory, OFF, false);
	if (!res) {
		file_dl_in_memory.memory = NULL;
		file_dl_in_memory.size = 0;
		pack_sha256[0] = '\0';
		return;
	}

	logs_console_clear();
	select_console(&logs_console);

	pack_sha256_file = fmemopen(file_dl_in_memory.memory, file_dl_in_memory.size, "r");
	if (pack_sha256_file == NULL) {
		free(file_dl_in_memory.memory);
		file_dl_in_memory.memory = NULL;
		file_dl_in_memory.size = 0;
		pack_sha256[0] = '\0';
		return;
	}

	char buffer[65] = {0};
	if (fgets(buffer, sizeof(buffer), pack_sha256_file)) {
		strncpy(pack_sha256, buffer, 64);
		pack_sha256[64] = '\0';
		char *newline = strchr(pack_sha256, '\n');
		if (newline) *newline = '\0';
	} else {
		pack_sha256[0] = '\0';
	}

	fclose(pack_sha256_file);
	free(file_dl_in_memory.memory);
	file_dl_in_memory.memory = NULL;
	file_dl_in_memory.size = 0;
}

void get_last_sha256_app() {
	FILE *app_sha256_file;
	bool res;

	char *url = beta_mode ? app_sha256_url_beta : app_sha256_url;
	if (strcmp(url, "") == 0) {
		app_sha256[0] = '\0';
		return;
	}

	res = downloadInMemory(url, &file_dl_in_memory, OFF, false);
	if (!res) {
		file_dl_in_memory.memory = NULL;
		file_dl_in_memory.size = 0;
		app_sha256[0] = '\0';
		return;
	}

	logs_console_clear();
	select_console(&logs_console);

	app_sha256_file = fmemopen(file_dl_in_memory.memory, file_dl_in_memory.size, "r");
	if (app_sha256_file == NULL) {
		free(file_dl_in_memory.memory);
		file_dl_in_memory.memory = NULL;
		file_dl_in_memory.size = 0;
		app_sha256[0] = '\0';
		return;
	}

	char buffer[65] = {0};
	if (fgets(buffer, sizeof(buffer), app_sha256_file)) {
		strncpy(app_sha256, buffer, 64);
		app_sha256[64] = '\0';
		char *newline = strchr(app_sha256, '\n');
		if (newline) *newline = '\0';
	} else {
		app_sha256[0] = '\0';
	}

	fclose(app_sha256_file);
	free(file_dl_in_memory.memory);
	file_dl_in_memory.memory = NULL;
	file_dl_in_memory.size = 0;
}

void get_last_version_app() {
	strcpy(last_app_version, APP_VERSION);
	FILE *pack_version_file;
	bool res;
	select_console(&logs_console);
	if (!beta_mode) {
		res = downloadInMemory(app_version_url, &file_dl_in_memory, OFF, false);
	} else {
		res = downloadInMemory(app_version_url_beta, &file_dl_in_memory, OFF, false);
	}
	if (res) {
		logs_console_clear();
		pack_version_file = fmemopen(file_dl_in_memory.memory, file_dl_in_memory.size, "r");
		if (pack_version_file == NULL) {
			select_console(&menu_console);
			free(file_dl_in_memory.memory);
			file_dl_in_memory.size = 0;
			return;
		}
		char * buffer = (char *) malloc( 30 );
		fgets(buffer, 30, pack_version_file);
		int i = 0;
		while (1) {
			if (buffer[i] == '\n' || buffer[i] == '\0') {
				break;
			} else {
				last_app_version[i] = buffer[i];
			}
			i++;
		}
		last_app_version[i] = '\0';
		free(buffer);
		fclose(pack_version_file);
		free(file_dl_in_memory.memory);
		file_dl_in_memory.size = 0;
	}
	select_console(&menu_console);
}

void get_fw_version() {
	setsysInitialize();
	Result ret = 0;
	SetSysFirmwareVersion ver;
	if (R_FAILED(ret = setsysGetFirmwareVersion(&ver))) {
		setsysExit();
		return;
	}

	char sysVersionBuffer[50];
	snprintf(sysVersionBuffer, 50, "%u.%u.%u", ver.major, ver.minor, ver.micro);
	snprintf(firmware_version, sizeof(firmware_version), "%s", sysVersionBuffer);
	setsysExit();
}

void get_ams_version() {
	splInitialize();
	u32 ExosphereApiVersionConfigItem = 65000;
	u64 version;
	Result rc = 0;
	if (R_FAILED(rc = splGetConfig((SplConfigItem)(ExosphereApiVersionConfigItem), &version))) {
		splExit();
		return;
	}
	const u32 version_micro = (version >> 40) & 0xff;
	const u32 version_minor = (version >> 48) & 0xff;
	const u32 version_major = (version >> 56) & 0xff;
	char sysVersionBuffer[50];
	snprintf(sysVersionBuffer, 50, "%u.%u.%u", version_major, version_minor, version_micro);
	snprintf(atmosphere_version, sizeof(atmosphere_version), "%s", sysVersionBuffer);
	splExit();
	if (is_emummc()) {
		strcpy(emummc_value, "Emunand");
		smcAmsGetEmunandConfig(&emummc_paths);
		if (emummc_paths.path[0] != '\0' && emummc_paths.nintendo[0] != '\0') {
			strcpy(emummc_type, language_vars["lng_files"].c_str());
		} else if (emummc_paths.path[0] == '\0' && emummc_paths.nintendo[0] != '\0') {
			strcpy(emummc_type, language_vars["lng_partition"].c_str());
		} else {
			strcpy(emummc_type, language_vars["lng_unknown_0"].c_str());
		}
	} else {
		strcpy(emummc_value,"Sysnand");
	}
}

void get_fusee_gelee_exploit() {
	splInitialize();
	u32 ExosphereHasRcmBugPatch	   = 65004;
	u64 hardware_type;
	u64 has_rcm_bug_patch;
	Result rc = 0;
	if (R_FAILED(rc = splGetConfig(SplConfigItem_HardwareType, &hardware_type))) {
		splExit();
		return;
	}
	if (R_FAILED(rc = splGetConfig((SplConfigItem)(ExosphereHasRcmBugPatch), &has_rcm_bug_patch))) {
		splExit();
		return;
	}
	console_is_erista = hardware_type == 0 || hardware_type == 1;
	if (console_is_erista && !has_rcm_bug_patch) {
		strcpy(fusee_gelee_patch, language_vars["lng_usable"].c_str());
	} else {
		strcpy(fusee_gelee_patch, language_vars["lng_not_usable"].c_str());
	}
	if (hardware_type == 0) {
		strcpy(console_model, "Switch Erista Icosa");
	}
	if (hardware_type == 1) {
		strcpy(console_model, "Switch Erista Copper");
	}
	if (hardware_type == 2) {
		strcpy(console_model, "Switch Mariko Hoag");
	}
	if (hardware_type == 3) {
		strcpy(console_model, "Switch Mariko Iowa");
	}
	if (hardware_type == 4) {
		strcpy(console_model, "Switch Lite");
	}
		if (hardware_type == 5) {
		strcpy(console_model, "Switch OLED");
	}
	splExit();
}

void get_device_id() {
	splInitialize();
	Result rc = 0;
	if (R_FAILED(rc = splGetConfig(SplConfigItem_DeviceId, &console_id))) {
		splExit();
		return;
	}
	splExit();
}

void get_serial_number() {
	setsysInitialize();
	Result rc = 0;
	if (R_FAILED(rc = setsysGetSerialNumber(&console_serial))) {
		setsysExit();
		return;
	}
	setsysExit();
}

void pause_homebrew() {
	select_console(&logs_console);
	const std::string pauseMessage = language_vars["lng_press_any_key_to_continue"];
	printf("%s\n", pauseMessage.c_str());
	consoleUpdate(&logs_console);
	ScreenReader::SpeakContext(language_vars["lng_screenreader_context_pause"], pauseMessage, "");
	while(1) {
		padUpdate(&pad);
		u64 kDown = padGetButtonsDown(&pad);
		const u64 pressedButtons = kDown;
		const bool readerWasEnabled = ScreenReader::IsEnabled();
		ScreenReader::HandleInput(&pad, kDown);
		if (ScreenReader::IsVirtualReviewActive()) continue;
		if (readerWasEnabled && (pressedButtons & (HidNpadButton_ZR | HidNpadButton_ZL | HidNpadButton_L | HidNpadButton_R)))
			continue;
		if (kDown != 0) {
			break;
		}
	}
	logs_console_clear();
	select_console(&logs_console);
}

bool ask_question(char *question_text, ...) {
	bool rc;
	select_console(&logs_console);
	va_list v;
	va_start(v, question_text);
	va_list speech_args;
	va_copy(speech_args, v);
	vfprintf(stdout, question_text, v);
	va_end(v);
	speak_formatted_message(question_text, speech_args,
		format_screenreader_choices("lng_screenreader_choice_yes_no",
			language_vars["lng_yes"].c_str(), language_vars["lng_no"].c_str()));
	va_end(speech_args);
	printf("\n");
	printf("	[A]: ");
	printf(language_vars["lng_yes"].c_str());
	printf("		  [B]: ");
	printf(language_vars["lng_no"].c_str());
	printf("\n");
	consoleUpdate(&logs_console);
	while(1) {
		padUpdate(&pad);
		u64 kDown = padGetButtonsDown(&pad);
		ScreenReader::HandleInput(&pad, kDown);
		if (ScreenReader::IsVirtualReviewActive()) continue;
		if (kDown & HidNpadButton_A) {
			ScreenReader::Interrupt();
			rc = true;
			break;
		} else if (kDown & HidNpadButton_B) {
			ScreenReader::Interrupt();
			rc = false;
			break;
		}
	}
	logs_console_clear();
	select_console(&logs_console);
	return rc;
}

bool ask_question_with_changelog_choice(char *question_text, ...) {
	bool rc;
	select_console(&logs_console);
	va_list v;
	va_start(v, question_text);
	va_list speech_args;
	va_copy(speech_args, v);
	vfprintf(stdout, question_text, v);
	va_end(v);
	speak_formatted_message(question_text, speech_args,
		format_screenreader_choices("lng_screenreader_choice_yes_no_changelog",
			language_vars["lng_yes"].c_str(), language_vars["lng_no"].c_str(),
			language_vars["lng_display_changelog_choice"].c_str()));
	va_end(speech_args);
	printf("\n");
	printf("	[A]: ");
	printf(language_vars["lng_yes"].c_str());
	printf("		  [B]: ");
	printf(language_vars["lng_no"].c_str());
	printf("\n");
	printf("		[X]: ");
	printf(language_vars["lng_display_changelog_choice"].c_str());
	printf("\n");
	consoleUpdate(&logs_console);
	while(1) {
		padUpdate(&pad);
		u64 kDown = padGetButtonsDown(&pad);
		ScreenReader::HandleInput(&pad, kDown);
		if (ScreenReader::IsVirtualReviewActive()) continue;
		if (kDown & HidNpadButton_A) {
			ScreenReader::Interrupt();
			rc = true;
			break;
		} else if (kDown & HidNpadButton_B) {
			ScreenReader::Interrupt();
			rc = false;
			break;
		} else if (kDown & HidNpadButton_X) {
			ScreenReader::Interrupt();
			debug_log_write("Affichage du changelog.\n");
			if (!internet_is_connected()) {
				debug_log_write("Erreur: Aucune connexion à internet pour afficher le changelog.\n");
			} else {
				if (!isApplet()) {
					if (!beta_mode && strcmp(pack_changelog_url, "") != 0) {
						if (launch_sync_time()) {
							debug_log_write("Synchronisation NTP réussite.\n\n");
						} else {
							debug_log_write("Synchronisation NTP échouée.\n\n");
						}
						if (display_changelog(pack_changelog_url) && ScreenReader::IsEnabled()) {
							ScreenReader::ReadConsole(&logs_console, 0, -1,
								language_vars["lng_screenreader_context_question"], "", false, false);
						}
					} else if (beta_mode && strcmp(pack_changelog_url_beta, "") != 0) {
						if (launch_sync_time()) {
							debug_log_write("Synchronisation NTP réussite.\n\n");
						} else {
							debug_log_write("Synchronisation NTP échouée.\n\n");
						}
						if (display_changelog(pack_changelog_url_beta) && ScreenReader::IsEnabled()) {
							ScreenReader::ReadConsole(&logs_console, 0, -1,
								language_vars["lng_screenreader_context_question"], "", false, false);
						}
					} else {
					debug_log_write("Affichage du changelog impossible car aucune adresse indiquée dans la configuration du homebrew.\n");
					}
				} else {
				debug_log_write("Affichage du changelog impossible car homebrew lancé en mode applet.\n");
				}
				debug_log_write("\n");
			}
		}
	}
	logs_console_clear();
	select_console(&logs_console);
	return rc;
}

u64 ask_question_2(char *question_text, ...) {
	select_console(&logs_console);
	va_list v;
	va_start(v, question_text);
	va_list speech_args;
	va_copy(speech_args, v);
	vfprintf(stdout, question_text, v);
	va_end(v);
	speak_formatted_message(question_text, speech_args);
	va_end(speech_args);
	printf("\n");
	consoleUpdate(&logs_console);
	while(1) {
		padUpdate(&pad);
		u64 kDown = padGetButtonsDown(&pad);
		ScreenReader::HandleInput(&pad, kDown);
		if (ScreenReader::IsVirtualReviewActive()) continue;
		if (kDown!= 0) {
			ScreenReader::Interrupt();
			logs_console_clear();
			select_console(&logs_console);
			return kDown;
		}
	}
}

bool protected_ask_question(char *question_text, ...) {
	bool rc;
	select_console(&logs_console);
	printf("\x1B[31m");
	va_list v;
	va_start(v, question_text);
	va_list speech_args;
	va_copy(speech_args, v);
	vfprintf(stdout, question_text, v);
	va_end(v);
	speak_formatted_message(question_text, speech_args,
		format_screenreader_choices("lng_screenreader_choice_protected_yes_no",
			language_vars["lng_yes"].c_str(), language_vars["lng_no"].c_str()));
	va_end(speech_args);
	printf("\x1B[37m");
	printf("\n");
	printf("	[L+R+LT+RT+A]: ");
	printf(language_vars["lng_yes"].c_str());
	printf("		  [B]: ");
	printf(language_vars["lng_no"].c_str());
	printf("\n");
	consoleUpdate(&logs_console);
	while(1) {
		padUpdate(&pad);
		u64 kDown = padGetButtonsDown(&pad);
		ScreenReader::HandleInput(&pad, kDown);
		if (ScreenReader::IsVirtualReviewActive()) continue;
		u64 kHeld = padGetButtons(&pad);
		if (kHeld & HidNpadButton_L && kHeld & HidNpadButton_R && kHeld & HidNpadButton_ZL && kHeld & HidNpadButton_ZR && kHeld & HidNpadButton_A) {
			ScreenReader::Interrupt();
			rc = true;
			break;
		} else if (kDown & HidNpadButton_B) {
			ScreenReader::Interrupt();
			rc = false;
			break;
		}
	}
	logs_console_clear();
	select_console(&logs_console);
	return rc;
}

bool konami_code_protected_ask_question(char *question_text, ...) {
	bool rc;
	HidNpadButton konami_code[] = {HidNpadButton_Up, HidNpadButton_Up, HidNpadButton_Down, HidNpadButton_Down, HidNpadButton_Left, HidNpadButton_Right, HidNpadButton_Left, HidNpadButton_Right, HidNpadButton_B, HidNpadButton_A};
	int test_code = 0;
	select_console(&logs_console);
	printf("\x1B[31m");
	va_list v;
	va_start(v, question_text);
	va_list speech_args;
	va_copy(speech_args, v);
	vfprintf(stdout, question_text, v);
	va_end(v);
	speak_formatted_message(question_text, speech_args,
		format_screenreader_choices("lng_screenreader_choice_konami_yes_no",
			language_vars["lng_yes"].c_str(), language_vars["lng_no"].c_str()));
	va_end(speech_args);
	printf("\x1B[37m");
	printf("\n");
	printf("	[Konami Code]: ");
	printf(language_vars["lng_yes"].c_str());
	printf("		  [X]: ");
	printf(language_vars["lng_no"].c_str());
	printf("\n");
	consoleUpdate(&logs_console);
	while(1) {
		padUpdate(&pad);
		u64 kDown = padGetButtonsDown(&pad);
		ScreenReader::HandleInput(&pad, kDown);
		if (ScreenReader::IsVirtualReviewActive()) continue;
		if (kDown & HidNpadButton_StickLLeft || kDown & HidNpadButton_StickLRight || kDown & HidNpadButton_StickLUp || kDown & HidNpadButton_StickLDown || kDown & HidNpadButton_StickRLeft || kDown & HidNpadButton_StickRRight || kDown & HidNpadButton_StickRUp || kDown & HidNpadButton_StickRDown || kDown == 0) {
			continue;
		}
		if (kDown == konami_code[test_code]) {
			if (test_code+1 == sizeof (konami_code) / sizeof(HidNpadButton)) {
				ScreenReader::Interrupt();
				rc = true;
			} else {
				test_code++;
				continue;
			}
			break;
		} else if (kDown & HidNpadButton_X) {
			ScreenReader::Interrupt();
			rc = false;
			break;
		} else {
			test_code = 0;
		}
	}
	logs_console_clear();
	select_console(&logs_console);
	return rc;
}

/* Ancienne implémentation de l’affichage des informations de la console, conservée pour référence :
void display_infos(int cursor) {
	fullscreen_menu();
	debug_log_write("Affichage des informations.\n");
	if (!beta_mode) {
		printf("\x1B[36m");
		printf(language_vars["lng_title"].c_str(), APP_TITLE, APP_VERSION, APP_AUTHOR);
	} else {
		printf("\x1B[31m");
		printf(language_vars["lng_title_beta"].c_str(), APP_TITLE, APP_VERSION, APP_AUTHOR);
	}
	if (debug_enabled) {
		printf(" - Debug");
	}
	printf("\x1B[37m\n\n");
	printf(language_vars["lng_infos_begin"].c_str());
	printf("\n\n");
	if (isApplet()) {
		printf(language_vars["lng_infos_is_applet"].c_str());
	} else {
		printf(language_vars["lng_infos_is_not_applet"].c_str());
	}
	printf("\n");
	printf(language_vars["lng_infos_pack_version"].c_str(), pack_version);
	printf("\n");
	printf(language_vars["lng_infos_last_pack_version"].c_str(), last_pack_version);
	printf("\n");
	printf(language_vars["lng_infos_console_id"].c_str(), console_id);
	printf("\n");
	if ((console_serial.number[0] == 'x' && console_serial.number[1] == 'a' && console_serial.number[2] == 'w' && console_serial.number[3] == '0') || (console_serial.number[0] == 'X' && console_serial.number[1] == 'A' && console_serial.number[2] == 'W' && console_serial.number[3] == '0')) {
		printf(language_vars["lng_infos_serial_incognito"].c_str());
	} else {
		printf(language_vars["lng_infos_serial"].c_str(), console_serial.number);
	}
	printf("\n");
	if (!is_emummc()) {
		printf(language_vars["lng_infos_sysnand"].c_str(), emummc_value);
	} else {
		printf(language_vars["lng_infos_emunand"].c_str(), emummc_value, emummc_type);
		// printf(language_vars["lng_infos_emunand"].c_str(), emummc_value);
	}
	printf("\n");
	printf(language_vars["lng_infos_console_model"].c_str(), console_model);
	printf("\n");
	printf(language_vars["lng_infos_fusee_gelee_patch"].c_str(), fusee_gelee_patch);
	printf("\n");
	printf(language_vars["lng_infos_actual_firmware_version"].c_str(), firmware_version);
	printf("\n");
	printf(language_vars["lng_infos_actual_atmosphere_version"].c_str(), atmosphere_version);
	printf("\n");
	int test_90dns=checkHostnames();
	if (test_90dns == 0) {
		printf(language_vars["lng_infos_90dns_status_ok"].c_str());
	} else if (test_90dns == 1) {
		printf(language_vars["lng_infos_90dns_status_no_conection"].c_str());
	} else if (test_90dns == 2) {
		printf(language_vars["lng_infos_90dns_status_not_protected"].c_str());
	} else {
		printf(language_vars["lng_infos_90dns_status_error"].c_str());
	}
	printf("\n");
	if (GetChargerType() == 0) {
		printf(language_vars["lng_infos_official_charge"].c_str(), get_battery_charge());
	} else if (GetChargerType() == 1) {
		printf(language_vars["lng_infos_usb_charge"].c_str(), get_battery_charge());
	} else {
		printf(language_vars["lng_infos_no_charge"].c_str(), get_battery_charge());
	}
	printf("\n");
	if (hekate_autoboot == 0) {
		printf(language_vars["lng_infos_hekate_autoboot_enabled"].c_str());
	} else {
		printf(language_vars["lng_infos_hekate_autoboot_disabled"].c_str());
	}
	printf("\n\n");
	printf(language_vars["lng_press_b_to_go_back"].c_str());
	consoleUpdate(&menu_console);
	ScreenReader::ReadConsole(&menu_console, 0, -1,
		language_vars["lng_screenreader_context_information"]);
	while(1) {
		padUpdate(&pad);
		u64 kDown = padGetButtonsDown(&pad);
		ScreenReader::HandleInput(&pad, kDown);
		if (ScreenReader::IsVirtualReviewActive()) continue;
		if (kDown & HidNpadButton_B) {
			ScreenReader::Interrupt();
			break;
		}
	}
	consoleClear();
	consoleUpdate(&menu_console);
	set_consoles_default_size();
}

*/

void display_infos(int cursor) {
	(void)cursor;
	debug_log_write("Affichage des informations dans TextWindow.\n");

	char globalTitle[256];
	if (!beta_mode)
		snprintf(globalTitle, sizeof(globalTitle), language_vars["lng_title"].c_str(), APP_TITLE, APP_VERSION, APP_AUTHOR);
	else
		snprintf(globalTitle, sizeof(globalTitle), language_vars["lng_title_beta"].c_str(), APP_TITLE, APP_VERSION, APP_AUTHOR);
	if (debug_enabled) {
		const size_t length = strlen(globalTitle);
		if (length + 8 < sizeof(globalTitle))
			strcat(globalTitle, " - Debug");
	}

	std::vector<std::vector<std::string>> tabs(1);
	std::vector<std::string>& lines = tabs[0];
	char line[512];

	lines.push_back(language_vars["lng_infos_begin"]);
	lines.push_back("");
	if (isApplet())
		lines.push_back(language_vars["lng_infos_is_applet"]);
	else
		lines.push_back(language_vars["lng_infos_is_not_applet"]);

	snprintf(line, sizeof(line), language_vars["lng_infos_pack_version"].c_str(), pack_version);
	lines.push_back(line);
	snprintf(line, sizeof(line), language_vars["lng_infos_last_pack_version"].c_str(), last_pack_version);
	lines.push_back(line);
	snprintf(line, sizeof(line), language_vars["lng_infos_console_id"].c_str(), console_id);
	lines.push_back(line);

	if ((console_serial.number[0] == 'x' && console_serial.number[1] == 'a' && console_serial.number[2] == 'w' && console_serial.number[3] == '0') ||
		(console_serial.number[0] == 'X' && console_serial.number[1] == 'A' && console_serial.number[2] == 'W' && console_serial.number[3] == '0')) {
		lines.push_back(language_vars["lng_infos_serial_incognito"]);
	} else {
		snprintf(line, sizeof(line), language_vars["lng_infos_serial"].c_str(), console_serial.number);
		lines.push_back(line);
	}

	if (!is_emummc())
		snprintf(line, sizeof(line), language_vars["lng_infos_sysnand"].c_str(), emummc_value);
	else
		snprintf(line, sizeof(line), language_vars["lng_infos_emunand"].c_str(), emummc_value, emummc_type);
	lines.push_back(line);

	snprintf(line, sizeof(line), language_vars["lng_infos_console_model"].c_str(), console_model);
	lines.push_back(line);
	snprintf(line, sizeof(line), language_vars["lng_infos_fusee_gelee_patch"].c_str(), fusee_gelee_patch);
	lines.push_back(line);
	snprintf(line, sizeof(line), language_vars["lng_infos_actual_firmware_version"].c_str(), firmware_version);
	lines.push_back(line);
	snprintf(line, sizeof(line), language_vars["lng_infos_actual_atmosphere_version"].c_str(), atmosphere_version);
	lines.push_back(line);

	const int dnsStatus = checkHostnames();
	if (dnsStatus == 0)
		lines.push_back(language_vars["lng_infos_90dns_status_ok"]);
	else if (dnsStatus == 1)
		lines.push_back(language_vars["lng_infos_90dns_status_no_conection"]);
	else if (dnsStatus == 2)
		lines.push_back(language_vars["lng_infos_90dns_status_not_protected"]);
	else
		lines.push_back(language_vars["lng_infos_90dns_status_error"]);

	const int chargerType = GetChargerType();
	const u32 batteryCharge = get_battery_charge();
	if (chargerType == 0)
		snprintf(line, sizeof(line), language_vars["lng_infos_official_charge"].c_str(), batteryCharge);
	else if (chargerType == 1)
		snprintf(line, sizeof(line), language_vars["lng_infos_usb_charge"].c_str(), batteryCharge);
	else
		snprintf(line, sizeof(line), language_vars["lng_infos_no_charge"].c_str(), batteryCharge);
	lines.push_back(line);

	if (hekate_autoboot == 0)
		lines.push_back(language_vars["lng_infos_hekate_autoboot_enabled"]);
	else
		lines.push_back(language_vars["lng_infos_hekate_autoboot_disabled"]);

	TextWindow::Show(globalTitle, language_vars["lng_screenreader_context_information"], tabs);
}

void record_infos() {
	debug_log_write("Ecriture des informations dans le fichier d'informations.\n");
	select_console(&logs_console);
	FILE *log_infos;
	log_infos = fopen("switch/AIO_LS_pack_Updater/console_infos.log", "w");
	if ( log_infos == NULL ) {
		printf(language_vars["lng_record_infos_log_not_open_error"].c_str());
		ScreenReader::SpeakContext(language_vars["lng_screenreader_context_information"],
			language_vars["lng_record_infos_log_not_open_error"], "", -1, -1, true);
		printf("\n");
		consoleUpdate(&logs_console);
		return;
	}
	fprintf(log_infos, language_vars["lng_infos_begin"].c_str());
	fprintf(log_infos, "\n\n");
	if (isApplet()) {
		fprintf(log_infos, language_vars["lng_infos_is_applet"].c_str());
	} else {
		fprintf(log_infos, language_vars["lng_infos_is_not_applet"].c_str());
	}
	fprintf(log_infos, "\n");
	fprintf(log_infos, language_vars["lng_infos_pack_version"].c_str(), pack_version);
	fprintf(log_infos, "\n");
	fprintf(log_infos, language_vars["lng_infos_last_pack_version"].c_str(), last_pack_version);
	fprintf(log_infos, "\n");
	fprintf(log_infos, language_vars["lng_infos_console_id"].c_str(), console_id);
	fprintf(log_infos, "\n");
	if ((console_serial.number[0] == 'x' && console_serial.number[1] == 'a' && console_serial.number[2] == 'w' && console_serial.number[3] == '0') || (console_serial.number[0] == 'X' && console_serial.number[1] == 'A' && console_serial.number[2] == 'W' && console_serial.number[3] == '0')) {
		fprintf(log_infos, language_vars["lng_infos_serial_incognito"].c_str());
	} else {
		fprintf(log_infos, language_vars["lng_infos_serial"].c_str(), console_serial.number);
	}
	fprintf(log_infos, "\n");
	if (!is_emummc()) {
		fprintf(log_infos, language_vars["lng_infos_sysnand"].c_str(), emummc_value);
	} else {
		fprintf(log_infos, language_vars["lng_infos_emunand"].c_str(), emummc_value, emummc_type);
		// fprintf(log_infos, language_vars["lng_infos_emunand"].c_str(), emummc_value);
	}
	fprintf(log_infos, "\n");
	fprintf(log_infos, language_vars["lng_infos_console_model"].c_str(), console_model);
	fprintf(log_infos, "\n");
	fprintf(log_infos, language_vars["lng_infos_fusee_gelee_patch"].c_str(), fusee_gelee_patch);
	fprintf(log_infos, "\n");
		// struct statvfs s;
		// statvfs("payload.bin", &s);
		// fprintf(log_infos, "%i\n", s.f_basetype);
		// Result res;
		// fprintf(log_infos, "%i\n", system("stat -f -c '%t' ./payload.bin > sdmc:/t.txt"));
		// res = fsIsExFatSupported(&sd_is_exfat);
		// fprintf(log_infos, "Exfat : %i - %d\n", sd_is_exfat, res);
	// if (sd_is_exfat) {
		// fprintf(log_infos, "Formatage de la SD: EXFAT\n");
	// } else {
		// fprintf(log_infos, "Formatage de la SD: FAT32\n");
	// }
	fprintf(log_infos, language_vars["lng_infos_actual_firmware_version"].c_str(), firmware_version);
	fprintf(log_infos, "\n");
	fprintf(log_infos, language_vars["lng_infos_actual_atmosphere_version"].c_str(), atmosphere_version);
	fprintf(log_infos, "\n");
	int test_90dns=checkHostnames();
	if (test_90dns == 0) {
		fprintf(log_infos, language_vars["lng_infos_90dns_status_ok"].c_str());
	} else if (test_90dns == 1) {
		fprintf(log_infos, language_vars["lng_infos_90dns_status_no_conection"].c_str());
	} else if (test_90dns == 2) {
		fprintf(log_infos, language_vars["lng_infos_90dns_status_not_protected"].c_str());
	} else {
		fprintf(log_infos, language_vars["lng_infos_90dns_status_error"].c_str());
	}
	fprintf(log_infos, "\n");
	if (GetChargerType() == 0) {
		fprintf(log_infos, language_vars["lng_infos_official_charge"].c_str(), get_battery_charge());
	} else if (GetChargerType() == 1) {
		fprintf(log_infos, language_vars["lng_infos_usb_charge"].c_str(), get_battery_charge());
	} else {
		fprintf(log_infos, language_vars["lng_infos_no_charge"].c_str(), get_battery_charge());
	}
	fprintf(log_infos, "\n");
	if (hekate_autoboot == 0) {
		fprintf(log_infos, language_vars["lng_infos_hekate_autoboot_enabled"].c_str());
	} else {
		fprintf(log_infos, language_vars["lng_infos_hekate_autoboot_disabled"].c_str());
	}
	fprintf(log_infos, "\n");
	// fprintf(log_infos, "Infos batterie et chargeur : %i, %d%% %i", IsChargingEnabled(), get_battery_charge(), GetChargerType());
	// fprintf(log_infos, "%s", language_vars["lng_title"].c_str());
	printf(language_vars["lng_record_infos_success"].c_str());
	consoleUpdate(&logs_console);
	ScreenReader::SpeakContext(language_vars["lng_screenreader_context_information"],
		language_vars["lng_record_infos_success"], "", -1, -1, true);
	fclose(log_infos);
}

void force_reboot() {
		FILE *payload_file;
	payload_file = fopen("/payload.bin.temp", "rb");
	if (payload_file) {
		fclose(payload_file);
	} else {
		rename("/payload.bin", "/payload.bin.temp");
		custom_cp((char*) "romfs:/payload/ams_rcm.bin", (char*) "/payload.bin");
	}
	create_empty_file("/switch/AIO_LS_pack_Updater/called_via_AIO_LS_pack_Updater");
	appExit();
	if (R_FAILED(appletRequestToReboot())) {
		spsmInitialize();
		spsmShutdown(true);
	}
	spsmExit();
}

void simple_reboot() {
	appExit();
	if (R_FAILED(appletRequestToReboot())) {
		spsmInitialize();
		spsmShutdown(true);
	}
	spsmExit();
}

void aply_reboot() {
	if (console_is_erista) {
		rebootAms_rcm();
	} else {
		force_reboot();
	}
}

void switch_app_mode() {
	if (!beta_mode) {
		debug_log_write("Switch de l'application en mode Beta.\n");
		ScreenReader::SpeakAndWait(language_vars["lng_screenreader_beta_switch"], false);
		beta_mode = true;
	} else {
		debug_log_write("Switch de l'application en mode normal.\n");
		ScreenReader::SpeakAndWait(language_vars["lng_screenreader_normal_switch"], false);
		beta_mode = false;
	}
}

bool install_hbmenu() {
	debug_log_write("Installation du HBMenu.\n");
	printDisplay(language_vars["lng_hbmenu_install_begin"].c_str());
	printDisplay("\n\n");
	std::vector<std::filesystem::path> nsp_list;
	std::filesystem::path nsp_path;
	inst::util::initInstallServices();
	std::vector<std::pair<u64, u32>> installedTitles;
	installedTitles = inst::util::listInstalledTitles();
	for (long unsigned int i = 0; i < installedTitles.size(); i++) {
		if (installedTitles[i].first == hbmenu_title_id) {
			// if (!titleid_curently_launched(hbmenu_title_id)) {
				debug_log_write("Désinstallation du HBMenu.\n");
				printDisplay(language_vars["lng_hbmenu_install_uninstall_begin"].c_str());
				printDisplay("\n");
				if (R_FAILED(hos::RemoveTitle(hos::Locate(hbmenu_title_id)))) {
					debug_log_write("Erreur durant la désinstallation du HBMenu.\n\n");
					printDisplay("\033[0;31m");
					printDisplay(language_vars["lng_hbmenu_install_uninstall_error"].c_str());
					printDisplay("\033[0;37m\n\n");
					inst::util::deinitInstallServices();
					ScreenReader::ReadConsole(&logs_console, 0, -1, language_vars["lng_screenreader_context_operation"]);
					return false;
				} else {
		debug_log_write("Désinstallation du HBMenu OK.\n");
					printDisplay("\033[0;32m");
					printDisplay(language_vars["lng_hbmenu_install_uninstall_success"].c_str());
					printDisplay("\033[0;37m\n\n");
				}
			// } else {
				// printDisplay("\033[0;31mErreur: Vous avez choisi d'installer l'icone du Homebrew Menu mais vous avez lance celui-ci, ceci est impossible, veuillez quitter cette version du Homebrew Menu lancee en mode application (non lancee en mode applet).\nPour corriger ce probleme vous pouvez lancer ce homebrew via l'album (mode applet a n'utiliser eventuellement que pour cette action specifique) ou maintenir \"R\" durant le lancement d'un autre contenu installe sur la console.\nAnulation de l'installation.\033[0;37m\n\n");
				// inst::util::deinitInstallServices();
				// return false;
			// }
			break;
		}
	}
		inst::util::deinitInstallServices();
	if (strcmp(firmware_version, "inconnue") == 0 || strcmp(firmware_version, "") == 0) {
		nsp_path = "romfs:/nsp/hbmenu.nsp";
	} else {
		char *c1 = substr(firmware_version, 1, 1);
		if (strcmp(c1, ".") == 0) {
			char *c2 = substr(firmware_version, 0, 1);
			if (atoi(c2) < 5) {
				nsp_path = "romfs:/nsp/hbmenu.nsp";
			} else {
				nsp_path = "romfs:/nsp/hbmenu_firmware_5.x.x+_only.nsp";
			}
			free(c2);
		} else {
			nsp_path = "romfs:/nsp/hbmenu_firmware_5.x.x+_only.nsp";
		}
		free(c1);
	}
	debug_log_write("NSP du HBMenu choisi: %s\n", nsp_path.filename().c_str());
	nsp_list.push_back(nsp_path);
	if (nspInstStuff::installNspFromFile(nsp_list, 1)) {
		debug_log_write("Installation du HBMenu OK.\n\n");
		printDisplay("\033[0;32m");
		printDisplay(language_vars["lng_hbmenu_install_success"].c_str());
		printDisplay("\033[0;37m\n");
		ScreenReader::ReadConsole(&logs_console, 0, -1, language_vars["lng_screenreader_context_operation"]);
		return true;
	} else {
		debug_log_write("Erreur d'installation du HBMenu.\n\n");
		printDisplay("\033[0;31m");
		printDisplay(language_vars["lng_hbmenu_install_error"].c_str());
		printDisplay("\033[0;37m\n");
		ScreenReader::ReadConsole(&logs_console, 0, -1, language_vars["lng_screenreader_context_operation"]);
		return false;
	}
}

bool install_app_fwd() {
	debug_log_write("Installation du forwarder du homebrew.\n");
	printDisplay(language_vars["lng_app_fwd_install_begin"].c_str());
	printDisplay("\n\n");
	std::vector<std::filesystem::path> nsp_list;
	std::filesystem::path nsp_path;
	inst::util::initInstallServices();
	std::vector<std::pair<u64, u32>> installedTitles;
	installedTitles = inst::util::listInstalledTitles();
	for (long unsigned int i = 0; i < installedTitles.size(); i++) {
		if (installedTitles[i].first == app_title_id) {
			debug_log_write("Désinstallation du forwarder du homebrew.\n");
			printDisplay(language_vars["lng_hbmenu_install_uninstall_begin"].c_str());
			printDisplay("\n");
			if (R_FAILED(hos::RemoveTitle(hos::Locate(app_title_id)))) {
				debug_log_write("Erreur durant la désinstallation du forwarder du homebrew.\n\n");
				printDisplay("\033[0;31m");
				printDisplay(language_vars["lng_hbmenu_install_uninstall_error"].c_str());
				printDisplay("\033[0;37m\n\n");
				inst::util::deinitInstallServices();
				ScreenReader::ReadConsole(&logs_console, 0, -1, language_vars["lng_screenreader_context_operation"]);
				return false;
			} else {
	debug_log_write("Désinstallation du forwarder du homebrew OK.\n");
				printDisplay("\033[0;32m");
				printDisplay(language_vars["lng_hbmenu_install_uninstall_success"].c_str());
				printDisplay("\033[0;37m\n\n");
			}
			break;
		}
	}
		inst::util::deinitInstallServices();
	nsp_path = "romfs:/nsp/AIO_LS_pack_Updater_0157ba2eaeab0000.nsp";
	nsp_list.push_back(nsp_path);
	if (nspInstStuff::installNspFromFile(nsp_list, 1)) {
		debug_log_write("Installation du forwarder du homebrew OK.\n\n");
		printDisplay("\033[0;32m");
		printDisplay(language_vars["lng_app_fwd_install_success"].c_str());
		printDisplay("\033[0;37m\n");
		ScreenReader::ReadConsole(&logs_console, 0, -1, language_vars["lng_screenreader_context_operation"]);
		return true;
	} else {
		debug_log_write("Erreur d'installation du forwarder du homebrew.\n\n");
		printDisplay("\033[0;31m");
		printDisplay(language_vars["lng_app_fwd_install_error"].c_str());
		printDisplay("\033[0;37m\n");
		ScreenReader::ReadConsole(&logs_console, 0, -1, language_vars["lng_screenreader_context_operation"]);
		return false;
	}
}

void menu_init() {
OPTION_LIST[0] = language_vars["lng_update_app_menu"].c_str();
	OPTION_LIST[1] = language_vars["lng_update_pack_menu"].c_str();
	OPTION_LIST[2] = language_vars["lng_update_firmware_menu"].c_str();
	OPTION_LIST[3] = language_vars["lng_update_hbmenu_menu"].c_str();
	OPTION_LIST[4] = language_vars["lng_set_90dns_menu"].c_str();
	OPTION_LIST[5] = language_vars["lng_protect_console_menu"].c_str();
	OPTION_LIST[6] = language_vars["lng_install_app_fwd_menu"].c_str();
	OPTION_LIST[7] = language_vars["lng_reset_parental_control_menu"].c_str();
	OPTION_LIST[8] = language_vars["lng_sync_time_menu"].c_str();
	OPTION_LIST[9] = language_vars["lng_reset_menu"].c_str();
	OPTION_LIST[10] = language_vars["lng_payload_menu"].c_str();
}

void set_emummc_values() {
	int emummc_value = get_emunand_type();
	if (emummc_value == 0) {
		memset(emummc_type, '\0', sizeof(emummc_type));
	} else if (emummc_value == 1) {
		strcpy(emummc_type, language_vars["lng_files"].c_str());
	} else if (emummc_value == 2) {
		strcpy(emummc_type, language_vars["lng_partition"].c_str());
	}
}

static FirmwareChoice selectedExternalFirmware;
static bool externalFirmwareSelected = false;
static std::string externalFirmwarePath;
static bool firmwareInstallRequestedFromPack = false;

static bool choose_firmware_source(bool automaticMode) {
	externalFirmwareSelected = false;
	selectedExternalFirmware = FirmwareChoice();
	externalFirmwarePath.clear();
	if (automaticMode) {
		debug_log_write("Mode automatique: utilisation obligatoire du firmware fourni avec le pack.\n");
		return true;
	}
	if (!ask_question((char*)language_vars["lng_ask_firmware_external_source"].c_str()))
		return true;
	const FirmwareSelectionResult result = select_external_firmware(selectedExternalFirmware);
	// La fenêtre de sélection restaure la console de logs, mais son contenu ne doit
	// pas rester visible derrière les questions suivantes du parcours.
	logs_console_clear();
	select_console(&logs_console);
	if (result == FirmwareSelectionPack) return true;
	if (result != FirmwareSelectionExternal) {
		debug_log_write("FirmwareManager: sélection externe impossible ou annulée.\n");
		return false;
	}
	externalFirmwareSelected = true;
	return true;
}

bool fnc_install_firmware(const char* firmwareOverridePath = NULL) {
#if MEMORY_DIAGNOSTICS
	MemoryDiagnosticsLogMemory("entrée fnc_install_firmware, avant préparation Daybreak");
#endif
	debug_log_write("Début de l'installation du firmware.\n");
	// La sélection de la source est décidée par choose_firmware_source() au point d'entrée
	// du parcours. Ne pas la réinitialiser ici : le firmware seul reste interactif même
	// lorsqu'une auto-config est active.
	if (firmwareOverridePath == NULL && externalFirmwareSelected) {
		if (!prepare_external_firmware(selectedExternalFirmware, externalFirmwarePath)) {
			printDisplay("\033[0;31m");
			printDisplay(language_vars["lng_firmware_download_extract_error"].c_str());
			printDisplay("\033[0;37m\n");
			ScreenReader::ReadConsole(&logs_console, 0, -1, language_vars["lng_screenreader_context_operation"]);
			return false;
		}
		firmwareOverridePath = externalFirmwarePath.c_str();
	}
	const char* selectedFirmwarePath = firmwareOverridePath;
	if (selectedFirmwarePath == NULL)
		selectedFirmwarePath = beta_mode ? firmware_path_beta : firmware_path;
	DIR *dir;
	dir = opendir(selectedFirmwarePath);
	if (dir != NULL) {
		closedir(dir);
		/*
		custom_cp((char*) "romfs:/nro/Daybreak-cli.nro", (char*) "/switch/AIO_LS_pack_Updater/Daybreak-cli.nro");
		char temp_setting[FS_MAX_PATH+100]= "";
		if (!beta_mode) {
			strcat(strcat(strcat(temp_setting, "\"/switch/AIO_LS_pack_Updater/Daybreak-cli.nro\" \""), firmware_path), "\" \"false\" \"true\" \"false\"");
		} else {
			strcat(strcat(strcat(temp_setting, "\"/switch/AIO_LS_pack_Updater/Daybreak-cli.nro\" \""), firmware_path_beta), "\" \"false\" \"true\" \"false\"");
		}
		printf("\033[0;32m\nFinis!\nApplication de la mise a jour dans 5 secondes :)\033[0;37m\n");
		consoleUpdate(&logs_console);
		sleep(5);
		appExit();
		envSetNextLoad("/switch/AIO_LS_pack_Updater/Daybreak-cli.nro", temp_setting);
		return 0;
		*/
		if (!beta_mode) {
#if MEMORY_DIAGNOSTICS
			MemoryDiagnosticsLogMemory("juste avant daybreak_main, firmware stable");
#endif
			const bool daybreakResult = daybreak_main((char*)selectedFirmwarePath, 2, 1, 2);
			if (daybreakResult) {
				debug_log_write("Installation du firmware OK.\n\n");
				printDisplay("\033[0;32m\n");
				printDisplay(language_vars["lng_install_firmware_end_success"].c_str());
				printDisplay("\033[0;37m\n");
				ScreenReader::ReadConsole(&logs_console, 0, -1, language_vars["lng_screenreader_context_operation"]);
				return true;
			} else {
				debug_log_write("Erreur d'installation du firmware.\n\n");
				printDisplay("\033[0;31m\n");
				printDisplay(language_vars["lng_install_firmware_end_error"].c_str());
				printDisplay("\033[0;37m\n");
				ScreenReader::ReadConsole(&logs_console, 0, -1, language_vars["lng_screenreader_context_operation"]);
				if (daybreak_requires_reboot()) {
					debug_log_write("Daybreak a accepté le transfert mais a échoué ensuite : redémarrage obligatoire avant toute nouvelle tentative.\n");
					sleep(5);
					aply_reboot();
				}
				return false;
			}
		} else {
#if MEMORY_DIAGNOSTICS
			MemoryDiagnosticsLogMemory("juste avant daybreak_main, firmware beta");
#endif
			const bool daybreakResult = daybreak_main((char*)selectedFirmwarePath, 2, 1, 2);
			if (daybreakResult) {
				debug_log_write("Installation du firmware OK.\n\n");
				printDisplay("\033[0;32m\n");
				printDisplay(language_vars["lng_install_firmware_end_success"].c_str());
				printDisplay("\033[0;37m\n");
				ScreenReader::ReadConsole(&logs_console, 0, -1, language_vars["lng_screenreader_context_operation"]);
				return true;
			} else {
				debug_log_write("Erreur d'installation du firmware.\n\n");
				printDisplay("\033[0;31m\n");
				printDisplay(language_vars["lng_install_firmware_end_error"].c_str());
				printDisplay("\033[0;37m\n");
				ScreenReader::ReadConsole(&logs_console, 0, -1, language_vars["lng_screenreader_context_operation"]);
				if (daybreak_requires_reboot()) {
					debug_log_write("Daybreak a accepté le transfert mais a échoué ensuite : redémarrage obligatoire avant toute nouvelle tentative.\n");
					sleep(5);
					aply_reboot();
				}
				return false;
			}
		}
	} else {
		debug_log_write("Erreur, répertoire du firmware \"%s\" non trouvé.\n\n", selectedFirmwarePath);
		printDisplay("\033[0;31m");
		printDisplay(language_vars["lng_install_firmware_error_folder_not_found"].c_str());
		printDisplay("\033[0;37m\n");
		ScreenReader::ReadConsole(&logs_console, 0, -1, language_vars["lng_screenreader_context_operation"]);
		return false;
	}
	return false;
}

void debug_write_config_infos() {
	debug_log_write("Configurations:\n");
	debug_log_write("URL du pack: %s\n", CFW_URL);
	debug_log_write("URL du sha256 du pack: %s\n", pack_sha256_url);
	debug_log_write("URL du changelog du pack: %s\n", pack_changelog_url);
	debug_log_write("URL du pack beta: %s\n", CFW_URL_beta);
	debug_log_write("URL du sha256 du pack beta: %s\n", pack_sha256_url_beta);
	debug_log_write("URL du changelog du pack beta: %s\n", pack_changelog_url_beta);
	debug_log_write("URL du zip complémentaire au pack: %s\n", pack_custom_files_url);
	debug_log_write("URL du zip complémentaire au pack beta: %s\n", pack_custom_files_url_beta);
	debug_log_write("URL du sha256 du zip complémentaire au pack: %s\n", pack_custom_files_url);
	debug_log_write("URL du sha256 du zip complémentaire au pack beta: %s\n", pack_custom_files_url_beta);
	debug_log_write("Début du chemin du pack dans le zip complémentaire au pack: %s\n", pack_custom_files_subfolder_in_zip);
	debug_log_write("Début du chemin du pack dans le zip complémentaire au pack beta: %s\n", pack_custom_files_subfolder_in_zip_beta);
	debug_log_write("Taille du zip complémentaire au pack: %lli\n", pack_custom_files_size);
	debug_log_write("Taille du zip complémentaire au pack beta: %lli\n", pack_custom_files_size_beta);
	debug_log_write("URL de la version du pack: %s\n", pack_version_url);
	debug_log_write("URL de la version du pack beta: %s\n", pack_version_url_beta);
	debug_log_write("Chemin du fichier local de la version du pack: %s\n", pack_version_local_filepath);
	debug_log_write("Chemin du fichier local de la version du pack beta: %s\n", pack_version_local_filepath_beta);
	debug_log_write("Début du chemin du pack dans le zip: %s\n", subfolder_in_zip);
	debug_log_write("Début du chemin du pack dans le zip beta: %s\n", subfolder_in_zip_beta);
	debug_log_write("Taille du pack: %lli\n", pack_size);
	debug_log_write("Taille du pack beta: %lli\n", pack_size_beta);
	debug_log_write("URL de l'application: %s\n", APP_URL);
	debug_log_write("URL du sha256 de l'application: %s\n", app_sha256_url);
	debug_log_write("URL de la dernière version de l'application: %s\n", app_version_url);
	debug_log_write("URL de l'application beta: %s\n", APP_URL_beta);
	debug_log_write("URL du sha256 de l'application beta: %s\n", app_sha256_url_beta);
	debug_log_write("URL de la dernière version de l'application beta: %s\n", app_version_url_beta);
	debug_log_write("Chemin local du firmware: %s\n", firmware_path);
	debug_log_write("Chemin local du firmware beta: %s\n", firmware_path_beta);
	debug_log_write("URL de la liste des firmwares: %s\n", firmware_list_url);
	debug_log_write("URL de la liste des firmwares beta: %s\n", firmware_list_url_beta);
	debug_log_write("Chemin du logo d'Atmosphere: %s\n", atmo_logo_dir);
	debug_log_write("Chemin du logo d'Atmosphere beta: %s\n", atmo_logo_dir_beta);
	debug_log_write("Chemin de la config sans logo de Hekate: %s\n", hekate_nologo_file_path);
	debug_log_write("Chemin de la config sans logo de Hekate beta: %s\n", hekate_nologo_file_path_beta);
	debug_log_write("Vérifications SHA256 durant l'installation du pack: %i\n", pack_files_in_zip_sha256_verify_before_copy_param);
	debug_log_write("Vérifications SHA256 durant l'installation du pack beta: %i\n", pack_files_in_zip_sha256_verify_before_copy_param_beta);
	debug_log_write("Méthode de fermeture de l'application: %i\n", exit_mode_param);
	debug_log_write("Méthode de fermeture de l'application beta: %i\n", exit_mode_param_beta);
	debug_log_write("Temps du choix automatique du l'autoboot de Hekate: %i\n", install_pack_hekate_autoboot_choice_time);
	debug_log_write("Temps du choix automatique du l'autoboot de Hekate beta: %i\n", install_pack_hekate_autoboot_choice_time_beta);
	debug_log_write("Mode debug: %i\n", debug_enabled_param);
	debug_log_write("Mode debug beta: %i\n\n", debug_enabled_param_beta);
}

void debug_write_console_infos() {
	debug_log_write("Informations sur la console:\n");
	debug_log_write("Version du pack: %s\n", pack_version);
	debug_log_write("Dernière version du pack: %s\n", last_pack_version);
	debug_log_write("Version du firmware: %s\n", firmware_version);
	debug_log_write("Version d'Atmosphere: %s\n", atmosphere_version);
	if (!is_emummc()) {
		debug_log_write("Console en sysnand.\n");
	} else {
		debug_log_write("Console en emunand de type %s.\n", emummc_type);
		// debug_log_write("Secteur de démarrage de l'emunand %llu\n", emummc_paths.start_sector);
		if (emummc_paths.path[0] != '\0') {
			debug_log_write("Dossier associé à l'emunand: %s\n", emummc_paths.path);
		}
		debug_log_write("Dossier nintendo associé à l'emunand: %s\n", emummc_paths.nintendo);
		// debug_log_write("Console en emunand.\n");
	}
	debug_log_write("Etat de l'exploit Fusee Gelee: %s\n", fusee_gelee_patch);
	debug_log_write("Modèle de la console: %s\n", console_model);
	debug_log_write("Paramètre autoboot de Hekate: %i\n", hekate_autoboot);
	debug_log_write("Ligne du paramètre autoboot de Hekate dans le fichier de config: %i\n", hekate_autoboot_lineno);
			debug_log_write("Paramètre autoboot_list de Hekate: %i\n", hekate_autoboot_config);
	debug_log_write("Ligne du paramètre autoboot_list de Hekate dans le fichier de config: %i\n", hekate_autoboot_config_lineno);
	debug_log_write("\n");
}

bool verify_update(char* local_version, char* remote_version) {
	if (strcmp(local_version, remote_version) == 0 || strcmp(remote_version, language_vars["lng_unknown_1"].c_str()) == 0 || strcmp(remote_version, "") == 0) {
		return false;
	}
	if ((strcmp(local_version, language_vars["lng_unknown_1"].c_str()) == 0 || strcmp(local_version, "") == 0) && (strcmp(remote_version, language_vars["lng_unknown_1"].c_str()) != 0 || strcmp(remote_version, "") != 0)) {
		return true;
	}
	char local_test[strlen(local_version)+1];
	char remote_test[strlen(remote_version)+1];
	size_t i = 0;
	size_t j = 0;
	size_t k;
	size_t l;
	bool break_local_while;
	bool break_remote_while;
	int local_version_test;
	int remote_version_test;
	remake_test:
	memset(local_test, '\0', sizeof(local_test));
	memset(remote_test, '\0', sizeof(remote_test));
	k = 0;
	l = 0;
	break_local_while = false;
	break_remote_while = false;
	local_version_test = -1;
	remote_version_test = -2;
	while(i < strlen(local_version)) {
		if (local_version[i] == '0' || local_version[i] == '1' || local_version[i] == '2' || local_version[i] == '3' || local_version[i] == '4' || local_version[i] == '5' || local_version[i] == '6' || local_version[i] == '7' || local_version[i] == '8' || local_version[i] == '9') {
			local_test[k] = local_version[i];
			k++;
		}
		if (local_version[i] == '.') {
			break_local_while = true;
		}
		i++;
		if (break_local_while) {
			break;
		}
	}
	while(j < strlen(remote_version)) {
		if (remote_version[j] == '0' || remote_version[j] == '1' || remote_version[j] == '2' || remote_version[j] == '3' || remote_version[j] == '4' || remote_version[j] == '5' || remote_version[j] == '6' || remote_version[j] == '7' || remote_version[j] == '8' || remote_version[j] == '9') {
			remote_test[l] = remote_version[j];
			l++;
		}
		if (remote_version[j] == '.') {
			break_remote_while = true;
		}
		j++;
		if (break_remote_while) {
			break;
		}
	}
	local_version_test = atoi(local_test);
	remote_version_test = atoi(remote_test);
	if (remote_version_test > local_version_test) {
		return true;
	} else if (remote_version_test < local_version_test) {
		return false;
	} else {
		if (i == strlen(local_version) && j == strlen(remote_version)) {
			return false;
		} else if (i == strlen(local_version) && j != strlen(remote_version)) {
			return true;
		} else if (i != strlen(local_version) && j == strlen(remote_version)) {
			return false;
		}
		goto remake_test;
	}
}

bool auto_update_app(bool update_app) {
	if (verify_update((char* )APP_VERSION, last_app_version) && !update_app) {
		debug_log_write("Nouvelle version %s de l'app trouvée, la version actuelle de l'app est %s.\n\n", last_app_version, APP_VERSION);
		update_app = ask_question((char*) language_vars["lng_ask_update_app"].c_str());
	}
	if (update_app) {
		debug_log_write("Mise à jour de l'application.\n");
		select_console(&logs_console);
		mkdir(APP_PATH, 0777);
		if (get_sd_size_left() <= 10000000) {
			debug_log_write("Pas assez d'espace sur la SD.\n\n");
			printDisplay("\033[0;31m");
			printDisplay(language_vars["lng_error_not_enough_space_on_sd"].c_str());
					speak_operation_message(language_vars["lng_error_not_enough_space_on_sd"]);
			printDisplay("\033[0;37m\n");
		} else {
			get_last_sha256_app();
			bool dl_app_res;
			bool install_app = true;
			if (!beta_mode) {
				dl_app_res = downloadFile(APP_URL, TEMP_FILE, OFF, true);
			} else {
				dl_app_res = downloadFile(APP_URL_beta, TEMP_FILE, OFF, true);
			}
			if (dl_app_res) {
				if (strcmp(app_sha256, "") != 0) {

					char dl_app_sha256[65] = "";
					calculate_downloaded_file_sha256(TEMP_FILE, dl_app_sha256, false);
					debug_log_write("SHA256 de l'app à télécharger: ");
					debug_log_write("%s", app_sha256);
					debug_log_write("\n");
					debug_log_write("SHA256 de l'app téléchargée: ");
					debug_log_write("%s", dl_app_sha256);
					debug_log_write("\n\n");
					if (strcmp_ignore_case(app_sha256, dl_app_sha256) != true) {
						debug_log_write("Erreur de téléchargement de l'application, installation annulée.\n\n");
						printDisplay("\033[0;31m");
						printDisplay(language_vars["lng_install_app_download_app_error"].c_str());
					speak_operation_message(language_vars["lng_install_app_download_app_error"]);
						printDisplay("\033[0;37m\n");
						install_app = ask_question((char*) language_vars["lng_ask_force_error_with_sha256"].c_str());
						if (!install_app) {
							remove(TEMP_FILE);
							select_console(&menu_console);
							return false;
						}
					}
				}
				if (install_app && !custom_cp((char*) "romfs:/nro/aiosu-forwarder.nro", (char*) "/switch/AIO_LS_pack_Updater/aiosu-forwarder.nro")) {
					debug_log_write("Erreur de copie de Aiosu-forwarder.\n\n");
					printDisplay("\033[0;31m");;
					printDisplay(language_vars["lng_error_copy_file"].c_str());
					speak_operation_message(language_vars["lng_error_copy_file"]);
					printDisplay("\033[0;37m");;
					remove(TEMP_FILE);
					select_console(&menu_console);
					return false;
				} else {
					debug_log_write("Mise à jour de l'application OK.\n\n");
					printDisplay("\033[0;32m\n");
					printDisplay(language_vars["lng_success_reboot_in_five_seconds"].c_str());
					printDisplay("\033[0;37m\n");
					ScreenReader::SpeakContext(language_vars["lng_screenreader_context_operation"],
						language_vars["lng_success_reboot_in_five_seconds"], "", -1, -1, true);
					sleep(5);
					appExit();
					envSetNextLoad("/switch/AIO_LS_pack_Updater/aiosu-forwarder.nro", "\"/switch/AIO_LS_pack_Updater/aiosu-forwarder.nro\"");
					return true;
				}
			} else {
				debug_log_write("Erreur de téléchargement de l'application.\n\n");
				printDisplay("\033[0;31m");
				printDisplay(language_vars["lng_install_app_download_app_error"].c_str());
					speak_operation_message(language_vars["lng_install_app_download_app_error"]);
				printDisplay("\033[0;37m\n");
				remove(TEMP_FILE);
			}
		}
		select_console(&menu_console);
	}
	return false;
}

void hekate_config_menu_refreshScreen(int hekate_config_choice_cursor, const IniData* iniData) {
	select_console(&menu_console);
	consoleClear();
	if (!beta_mode) {
		printf("\x1B[36m");
		printf(language_vars["lng_title"].c_str(), APP_TITLE, APP_VERSION, APP_AUTHOR);
	} else {
		printf("\x1B[31m");
		printf(language_vars["lng_title_beta"].c_str(), APP_TITLE, APP_VERSION, APP_AUTHOR);
	}
	if (debug_enabled) {
		printf(" - Debug");
	}
	printf("\x1B[37m\n\n");
	printf(language_vars["lng_hekate_config_choice_menu_title"].c_str());
	printf("\n\n");
	int limit_display_config = 15;
	int  min_display_config  = 0;
	int  max_display_config  = 0;
	if (hekate_config_choice_cursor  - limit_display_config > 0) {
		min_display_config = hekate_config_choice_cursor  - limit_display_config;
	}
	if (min_display_config + limit_display_config >= (int)iniData->numSections) {
		max_display_config = (int)iniData->numSections;
	} else {
		max_display_config = min_display_config + limit_display_config;
	}
	if (iniData->numSections <= 0) {
		printf(language_vars["lng_hekate_config_choice_no_configs_found"].c_str());
			ScreenReader::SpeakContext(language_vars["lng_screenreader_context_hekate_config"],
				language_vars["lng_hekate_config_choice_no_configs_found"], "", -1, -1, true);
	}
	for (int i = min_display_config; i < max_display_config; i++) {
		Section* section = &(iniData->sections[i]);
		if (hekate_config_choice_cursor == i) {
			printf("\x1B[31m%s\x1B[37m\n", section->section);
			ScreenReader::SpeakContext("", (std::string)section->section,
				language_vars["lng_screenreader_nav_menus_help"], hekate_config_choice_cursor + 1,
				(int)iniData->numSections);
		} else {
			printf("%s\n", section->section);
		}
	}
	printf("\n\n");
	printf(language_vars["lng_press_b_to_go_back"].c_str());
	printf("n\n");
	consoleUpdate(&menu_console);
}

int* hekate_config_choice_menu(bool enable_calculate_time) {
	IniData iniData = {NULL, 0};
	// fullscreen_menu();
	static int hekate_selected_config_index[2];
	hekate_selected_config_index[0] = 0;
	hekate_selected_config_index[1] = 0;
	parseIniFile("/bootloader/hekate_ipl.ini", &iniData, true);
	for (size_t i = 0; i < iniData.numSections; i++) {
		Section* section = &(iniData.sections[i]);
		if (strcmp(section->section, "config") == 0) {
			removeSection(&iniData, i);
		}
	}
	int number_of__main_configs = iniData.numSections;
	//Process any file-based boot entries from ini folder
	DIR *dr = opendir("/bootloader/ini");
	struct dirent *de;
	std::vector<std::string> iniFiles;
while ((de = readdir(dr)) != nullptr)
		iniFiles.push_back(de->d_name);
	closedir(dr);
	std::sort(iniFiles.begin(), iniFiles.end());
	if (!iniFiles.empty()) {
		// get boot entries from ini folder files
		for (auto const &iniFile : iniFiles) {
			char file[FS_MAX_PATH];
			snprintf(file, sizeof(file), "/bootloader/ini/%s", iniFile.c_str());
			parseIniFile(file, &iniData,  false);
		}
	}
	
	for (size_t i = 0; i < iniData.numSections; i++) {
		Section* section = &(iniData.sections[i]);
		if (strcmp(section->section, "config") == 0) {
			removeSection(&iniData, i);
		}
		if (section->numKeyValues == 0) {
			removeSection(&iniData, i);
		}
	}
	ScreenReader::SpeakContext(language_vars["lng_screenreader_context_hekate_config"],
		language_vars["lng_hekate_config_choice_menu_title"], "", -1, -1, true);
	hekate_config_menu_refreshScreen(hekate_selected_config_index[0], &iniData);
	bool time_calculate = false;
	int install_pack_hekate_autoboot_choice_time_local = 0;
	if (!beta_mode) {
		if (install_pack_hekate_autoboot_choice_time > 0 && enable_calculate_time) {
			time_calculate = true;
			install_pack_hekate_autoboot_choice_time_local = install_pack_hekate_autoboot_choice_time;
		}
	} else {
		if (install_pack_hekate_autoboot_choice_time_beta > 0 && enable_calculate_time) {
			time_calculate = true;
			install_pack_hekate_autoboot_choice_time_local = install_pack_hekate_autoboot_choice_time_beta;
		}
	}
	time_t start_time = time( NULL );
	time_t end_time = time( NULL );
	int passed_time = 0;
	while(1) {
		padUpdate(&pad);
		u64 kDown = padGetButtonsDown(&pad);
		ScreenReader::HandleInput(&pad, kDown);
		if (ScreenReader::IsVirtualReviewActive()) continue;

		if (iniData.numSections > 0) {
			// move cursor down...
			if (kDown & HidNpadButton_StickLDown || kDown & HidNpadButton_StickRDown || kDown & HidNpadButton_Down) // Could be replaced by HidNpadButton_AnyDown
			{
				time_calculate = false;
				if (hekate_selected_config_index[0] == (int)iniData.numSections - 1) hekate_selected_config_index[0] = 0;
				else hekate_selected_config_index[0]++;
				hekate_config_menu_refreshScreen(hekate_selected_config_index[0], &iniData);
			}

			// move cursor up...
			else if (kDown & HidNpadButton_StickLUp || kDown & HidNpadButton_StickRUp || kDown & HidNpadButton_Up) // Could be replaced by HidNpadButton_AnyUp
			{
				time_calculate = false;
				if (hekate_selected_config_index[0] == 0) hekate_selected_config_index[0] = (int)iniData.numSections - 1;
				else hekate_selected_config_index[0]--;
				hekate_config_menu_refreshScreen(hekate_selected_config_index[0], &iniData);
			}

			else if (kDown & HidNpadButton_A || (time_calculate && passed_time > install_pack_hekate_autoboot_choice_time_local)) {
				if (kDown & HidNpadButton_A)
					ScreenReader::Interrupt();
				time_calculate = false;
				if (iniData.sections[hekate_selected_config_index[0]].is_main_config) {
					hekate_selected_config_index[0]++;
					hekate_selected_config_index[1] = 0;
				} else {
					hekate_selected_config_index[0] = hekate_selected_config_index[0] + 1 - number_of__main_configs;
					hekate_selected_config_index[1] = 1;
				}
				break;;
			}

			else if (kDown & HidNpadButton_B) {
				ScreenReader::Interrupt();
				time_calculate = false;
				hekate_selected_config_index[0] = -1;
				hekate_selected_config_index[1] = -1;
				break;
			}
		}  else {
			if (kDown & HidNpadButton_B || (time_calculate && passed_time > install_pack_hekate_autoboot_choice_time_local)) {
				if (kDown & HidNpadButton_B)
					ScreenReader::Interrupt();
				time_calculate = false;
				hekate_selected_config_index[0] = -2;
				hekate_selected_config_index[1] = -2;
				break;
			}
		}
		if (time_calculate) {
			end_time = time( NULL );
			passed_time = (int) difftime(end_time, start_time);
			printf("Dans %i secondes le choix par defaut sera choisi. ", passed_time);
			printf("\r");
			consoleUpdate(&menu_console);
		}
	}

	freeIniData(&iniData);
	consoleClear();
	consoleUpdate(&menu_console);
	// set_consoles_default_size();
	return hekate_selected_config_index;
}

void update_hekate_autoboot_param(bool enable, int bootentry[2]) {
	select_console(&logs_console);
	if (hekate_autoboot_lineno == -1  ||  hekate_autoboot_config_lineno == -1) {
		debug_log_write("Paramètre autoboot de Hekate inexistant.\n\n");
		printDisplay(language_vars["lng_no_hekate_autoboot_config_set_error"].c_str());
		ScreenReader::SpeakContextAfterCurrent(language_vars["lng_screenreader_context_operation"],
			language_vars["lng_no_hekate_autoboot_config_set_error"], "");
		return;
	}
	char autoboot_param[21] = "autoboot=";
	char autoboot_index_str[11];
	char autoboot_config_param[26] = "autoboot_list=";
	int* autoboot_config_index;
	char autoboot_config_index_str[11];
	if (enable) {
		if (bootentry[0] <= 0) {
			autoboot_config_index = hekate_config_choice_menu(false);
			select_console(&logs_console);
		} else {
			autoboot_config_index  = bootentry;
		}
		if (autoboot_config_index[0] < 0) {
			debug_log_write("Configuration de l'autoboot de Hekate interrompu par l'utilisateur.\n\n");
			printDisplay(language_vars["lng_hekate_autoboot_config_canceled"].c_str());
			ScreenReader::SpeakContextAfterCurrent(language_vars["lng_screenreader_context_operation"],
				language_vars["lng_hekate_autoboot_config_canceled"], "");
			return;
		} else {
			sprintf(autoboot_index_str, "%d", autoboot_config_index[0]);
			strcat(strcat(autoboot_param, autoboot_index_str), "\n");
			sprintf(autoboot_config_index_str, "%d", autoboot_config_index[1]);
			strcat(strcat(autoboot_config_param, autoboot_config_index_str), "\n");
		}
	}
	/*
	if (hekate_autoboot == 0 && enable) {
		debug_log_write("Paramètre autoboot de Hekate déjà configuré.\n\n");
		printDisplay(language_vars["lng_hekate_param_already_set"].c_str());
		return;
	}
	*/
	if (hekate_autoboot != 0 && !enable) {
		debug_log_write("Paramètre autoboot de Hekate déjà configuré.\n\n");
		printDisplay(language_vars["lng_hekate_param_already_set"].c_str());
		ScreenReader::SpeakContextAfterCurrent(language_vars["lng_screenreader_context_operation"],
			language_vars["lng_hekate_param_already_set"], "");
		return;
	}
	FILE* hekate_in=fopen("/bootloader/hekate_ipl.ini", "r");
	if (hekate_in == NULL) {
		debug_log_write("Erreur de lecture du fichier de config de Hekate.\n\n");
		printDisplay(language_vars["lng_hekate_error_config_file_read"].c_str());
		ScreenReader::SpeakContextAfterCurrent(language_vars["lng_screenreader_context_operation"],
			language_vars["lng_hekate_error_config_file_read"], "");
		return;
	}
	FILE* hekate_out=fopen("/switch/AIO_LS_pack_Updater/hekate_ipl_temp.ini", "w");
	if (hekate_out == NULL) {
		debug_log_write("Erreur d'écriture du fichier temporaire de la config de Hekate.\n\n");
		printDisplay(language_vars["lng_hekate_error_temp_file_write"].c_str());
		ScreenReader::SpeakContextAfterCurrent(language_vars["lng_screenreader_context_operation"],
			language_vars["lng_hekate_error_temp_file_write"], "");
		return;
	}
	char buffer[1000];
	int i=1;
	while (fgets( buffer, 1000, hekate_in ) != NULL) {
		if (buffer[strlen(buffer)-1] != '\n') {
			fputs(buffer, hekate_out);
			continue;
		}
		if (i == hekate_autoboot_lineno) {
			if (enable) {
				fputs(autoboot_param, hekate_out);
			} else {
				fputs("autoboot=0\n", hekate_out);
			}
		} else if (i == hekate_autoboot_config_lineno) {
			if (enable) {
				fputs(autoboot_config_param, hekate_out);
			} else {
				fputs(buffer, hekate_out);
			}
		} else {
			fputs(buffer, hekate_out);
		}
		i++;
	}
	fclose(hekate_in);
	fclose(hekate_out);
	if (!custom_cp((char*) "/switch/AIO_LS_pack_Updater/hekate_ipl_temp.ini", (char*) "/bootloader/hekate_ipl.ini")) {
		debug_log_write("Erreur de copie de la nouvelle config de Hekate.\n\n");
		printDisplay(language_vars["lng_hekate_replace_config_error"].c_str());
		ScreenReader::SpeakContextAfterCurrent(language_vars["lng_screenreader_context_operation"],
			language_vars["lng_hekate_replace_config_error"], "");
		return;
	} else {
		remove("/switch/AIO_LS_pack_Updater/hekate_ipl_temp.ini");
	}
	if (enable) {
		debug_log_write("Paramètre autoboot de Hekate activé.\n\n");
		printDisplay(language_vars["lng_hekate_autoboot_enabled_success"].c_str());
		ScreenReader::SpeakContextAfterCurrent(language_vars["lng_screenreader_context_operation"],
			language_vars["lng_hekate_autoboot_enabled_success"], "");
	} else {
		debug_log_write("Paramètre autoboot de Hekate désactivé.\n\n");
		printDisplay(language_vars["lng_hekate_autoboot_disabled_success"].c_str());
		ScreenReader::SpeakContextAfterCurrent(language_vars["lng_screenreader_context_operation"],
			language_vars["lng_hekate_autoboot_disabled_success"], "");
	}
	get_hekate_autoboot_status();
}

void update_app_autoconfig_params() {
	printDisplay(language_vars["lng_configuring_app_autoconfig"].c_str());
	printDisplay("\n");
	bool full_app_control = false;
	bool beta_launch = false;
	bool update_firmware = false;
	bool clean_theme = false;
	bool agressive_clean = false;
	bool clean_modules = false;
	bool keep_files=false;
	bool hekate_autoboot_enable = false;
	bool clean_logos = false;
	bool install_hbmenu_choice = false;
	bool install_app_fwd_choice = false;
	full_app_control = ask_question((char*) language_vars["lng_ask_autoconfig_full_control"].c_str());
	beta_launch = ask_question((char*) language_vars["lng_ask_autoconfig_beta_launch"].c_str());
	update_firmware = ask_question((char*) language_vars["lng_ask_update_firmware"].c_str());
	if (update_firmware) {
		clean_theme = true;
	} else {
		clean_theme = ask_question((char*) language_vars["lng_ask_clean_theme"].c_str());
	}
	agressive_clean = ask_question((char*) language_vars["lng_ask_agressive_clean"].c_str());
	clean_modules = ask_question((char*) language_vars["lng_ask_clean_modules"].c_str());
	keep_files = ask_question((char*) language_vars["lng_ask_keep_files"].c_str());
	hekate_autoboot_enable = ask_question((char*) language_vars["lng_ask_hekate_autoboot"].c_str());;
	clean_logos = ask_question((char*) language_vars["lng_ask_clean_logos"].c_str());
	install_hbmenu_choice = ask_question((char*) language_vars["lng_ask_hbmenu_install"].c_str());
	install_app_fwd_choice = ask_question((char*) language_vars["lng_ask_app_fwd_install"].c_str());
	printDisplay(language_vars["lng_autoconfig_recap_begin"].c_str());
	printDisplay("\n\n");
	if (full_app_control) {
		printDisplay(language_vars["lng_autoconfig_recap_full_app_control"].c_str());
	} else {
		printDisplay(language_vars["lng_autoconfig_recap_not_full_app_control"].c_str());
	}
	printDisplay("\n");
	if (beta_launch) {
		printDisplay(language_vars["lng_autoconfig_recap_beta_launch"].c_str());
	} else {
		printDisplay(language_vars["lng_autoconfig_recap_not_not_beta_launch"].c_str());
	}
	printDisplay("\n");
	if (update_firmware) {
		printDisplay(language_vars["lng_install_pack_recap_firmware_install"].c_str());
		printDisplay("\n");
	} else {
		printDisplay(language_vars["lng_install_pack_recap_not_install_firmware"].c_str());
		printDisplay("\n");
		if (clean_theme) {
			printDisplay(language_vars["lng_install_pack_recap_clean_theme"].c_str());
			printDisplay("\n");
		} else {
			printDisplay(language_vars["lng_install_pack_recap_not_clean_theme"].c_str());
			printDisplay("\n");
		}
	}
	if (agressive_clean) {
		printDisplay(language_vars["lng_install_pack_recap_agressive_clean"].c_str());
	} else {
		printDisplay(language_vars["lng_install_pack_recap_not_agressive_clean"].c_str());
	}
	printDisplay("\n");
	if (clean_modules) {
		printDisplay(language_vars["lng_install_pack_recap_clean_modules"].c_str());
	} else {
		printDisplay(language_vars["lng_install_pack_recap_not_clean_modules"].c_str());
	}
	printDisplay("\n");
	if (keep_files) {
		printDisplay(language_vars["lng_install_pack_recap_keep_files"].c_str());
	} else {
		printDisplay(language_vars["lng_install_pack_recap_not_keep_files"].c_str());
	}
	printDisplay("\n");
	if (hekate_autoboot_enable) {
		printDisplay(language_vars["lng_install_pack_recap_enable_hekate_autoboot"].c_str());
	} else  {
		printDisplay(language_vars["lng_install_pack_recap_not_enable_hekate_autoboot"].c_str());
	}
	printDisplay("\n");
	if (clean_logos) {
		printDisplay(language_vars["lng_install_pack_recap_clean_logos"].c_str());
	} else {
		printDisplay(language_vars["lng_install_pack_recap_not_clean_logos"].c_str());
	}
	printDisplay("\n");
	if (install_hbmenu_choice) {
		printDisplay(language_vars["lng_install_pack_recap_install_hbmenu"].c_str());
	} else {
		printDisplay(language_vars["lng_install_pack_recap_not_install_hbmenu"].c_str());
	}
	if (install_app_fwd_choice) {
		printDisplay(language_vars["lng_install_pack_recap_install_app_fwd"].c_str());
	} else {
		printDisplay(language_vars["lng_install_pack_recap_not_install_app_fwd"].c_str());
	}
	printDisplay("\n");
	std::string autoconfigRecapSpeech;
	append_speech_line(autoconfigRecapSpeech, language_vars["lng_autoconfig_recap_begin"]);
	append_speech_line(autoconfigRecapSpeech, language_vars[full_app_control ? "lng_autoconfig_recap_full_app_control" : "lng_autoconfig_recap_not_full_app_control"]);
	append_speech_line(autoconfigRecapSpeech, language_vars[beta_launch ? "lng_autoconfig_recap_beta_launch" : "lng_autoconfig_recap_not_not_beta_launch"]);
	if (update_firmware) {
		append_speech_line(autoconfigRecapSpeech, language_vars["lng_install_pack_recap_firmware_install"]);
	} else {
		append_speech_line(autoconfigRecapSpeech, language_vars["lng_install_pack_recap_not_install_firmware"]);
		append_speech_line(autoconfigRecapSpeech, language_vars[clean_theme ? "lng_install_pack_recap_clean_theme" : "lng_install_pack_recap_not_clean_theme"]);
	}
	append_speech_line(autoconfigRecapSpeech, language_vars[agressive_clean ? "lng_install_pack_recap_agressive_clean" : "lng_install_pack_recap_not_agressive_clean"]);
	append_speech_line(autoconfigRecapSpeech, language_vars[clean_modules ? "lng_install_pack_recap_clean_modules" : "lng_install_pack_recap_not_clean_modules"]);
	append_speech_line(autoconfigRecapSpeech, language_vars[keep_files ? "lng_install_pack_recap_keep_files" : "lng_install_pack_recap_not_keep_files"]);
	append_speech_line(autoconfigRecapSpeech, language_vars[hekate_autoboot_enable ? "lng_install_pack_recap_enable_hekate_autoboot" : "lng_install_pack_recap_not_enable_hekate_autoboot"]);
	append_speech_line(autoconfigRecapSpeech, language_vars[clean_logos ? "lng_install_pack_recap_clean_logos" : "lng_install_pack_recap_not_clean_logos"]);
	append_speech_line(autoconfigRecapSpeech, language_vars[install_hbmenu_choice ? "lng_install_pack_recap_install_hbmenu" : "lng_install_pack_recap_not_install_hbmenu"]);
	append_speech_line(autoconfigRecapSpeech, language_vars[install_app_fwd_choice ? "lng_install_pack_recap_install_app_fwd" : "lng_install_pack_recap_not_install_app_fwd"]);
	set_next_question_speech_context(autoconfigRecapSpeech);
	bool validate_choice = ask_question((char*) language_vars["lng_ask_validate_choices"].c_str());
	if (validate_choice) {
		FILE* config = fopen("/switch/AIO_LS_pack_Updater/autoconfig.ini", "w");
		if (config == NULL) {
			printDisplay(language_vars["lng_autoconfig_set_error"].c_str());
			return;
		}
		fputs("[autoconfig]\n", config);
		if (full_app_control) {
			fputs("use_all_app_functions = 1\n", config);
		} else {
			fputs("use_all_app_functions = 0\n", config);
		}
		if (beta_launch) {
			fputs("pack_beta_enable = 1\n", config);
		} else {
			fputs("pack_beta_enable = 0\n", config);
		}
		if (update_firmware) {
			fputs("install_firmware = 1\n", config);
		} else {
			fputs("install_firmware = 0\n", config);
		}
		if (clean_theme) {
			fputs("delete_theme = 1\n", config);
		} else {
			fputs("delete_theme = 0\n", config);
		}
		if (agressive_clean) {
			fputs("agressive_clean = 1\n", config);
		} else {
			fputs("agressive_clean = 0\n", config);
		}
		if (clean_modules) {
			fputs("module_clean = 1\n", config);
		} else {
			fputs("module_clean = 0\n", config);
		}
		if (keep_files) {
			fputs("delete_some_files_protection = 1\n", config);
		} else {
			fputs("delete_some_files_protection = 0\n", config);
		}
		if (hekate_autoboot_enable) {
			fputs("hekate_autoboot_enable = 1\n", config);
		} else {
			fputs("hekate_autoboot_enable = 0\n", config);
		}
		if (clean_logos) {
			fputs("delete_logos = 1\n", config);
		} else {
			fputs("delete_logos = 0\n", config);
		}
		if (install_hbmenu_choice) {
			fputs("hbmenu_install = 1\n", config);
		} else {
			fputs("hbmenu_install = 0\n", config);
		}
		if (install_app_fwd_choice) {
			fputs("app_fwd_install = 1\n", config);
		} else {
			fputs("app_fwd_install = 0\n", config);
		}
		fclose(config);
		printDisplay(language_vars["lng_autoconfig_set_success"].c_str());
	}
}

int main(int argc, char **argv) {
	Result rc;
	// init stuff
	appInit();
	bool debug_already_started = false;
	if (argc == 1) {
		debug_log_start();
		debug_already_started = true;
	}
	configs_init();
	if (argc == 1 && !debug_already_started) {
		debug_log_start();
		debug_already_started = true;
	}
#if MEMORY_DIAGNOSTICS
	MemoryDiagnosticsLogMemory("entrée main après appInit et ouverture du journal");
#endif
	if (strcmp(argv[0], (char*)"/switch/AIO_LS_pack_Updater/AIO_LS_pack_Updater.nro") != 0 && strcmp(argv[0], (char*)"sdmc:/switch/AIO_LS_pack_Updater/AIO_LS_pack_Updater.nro") != 0) {
		if (!custom_cp((char*)"romfs:/nro/aiosu-forwarder.nro", (char*)"/switch/AIO_LS_pack_Updater/aiosu-forwarder.nro")) {
			debug_log_write("Erreur de copie du forwarder.\n\n");
			appExit();
			return 0;
		}
		debug_log_write("Reconfiguration de l'application OK.\n\n");
		char cmd[2048];
		snprintf(cmd, sizeof(cmd), "\"%s\" \"%s\"", (char*)"/switch/AIO_LS_pack_Updater/aiosu-forwarder.nro", argv[0]);
		appExit();
		envSetNextLoad((char*)"/switch/AIO_LS_pack_Updater/aiosu-forwarder.nro", cmd);
		return 0;
	}
	language_vars = set_translation_strings();
	menu_init();
	padInitializeDefault(&pad);
	ScreenReader::RegisterConsole(&menu_console, language_vars["lng_screenreader_console_menu"]);
	ScreenReader::RegisterConsole(&logs_console, language_vars["lng_screenreader_console_logs"]);
	debug_log_write("Initialisation de la revue d'écran.\n");

	if (ScreenReader::Initialize()) {
		debug_log_write("Initialisation de la revue d'écran réussie.\n");
		ScreenReader::SetCustomLanguageSelectionEnabled(is_custom_translation_loaded());
		ScreenReader::SetLanguage(get_translation_language());
		const bool screenReaderEnabled = ScreenReader::IsEnabled();
		ScreenReader::Enable(screenReaderEnabled);
#if MEMORY_DIAGNOSTICS
		MemoryDiagnosticsLogMemory("après initialisation et activation initiale du lecteur d'écran");
#endif
	} else {
		debug_log_write("La revue d'écran n'a pas pu être initialisée.\n");
	}

	strcpy(pack_version, language_vars["lng_unknown_1"].c_str());
	strcpy(last_pack_version, language_vars["lng_unknown_1"].c_str());
	strcpy(last_app_version, language_vars["lng_unknown_1"].c_str());
	strcpy(firmware_version, language_vars["lng_unknown_1"].c_str());
	strcpy(atmosphere_version, language_vars["lng_unknown_1"].c_str());
	strcpy(emummc_value, language_vars["lng_unknown_1"].c_str());
	strcpy(emummc_type, language_vars["lng_unknown_0"].c_str());
	strcpy(fusee_gelee_patch, language_vars["lng_unknown_0"].c_str());
	strcpy(console_model, language_vars["lng_unknown_0"].c_str());

	// change directory to root (defaults to /switch/)
	chdir(ROOT);

	// set the cursor position to 0
	short cursor = 0;

	debug_log_write("Version du homebrew: %s\n", APP_VERSION);
	if (isApplet()) {
		debug_log_write("Homebrew en mode applet.\n");
		// Display background of the menu console in blue
		// printf("\x1B[44m");
	} else {
		debug_log_write("Homebrew hors mode applet.\n\n");
	}
	debug_write_config_infos();

	u64 kDown = 0;
	u64 kHeld = 0;

	//  verify  autoconfig
	get_autoconfig();
	if (autoconfig_enabled) {
		if (autoconfig_config.c1.use_all_app_functions != 1) {
			logs_console_clear();
			select_console(&logs_console);
			time_t start_time;
			time_t cur_time;
			double dif = 0;
			double wait_time = 3;
			printDisplay(language_vars["lng_ask_disable_autoconfig"].c_str(), wait_time);
			time(&start_time);
			while(dif <= wait_time) {
				padUpdate(&pad);
				kDown = padGetButtonsDown(&pad);
			ScreenReader::HandleInput(&pad, kDown);
			if (ScreenReader::IsVirtualReviewActive()) continue;
				if (kDown & HidNpadButton_A) {
					ScreenReader::Interrupt();
					debug_log_write("Désactivation de l'auto-configuration du homebrew.\n");
					remove("/switch/AIO_LS_pack_Updater/autoconfig.ini");
					get_autoconfig();
					printDisplay(language_vars["lng_autoconfig_disabled"].c_str());
					printDisplay("\n");
					pause_homebrew();
					logs_console_clear();
					kDown = 0;
					select_console(&menu_console);
					break;
				}
				time(&cur_time);
				dif = difftime(cur_time, start_time);
			}
			select_console(&menu_console);
			kDown = 0;
		}
	}
	if (autoconfig_enabled) {
		if (autoconfig_config.c1.use_all_app_functions != 1) {
			debug_log_write("Homebrew en mode Autoconfig uniquement.\n");
			cursor = UP_CFW;
			kDown = HidNpadButton_A;
			__nx_applet_exit_mode = 1;
		} else {
			debug_log_write("Homebrew en mode Autoconfig avec accès aux autres fonctions du homebrew.\n");
		}
		if (autoconfig_config.c1.pack_beta_enable == 1) {
			switch_app_mode();
		}
	} else {
		debug_log_write("Autoconfig du homebrew désactivée.\n");
	}

	get_version_pack();
	get_last_version_pack();
	get_last_version_app();
	get_fw_version();
	get_ams_version();
	get_fusee_gelee_exploit();
	get_device_id();
	get_serial_number();
	// set_emummc_values();
	get_hekate_autoboot_status();
		debug_write_console_infos();
	remove(TEMP_FILE);

	// set auto-update of the console off if it's not already done (FW 2.0.0+)
	if (firmware_version[0] == '1' && firmware_version[1] == '.') {
		debug_log_write("Firmware inférieur au firmware 2.0.0 détecté, impossible de vérifier ou de désactiver la mise à jour automatique.\n\n");
	} else {
		setsysInitialize();
		bool res;
		setsysGetAutoUpdateEnableFlag(&res);
		if (!res) {
			debug_log_write("désactivation de la mise à jour automatique de la console déjà effectuée.\n\n");
		} else {
			setsysSetAutoUpdateEnableFlag(false);
			debug_log_write("désactivation de la mise à jour automatique de la console effectuée.\n\n");
		}
		setsysExit();
	}

	if (debug_enabled) {
		checkHostnames();
	}

	// main menu
	refreshScreen(cursor, false);

	if (auto_update_app(false)) {
		return 0;
	}

	bool pack_update_found = verify_update(pack_version, last_pack_version);
	bool pack_update_found_install = false;
	if (pack_update_found) {
		if (!autoconfig_enabled || autoconfig_config.c1.use_all_app_functions == 1) {
			logs_console_clear();
			select_console(&logs_console);
			printDisplay(language_vars["lng_pack_have_update"].c_str(), pack_version, last_pack_version);
			printDisplay("\n\n");
			if (!isApplet()) {
				if ((!beta_mode && strcmp(pack_changelog_url, "") != 0) || (beta_mode && strcmp(pack_changelog_url_beta, "") != 0)) {
					set_next_question_speech_context(build_pack_update_speech());
					pack_update_found_install=ask_question_with_changelog_choice((char*) language_vars["lng_ask_pack_have_update"].c_str());
				} else {
					set_next_question_speech_context(build_pack_update_speech());
					pack_update_found_install=ask_question((char*) language_vars["lng_ask_pack_have_update"].c_str());
				}
			} else {
				set_next_question_speech_context(build_pack_update_speech());
				pack_update_found_install=ask_question((char*) language_vars["lng_ask_pack_have_update"].c_str());
			}
			logs_console_clear();
			select_console(&menu_console);
			if (pack_update_found_install) {
				cursor = UP_CFW;
				kDown = HidNpadButton_A;
			}
		}
	}
	if (!pack_update_found_install)
		announce_main_menu_return(cursor, true);

	// Loop for the menu
	bool hekate_autoboot_enable_combot_disable = false;
	bool hekate_autoboot_disable_combot_disable = false;
	int hekate_autoboot_chosen[2];
	hekate_autoboot_chosen[0] = -1;
	hekate_autoboot_chosen[1] = -1;
	while(appletMainLoop()) {
		if ((!autoconfig_enabled || autoconfig_config.c1.use_all_app_functions == 1) && !pack_update_found_install) {
			padUpdate(&pad);
			kDown = padGetButtonsDown(&pad);
			ScreenReader::HandleInput(&pad, kDown);
			kHeld = padGetButtons(&pad);
			if (ScreenReader::IsVirtualReviewActive()) continue;

		}

		if (kHeld & HidNpadButton_L && kHeld & HidNpadButton_R) {
			debug_log_write("Appel du redémarrage de la console.");
			simple_reboot();
		}
		if (kHeld & HidNpadButton_ZL && kHeld & HidNpadButton_ZR) {
			debug_log_write("Appel du redémarrage avec payload de nettoyage de la console.");
			aply_reboot();
		}
		if (kHeld & HidNpadButton_R && kHeld & HidNpadButton_ZR && !hekate_autoboot_enable_combot_disable) {
			debug_log_write("Activation de l'auto-boot de Hekate.\n");
			logs_console_clear();
			select_console(&logs_console);
			printDisplay(language_vars["lng_install_pack_configuring_hekate_autoboot"].c_str());
			printDisplay("\n");
			update_hekate_autoboot_param(true, hekate_autoboot_chosen);
			refreshScreen(cursor, false);
			announce_main_menu_return(cursor);
			//  hekate_autoboot_enable_combot_disable = true;
			hekate_autoboot_disable_combot_disable = false;
		}
		if (kHeld & HidNpadButton_L && kHeld & HidNpadButton_ZL && !hekate_autoboot_disable_combot_disable) {
			debug_log_write("Désactivation de l'auto-boot de Hekate.\n");
			logs_console_clear();
			select_console(&logs_console);
			printDisplay(language_vars["lng_install_pack_configuring_hekate_autoboot"].c_str());
			printDisplay("\n");
			update_hekate_autoboot_param(false, hekate_autoboot_chosen);
			select_console(&menu_console);
			announce_main_menu_return(cursor);
			hekate_autoboot_enable_combot_disable = false;
			hekate_autoboot_disable_combot_disable = true;
		}
		if (kHeld & HidNpadButton_R && kHeld & HidNpadButton_ZL) {
			debug_log_write("Activation de l'auto-configuration du homebrew.\n");
			logs_console_clear();
			select_console(&logs_console);
			update_app_autoconfig_params();
			get_autoconfig();
				if (autoconfig_enabled) {
					sleep(5);
					if (!beta_mode) {
						if (exit_mode_param != 0) {
							__nx_applet_exit_mode = 1;
						}
					} else {
						if (exit_mode_param_beta != 0) {
							__nx_applet_exit_mode = 1;
						}
					}
					appExit();
					return 0;
				}
			select_console(&menu_console);
			announce_main_menu_return(cursor);
			hekate_autoboot_enable_combot_disable = false;
			hekate_autoboot_disable_combot_disable = false;
		}
		if (autoconfig_enabled) {
			if (kHeld & HidNpadButton_L && kHeld & HidNpadButton_ZR) {
				debug_log_write("Désactivation de l'auto-configuration du homebrew.\n");
				logs_console_clear();
				select_console(&logs_console);
				remove("/switch/AIO_LS_pack_Updater/autoconfig.ini");
				get_autoconfig();
				printDisplay(language_vars["lng_autoconfig_disabled"].c_str());
				select_console(&menu_console);
				announce_main_menu_return(cursor);
				hekate_autoboot_enable_combot_disable = false;
				hekate_autoboot_disable_combot_disable = false;
			}
		}

		// move cursor down...
		if (kDown & HidNpadButton_StickLDown || kDown & HidNpadButton_StickRDown || kDown & HidNpadButton_Down) // Could be replaced by HidNpadButton_AnyDown
		{
			if (cursor == get_menu_max_cursor()) cursor = 0;
			else cursor++;
			logs_console_clear();
			refresh_main_menu_options(cursor);
			hekate_autoboot_enable_combot_disable = false;
			hekate_autoboot_disable_combot_disable = false;
		}

		// move cursor up...
		else if (kDown & HidNpadButton_StickLUp || kDown & HidNpadButton_StickRUp || kDown & HidNpadButton_Up) // Could be replaced by HidNpadButton_AnyUp
		{
			if (cursor == 0) cursor = get_menu_max_cursor();
			else cursor--;
			logs_console_clear();
			refresh_main_menu_options(cursor);
			hekate_autoboot_enable_combot_disable = false;
			hekate_autoboot_disable_combot_disable = false;
		}
		// Move by one visible viewport while keeping the menu as one continuous list.
		else if ((kDown & (HidNpadButton_Left | HidNpadButton_StickLLeft | HidNpadButton_StickRLeft)) ||
			(kDown & (HidNpadButton_Right | HidNpadButton_StickLRight | HidNpadButton_StickRRight))) {
			const bool pageLeft = (kDown & (HidNpadButton_Left | HidNpadButton_StickLLeft | HidNpadButton_StickRLeft)) != 0;
			const bool pageRight = (kDown & (HidNpadButton_Right | HidNpadButton_StickLRight | HidNpadButton_StickRRight)) != 0;
			if (pageLeft != pageRight) {
				const int target = get_main_menu_page_target(cursor, pageRight ? 1 : -1);
				if (target != cursor) {
					cursor = target;
					logs_console_clear();
					refresh_main_menu_options(cursor);
				}
			}
			hekate_autoboot_enable_combot_disable = false;
			hekate_autoboot_disable_combot_disable = false;
		}

#if CONSOLE_HISTORY_TESTS
		else if ((kDown & HidNpadButton_StickR) && (kHeld & HidNpadButton_ZL)) {
			ScreenReader::Interrupt();
			logs_console_history_test(true, 40, "effacement puis remplissage");
		}

		else if ((kDown & HidNpadButton_StickR) && (kHeld & HidNpadButton_ZR)) {
			ScreenReader::Interrupt();
			logs_console_history_test(false, 2, "ajout court");
		}

		else if ((kDown & HidNpadButton_StickR) && (kHeld & HidNpadButton_R)) {
			ScreenReader::Interrupt();
			logs_console_history_test(false, 40, "ajout long sans effacement");
		}

#endif

		else if (kDown & HidNpadButton_StickR) {
			ScreenReader::Interrupt();
			logs_console_clear();
			help_menu();
			refreshScreen(cursor, false);
			announce_main_menu_return(cursor, true);
			hekate_autoboot_enable_combot_disable = false;
			hekate_autoboot_disable_combot_disable = false;
		}

	else if (kDown & HidNpadButton_StickL) {
			ScreenReader::Interrupt();
			debug_log_write("Affichage du changelog.\n");
			logs_console_clear();
			select_console(&logs_console);
				if (!internet_is_connected()) {
					printf("\n\033[0;31m");
					printf(language_vars["lng_error_no_internet_connection_for_function"].c_str());
					speak_operation_message(language_vars["lng_error_no_internet_connection_for_function"]);
					printf("\033[0;37m\n");
					consoleUpdate(&logs_console);
					select_console(&menu_console);
					debug_log_write("Erreur: Aucune connexion à internet pour afficher le changelog.\n\n");
				} else {
				if (!isApplet()) {
					if (!beta_mode && strcmp(pack_changelog_url, "") != 0) {
						if (launch_sync_time()) {
							debug_log_write("Synchronisation NTP réussite.\n");
						} else {
							debug_log_write("Synchronisation NTP échouée.\n");
						}
						display_changelog(pack_changelog_url);
					} else if (beta_mode && strcmp(pack_changelog_url_beta, "") != 0) {
						if (launch_sync_time()) {
							debug_log_write("Synchronisation NTP réussite.\n");
						} else {
							debug_log_write("Synchronisation NTP échouée.\n");
						}
						display_changelog(pack_changelog_url_beta);
					} else {
					debug_log_write("Affichage du changelog impossible car aucune adresse indiquée dans la configuration du homebrew.\n");
					printDisplay(language_vars["lng_error_changelog_display_no_adress"].c_str());
					}
				} else {
				debug_log_write("Affichage du changelog impossible car homebrew lancé en mode applet.\n");
				printDisplay(language_vars["lng_error_changelog_display_applet"].c_str());
				}
				debug_log_write("\n");
			}
			hekate_autoboot_enable_combot_disable = false;
			hekate_autoboot_disable_combot_disable = false;
			select_console(&menu_console);
			announce_main_menu_return(cursor);
		}

		else if (kDown & HidNpadButton_A)
		{
			if (ScreenReader::IsEnabled())
				ScreenReader::Interrupt();
			logs_console_clear();
			hekate_autoboot_enable_combot_disable = false;
			hekate_autoboot_disable_combot_disable = false;
			switch (cursor)
			{
			case UP_FW:
			{
				force_firmware_install:
				debug_log_write("Installation d'un firmware.\n");
				select_console(&logs_console);
				if (verify_update((char* )APP_VERSION, last_app_version)) {
					bool need_update_app = false;
					debug_log_write("Le homebrew doit être mis à jour.\n");
					need_update_app = ask_question((char*) language_vars["lng_ask_app_need_update"].c_str());
					if (need_update_app) {
						if (auto_update_app(true)) {
							return 0;
						}
					} else {
						debug_log_write("Installation annulée.\n\n");
						if (autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1) {
							goto exit_homebrew;
						}
						break;
					}
				}
				if (GetChargerType() == 0 && get_battery_charge() < 10) {
					debug_log_write("Erreur, batterie pas assez chargée.\n\n");
					printDisplay(language_vars["lng_battery_error_10"].c_str());
					speak_operation_message(language_vars["lng_battery_error_10"], autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1);
					printDisplay("\n");
					if (autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1) {
						goto exit_homebrew;
					}
					select_console(&menu_console);
					break;
				} else if (GetChargerType() == 1 && get_battery_charge() < 20) {
					debug_log_write("Erreur, batterie pas assez chargée.\n\n");
					printDisplay(language_vars["lng_battery_error_20"].c_str());
					speak_operation_message(language_vars["lng_battery_error_20"], autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1);
					printDisplay("\n");
					if (autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1) {
						goto exit_homebrew;
					}
					select_console(&menu_console);
					break;
				} else if (GetChargerType() == 2 && get_battery_charge() < 30) {
					debug_log_write("Erreur, batterie pas assez chargée.\n\n");
					printDisplay(language_vars["lng_battery_error_30"].c_str());
					speak_operation_message(language_vars["lng_battery_error_30"], autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1);
					printDisplay("\n");
					if (autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1) {
						goto exit_homebrew;
					}
					select_console(&menu_console);
					break;
				} else if (GetChargerType() == 3 && get_battery_charge() < 30) {
					debug_log_write("Erreur, batterie pas assez chargée.\n\n");
					printDisplay(language_vars["lng_battery_error_30"].c_str());
					speak_operation_message(language_vars["lng_battery_error_30"], autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1);
					printDisplay("\n");
					if (autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1) {
						goto exit_homebrew;
					}
					select_console(&menu_console);
					break;
				} else if (GetChargerType() == -1 && get_battery_charge() < 30) {
					debug_log_write("Erreur, batterie pas assez chargée.\n\n");
					printDisplay(language_vars["lng_battery_error_30"].c_str());
					speak_operation_message(language_vars["lng_battery_error_30"], autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1);
					printDisplay("\n");
					if (autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1) {
						goto exit_homebrew;
					}
					select_console(&menu_console);
					break;
				}
				// L'entrée du menu correspond déjà à une demande d'installation du firmware.
				// Le choix de la source est donc la première question de ce parcours.
				const bool automaticFirmwareSelection = firmwareInstallRequestedFromPack;
				firmwareInstallRequestedFromPack = false;
				if (!choose_firmware_source(automaticFirmwareSelection)) {
					printDisplay(language_vars["lng_firmware_catalog_error"].c_str());
					printDisplay("\n");
					select_console(&menu_console);
					break;
				}
				bool update_firmware2 = true;
				bool agressive_clean2 = false;
				bool clean_modules_2 = false;
				if (autoconfig_enabled) {
					if (autoconfig_config.c1.agressive_clean == 1)
						agressive_clean2 = true;
					if (autoconfig_config.c1.module_clean == 1)
						clean_modules_2 = true;
				} else {
					agressive_clean2 = ask_question((char*) language_vars["lng_ask_agressive_clean"].c_str());
					clean_modules_2 = ask_question((char*) language_vars["lng_ask_clean_modules"].c_str());
				}
				printDisplay(language_vars["lng_install_pack_recap_begin"].c_str());
				printDisplay("\n\n");
				if (externalFirmwareSelected) {
					printDisplay(language_vars["lng_firmware_recap_external"].c_str(), selectedExternalFirmware.name.c_str());
					printDisplay("\n");
				}
				printDisplay(language_vars[agressive_clean2 ? "lng_install_pack_recap_agressive_clean" : "lng_install_pack_recap_not_agressive_clean"].c_str());
				printDisplay("\n");
				printDisplay(language_vars[clean_modules_2 ? "lng_install_pack_recap_clean_modules" : "lng_install_pack_recap_not_clean_modules"].c_str());
				printDisplay("\n\n");
				set_next_question_speech_context(build_firmware_recap_speech(agressive_clean2, clean_modules_2,
					externalFirmwareSelected ? &selectedExternalFirmware : NULL));
				// Tout récapitulatif d'installation doit obligatoirement être suivi de sa confirmation.
				update_firmware2 = ask_question((char*) language_vars["lng_ask_update_firmware"].c_str());
				if (!update_firmware2)
					announce_main_menu_return(cursor, true);
				if (update_firmware2) {
					if (fnc_install_firmware()) {
#if MEMORY_DIAGNOSTICS
						debug_log_write("MemoryDiagnostics: début du nettoyage post-Daybreak.\n");
						MemoryDiagnosticsLogPostDaybreakMemory("avant fnc_clean_theme");
#endif
						fnc_clean_theme();
#if MEMORY_DIAGNOSTICS
						debug_log_write("MemoryDiagnostics: fnc_clean_theme terminé.\n");
						MemoryDiagnosticsLogPostDaybreakMemory("après fnc_clean_theme");
#endif
						if (agressive_clean2) {
#if MEMORY_DIAGNOSTICS
							debug_log_write("MemoryDiagnostics: début fnc_agressive_clean.\n");
#endif
							fnc_agressive_clean(true);
#if MEMORY_DIAGNOSTICS
							debug_log_write("MemoryDiagnostics: fnc_agressive_clean terminé.\n");
							MemoryDiagnosticsLogPostDaybreakMemory("après fnc_agressive_clean");
#endif
						}
						if (clean_modules_2) {
#if MEMORY_DIAGNOSTICS
							debug_log_write("MemoryDiagnostics: début fnc_clean_modules.\n");
#endif
							fnc_clean_modules();
#if MEMORY_DIAGNOSTICS
							debug_log_write("MemoryDiagnostics: fnc_clean_modules terminé.\n");
							MemoryDiagnosticsLogPostDaybreakMemory("après fnc_clean_modules");
#endif
						}
#if MEMORY_DIAGNOSTICS
						debug_log_write("MemoryDiagnostics: nettoyage post-Daybreak terminé, avant annonce et redémarrage.\n");
						MemoryDiagnosticsLogPostDaybreakMemory("avant annonce redémarrage");
#endif
						debug_log_write("Installation du firmware OK.\n\n");
						printDisplay("\033[0;32m\n");
						printDisplay(language_vars["lng_success_reboot_in_five_seconds"].c_str());
						printDisplay("\033[0;37m\n");
						ScreenReader::SpeakContext(language_vars["lng_screenreader_context_operation"],
							language_vars["lng_success_reboot_in_five_seconds"], "", -1, -1, true);
						sleep(5);
						aply_reboot();
					}
				} else {
					debug_log_write("Annulation de l'installation du firmware.\n\n");
				}
				if (autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1) {
					goto exit_homebrew;
				}
				select_console(&menu_console);
				break;
			}
			case UP_CFW:
			{
				if (!autoconfig_enabled) {
					debug_log_write("Installation du pack.\n");
				} else {
					debug_log_write("Installation du pack avec les parammètres de configurations automatiques.\n");
				}
				select_console(&logs_console);
				if (!internet_is_connected()) {
					printf("\n\033[0;31m");
					printf(language_vars["lng_error_no_internet_connection_for_function"].c_str());
					speak_operation_message(language_vars["lng_error_no_internet_connection_for_function"]);
					printf("\033[0;37m\n");
					consoleUpdate(&logs_console);
					select_console(&menu_console);
					debug_log_write("Erreur: Aucune connexion à internet pour mettre à jour le pack.\n\n");
					break;
				}
				if (verify_update((char* )APP_VERSION, last_app_version)) {
					bool need_update_app = false;
					debug_log_write("Le homebrew doit être mis à jour.\n");
					need_update_app = ask_question((char*) language_vars["lng_ask_app_need_update"].c_str());
					if (need_update_app) {
						if (auto_update_app(true)) {
							return 0;
						}
					} else {
						debug_log_write("Installation annulée.\n\n");
						if (autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1) {
							goto exit_homebrew;
						}
						pack_update_found_install = false;
						break;
					}
				}
				if (GetChargerType() == 0 && get_battery_charge() < 20) {
					debug_log_write("Erreur, batterie pas assez chargée.\n\n");
					printDisplay(language_vars["lng_battery_error_20"].c_str());
					speak_operation_message(language_vars["lng_battery_error_20"], autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1);
					if (autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1) {
						goto exit_homebrew;
					}
					select_console(&menu_console);
					pack_update_found_install = false;
					break;
				} else if (GetChargerType() == 1 && get_battery_charge() < 30) {
					debug_log_write("Erreur, batterie pas assez chargée.\n\n");
					printDisplay(language_vars["lng_battery_error_30"].c_str());
					speak_operation_message(language_vars["lng_battery_error_30"], autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1);
					if (autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1) {
						goto exit_homebrew;
					}
					select_console(&menu_console);
					pack_update_found_install = false;
					break;
				} else if (GetChargerType() == 2 && get_battery_charge() < 30) {
					debug_log_write("Erreur, batterie pas assez chargée.\n\n");
					printDisplay(language_vars["lng_battery_error_30"].c_str());
					speak_operation_message(language_vars["lng_battery_error_30"], autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1);
					if (autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1) {
						goto exit_homebrew;
					}
					select_console(&menu_console);
					pack_update_found_install = false;
					break;
				} else if (GetChargerType() == 3 && get_battery_charge() < 30) {
					debug_log_write("Erreur, batterie pas assez chargée.\n\n");
					printDisplay(language_vars["lng_battery_error_30"].c_str());
					speak_operation_message(language_vars["lng_battery_error_30"], autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1);
					if (autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1) {
						goto exit_homebrew;
					}
					select_console(&menu_console);
					pack_update_found_install = false;
					break;
				} else if (GetChargerType() == -1 && get_battery_charge() < 30) {
					debug_log_write("Erreur, batterie pas assez chargée.\n\n");
					printDisplay(language_vars["lng_battery_error_30"].c_str());
					speak_operation_message(language_vars["lng_battery_error_30"], autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1);
					if (autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1) {
						goto exit_homebrew;
					}
					select_console(&menu_console);
					pack_update_found_install = false;
					break;
				}
				mkdir(APP_PATH, 0777);
				bool update_exfat_question = true;
				update_exfat_question = ask_question((char*) language_vars["lng_ask_sd_exfat"].c_str());
				if (update_exfat_question) {
					select_console(&menu_console);
					pack_update_found_install = false;
					break;
				}
				bool update_firmware = false;
				bool clean_theme = false;
				bool agressive_clean = false;
				bool clean_modules = false;
				bool keep_files=false;
				bool hekate_autoboot_enable = false;
				bool clean_logos = false;
				bool install_hbmenu_choice = false;
				bool install_app_fwd_choice = false;
				if (!autoconfig_enabled) {
					if (!beta_mode) {
						if (strcmp(firmware_path, "") != 0) {
							update_firmware = ask_question((char*) language_vars["lng_ask_update_firmware"].c_str());
						}
					} else {
						if (strcmp(firmware_path_beta, "") != 0) {
							update_firmware = ask_question((char*) language_vars["lng_ask_update_firmware"].c_str());
						}
					}
				} else {
					if (!beta_mode) {
						if (strcmp(firmware_path, "") != 0) {
							if (autoconfig_config.c1.install_firmware == 1) {
								update_firmware = true;
							}
						}
					} else {
						if (strcmp(firmware_path_beta, "") != 0) {
							if (autoconfig_config.c1.install_firmware == 1) {
								update_firmware = true;
							}
						}
					}
				}
				// Lors de la mise en place du pack, toute auto-config impose le firmware du pack.
				const bool automaticFirmwareSelection = autoconfig_enabled;
				if (update_firmware && !choose_firmware_source(automaticFirmwareSelection)) {
					printDisplay(language_vars["lng_firmware_catalog_error"].c_str());
					printDisplay("\n");
					select_console(&menu_console);
					pack_update_found_install = false;
					break;
				}
				if (update_firmware) {
					clean_theme = true;
				} else {
					if (!autoconfig_enabled) {
						clean_theme = ask_question((char*) language_vars["lng_ask_clean_theme"].c_str());
					} else {
						if (autoconfig_config.c1.delete_theme == 1) {
							clean_theme = true;
						}
					}
				}
				if (!autoconfig_enabled) {
					agressive_clean = ask_question((char*) language_vars["lng_ask_agressive_clean"].c_str());
				} else {
					if (autoconfig_config.c1.agressive_clean == 1) {
						agressive_clean = true;
					}
				}
				if (!autoconfig_enabled) {
					clean_modules = ask_question((char*) language_vars["lng_ask_clean_modules"].c_str());
				} else {
					if (autoconfig_config.c1.module_clean == 1) {
						clean_modules = true;
					}
				}
				if (!autoconfig_enabled) {
					keep_files = ask_question((char*) language_vars["lng_ask_keep_files"].c_str());
				} else {
					if (autoconfig_config.c1.delete_some_files_protection == 1) {
						keep_files = true;
					}
				}
					if (!autoconfig_enabled) {
						hekate_autoboot_enable = ask_question((char*) language_vars["lng_ask_hekate_autoboot"].c_str());;
					} else {
						if (autoconfig_config.c1.hekate_autoboot_enable == 1) {
							hekate_autoboot_enable = true;
						}
					}
				if (!autoconfig_enabled) {
					clean_logos = ask_question((char*) language_vars["lng_ask_clean_logos"].c_str());
				} else {
					if (autoconfig_config.c1.delete_logos == 1) {
						clean_logos = true;
					}
				}
				if (!autoconfig_enabled) {
					install_hbmenu_choice = ask_question((char*) language_vars["lng_ask_hbmenu_install"].c_str());
				} else {
					if (autoconfig_config.c1.hbmenu_install == 1) {
						install_hbmenu_choice = true;
					}
				}
				if (!autoconfig_enabled) {
					install_app_fwd_choice = ask_question((char*) language_vars["lng_ask_app_fwd_install"].c_str());
				} else {
					if (autoconfig_config.c1.app_fwd_install == 1) {
						install_app_fwd_choice = true;
					}
				}
				/*
				if (titleid_curently_launched(hbmenu_title_id) && install_hbmenu_choice) {
					install_hbmenu_choice = ask_question((char *) "Attention: Vous avez choisi d'installer l'icone du Homebrew Menu mais vous avez lance celui-ci, ceci n'est pas possible, veuillez quitter cette version du Homebrew Menu lancee en mode application (non lancee en mode applet).\nPour pouvoir faire ceci vous devez lancer ce homebrew en maintenant \"R\" en lancant un jeu ou lancer ce homebrew via l'album (en mode applet mais ceci n'est pas recommande pour installer le pack car cela diminu grandement les performances).\nVous pourez egalement effectuer l'installation de l'icone du Homebrew Menu via l'option appropriee du menu principal de ce homebrew apres l'installation du pack et le redemarrage de la console, dans ce cas le mode applet poura etre utilise.\n\nSouhaitez-vous continuer l'installation du pack en desactivant l'installation de l'icone du Homebrew Menu?");
					if (install_hbmenu_choice) {
						install_hbmenu_choice = false;
					} else {
						printDisplay("Installation du pack annulee.");
						pack_update_found_install = false;
						break;
					}
				}
				*/
				printDisplay(language_vars["lng_install_pack_recap_begin"].c_str());
				printDisplay("\n\n");
				if (pack_update_found) {
					printDisplay(language_vars["lng_pack_have_update"].c_str(), pack_version, last_pack_version);
					printDisplay("\n\n");
				} else {
					printDisplay(language_vars["lng_pack_have_no_update"].c_str(), pack_version, last_pack_version);
					printDisplay("\n\n");
					if (autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1) {
						if (agressive_clean) {
							printDisplay(language_vars["lng_install_pack_recap_agressive_clean"].c_str());
							printDisplay("\n");
						} else {
							printDisplay(language_vars["lng_install_pack_recap_not_agressive_clean"].c_str());
							printDisplay("\n");
						}
						if (clean_modules) {
							printDisplay(language_vars["lng_install_pack_recap_clean_modules"].c_str());
							printDisplay("\n");
						} else {
							printDisplay(language_vars["lng_install_pack_recap_not_clean_modules"].c_str());
							printDisplay("\n");
						}
						printDisplay("\n");
						std::string firmwareOnlyRecapSpeech;
						append_speech_line(firmwareOnlyRecapSpeech, language_vars["lng_install_pack_recap_begin"]);
						char firmwareOnlyPackVersionSpeech[512];
						snprintf(firmwareOnlyPackVersionSpeech, sizeof(firmwareOnlyPackVersionSpeech), language_vars["lng_pack_have_no_update"].c_str(), pack_version, last_pack_version);
						append_speech_line(firmwareOnlyRecapSpeech, firmwareOnlyPackVersionSpeech);
						append_speech_line(firmwareOnlyRecapSpeech, language_vars[agressive_clean ? "lng_install_pack_recap_agressive_clean" : "lng_install_pack_recap_not_agressive_clean"]);
						append_speech_line(firmwareOnlyRecapSpeech, language_vars[clean_modules ? "lng_install_pack_recap_clean_modules" : "lng_install_pack_recap_not_clean_modules"]);
						set_next_question_speech_context(firmwareOnlyRecapSpeech);
						bool autoconfig_ask_firmware_update=ask_question((char*) language_vars["lng_ask_update_firmware_only"].c_str());
						if (autoconfig_ask_firmware_update) {
							firmwareInstallRequestedFromPack = true;
							goto force_firmware_install;
						} else {
							printDisplay(language_vars["lng_install_pack_recap_begin"].c_str());
							printDisplay("\n\n");
							if (pack_update_found) {
								printDisplay(language_vars["lng_pack_have_update"].c_str(), pack_version, last_pack_version);
								printDisplay("\n\n");
							} else {
								printDisplay(language_vars["lng_pack_have_no_update"].c_str(), pack_version, last_pack_version);
								printDisplay("\n\n");
							}
						}
					}
				}
				printDisplay("\n");
				if (update_firmware) {
					printDisplay(language_vars["lng_install_pack_recap_firmware_install"].c_str());
					if (externalFirmwareSelected) {
						printDisplay("\n");
						printDisplay(language_vars["lng_firmware_recap_external"].c_str(), selectedExternalFirmware.name.c_str());
					}
					printDisplay("\n");
				} else {
					printDisplay(language_vars["lng_install_pack_recap_not_install_firmware"].c_str());
					printDisplay("\n");
					if (clean_theme) {
						printDisplay(language_vars["lng_install_pack_recap_clean_theme"].c_str());
						printDisplay("\n");
					} else {
						printDisplay(language_vars["lng_install_pack_recap_not_clean_theme"].c_str());
						printDisplay("\n");
					}
				}
				if (agressive_clean) {
					printDisplay(language_vars["lng_install_pack_recap_agressive_clean"].c_str());
					printDisplay("\n");
				} else {
					printDisplay(language_vars["lng_install_pack_recap_not_agressive_clean"].c_str());
					printDisplay("\n");
				}
				if (clean_modules) {
					printDisplay(language_vars["lng_install_pack_recap_clean_modules"].c_str());
					printDisplay("\n");
				} else {
					printDisplay(language_vars["lng_install_pack_recap_not_clean_modules"].c_str());
					printDisplay("\n");
				}
				if (keep_files) {
					printDisplay(language_vars["lng_install_pack_recap_keep_files"].c_str());
					printDisplay("\n");
				} else {
					printDisplay(language_vars["lng_install_pack_recap_not_keep_files"].c_str());
					printDisplay("\n");
				}
				if (hekate_autoboot_enable) {
					printDisplay(language_vars["lng_install_pack_recap_enable_hekate_autoboot"].c_str());
				} else  {
					printDisplay(language_vars["lng_install_pack_recap_not_enable_hekate_autoboot"].c_str());
				}
				printDisplay("\n");
				if (clean_logos) {
					printDisplay(language_vars["lng_install_pack_recap_clean_logos"].c_str());
				} else {
					printDisplay(language_vars["lng_install_pack_recap_not_clean_logos"].c_str());
				}
				printDisplay("\n");
				if (install_hbmenu_choice) {
					printDisplay(language_vars["lng_install_pack_recap_install_hbmenu"].c_str());
				} else {
					printDisplay(language_vars["lng_install_pack_recap_not_install_hbmenu"].c_str());
				}
				if (install_app_fwd_choice) {
					printDisplay(language_vars["lng_install_pack_recap_install_app_fwd"].c_str());
				} else {
					printDisplay(language_vars["lng_install_pack_recap_not_install_app_fwd"].c_str());
				}
				printDisplay("\n");
				std::string packRecapSpeech;
				append_speech_line(packRecapSpeech, language_vars["lng_install_pack_recap_begin"]);
				char packVersionSpeech[512];
				snprintf(packVersionSpeech, sizeof(packVersionSpeech), language_vars[pack_update_found ? "lng_pack_have_update" : "lng_pack_have_no_update"].c_str(), pack_version, last_pack_version);
				append_speech_line(packRecapSpeech, packVersionSpeech);
				if (update_firmware) {
					append_speech_line(packRecapSpeech, language_vars["lng_install_pack_recap_firmware_install"]);
					if (externalFirmwareSelected) {
						char firmwareRecap[512];
						snprintf(firmwareRecap, sizeof(firmwareRecap), language_vars["lng_firmware_recap_external"].c_str(), selectedExternalFirmware.name.c_str());
						append_speech_line(packRecapSpeech, firmwareRecap);
					}
				} else {
					append_speech_line(packRecapSpeech, language_vars["lng_install_pack_recap_not_install_firmware"]);
					append_speech_line(packRecapSpeech, language_vars[clean_theme ? "lng_install_pack_recap_clean_theme" : "lng_install_pack_recap_not_clean_theme"]);
				}
				append_speech_line(packRecapSpeech, language_vars[agressive_clean ? "lng_install_pack_recap_agressive_clean" : "lng_install_pack_recap_not_agressive_clean"]);
				append_speech_line(packRecapSpeech, language_vars[clean_modules ? "lng_install_pack_recap_clean_modules" : "lng_install_pack_recap_not_clean_modules"]);
				append_speech_line(packRecapSpeech, language_vars[keep_files ? "lng_install_pack_recap_keep_files" : "lng_install_pack_recap_not_keep_files"]);
				append_speech_line(packRecapSpeech, language_vars[hekate_autoboot_enable ? "lng_install_pack_recap_enable_hekate_autoboot" : "lng_install_pack_recap_not_enable_hekate_autoboot"]);
				append_speech_line(packRecapSpeech, language_vars[clean_logos ? "lng_install_pack_recap_clean_logos" : "lng_install_pack_recap_not_clean_logos"]);
				append_speech_line(packRecapSpeech, language_vars[install_hbmenu_choice ? "lng_install_pack_recap_install_hbmenu" : "lng_install_pack_recap_not_install_hbmenu"]);
				append_speech_line(packRecapSpeech, language_vars[install_app_fwd_choice ? "lng_install_pack_recap_install_app_fwd" : "lng_install_pack_recap_not_install_app_fwd"]);
				set_next_question_speech_context(packRecapSpeech);
				bool validate_choice = false;
				if (!isApplet()) {
					if ((!beta_mode && strcmp(pack_changelog_url, "") != 0) || (beta_mode && strcmp(pack_changelog_url_beta, "") != 0)) {
						validate_choice = ask_question_with_changelog_choice((char*) language_vars["lng_ask_validate_choices"].c_str());
					} else {
						validate_choice = ask_question((char*) language_vars["lng_ask_validate_choices"].c_str());
					}
				} else {
					validate_choice = ask_question((char*) language_vars["lng_ask_validate_choices"].c_str());
				}
				if (!validate_choice && !(autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1))
					announce_main_menu_return(cursor, true);
				if (validate_choice) {
					debug_log_write("\nRécapitulatif des paramètres d'installation du pack:.\n");
						if (update_firmware) {
							debug_log_write("Installation du firmware.\n");
						} else {
							debug_log_write("Non installation du firmware.\n");
							if (clean_theme) {
								debug_log_write("Nettoyage du thème.\n");
							} else {
								debug_log_write("Non nettoyage du thème.\n");
							}
						}
						if (agressive_clean) {
							debug_log_write("Nettoyage agressif.\n");
						} else {
							debug_log_write("Non nettoyage agressif.\n");
						}
						if (clean_modules) {
							debug_log_write("Nettoyage des modules.\n");
						} else {
							debug_log_write("Non nettoyage des modules.\n");
						}
						if (keep_files) {
							debug_log_write("Fichiers non écrasés.\n");
						} else {
							debug_log_write("Fichiers écrasés.\n");
						}
						if (hekate_autoboot_enable) {
							debug_log_write("Autoboot  de Hekate à activer.\n");
						} else {
							debug_log_write("Autoboot  de Hekate à désactiver.\n");
						}
						if (clean_logos) {
							debug_log_write("Nettoyage des logos.\n");
						} else {
							debug_log_write("Non nettoyage des logos.\n");
						}
						if (install_hbmenu_choice) {
							debug_log_write("Installation du HBMenu.\n");
						} else {
							debug_log_write("Non installation du HBMenu.\n");
						}
						if (install_app_fwd_choice) {
							debug_log_write("Installation du forwarder de cet homebrew.\n\n");
						} else {
							debug_log_write("Non installation du forwarder de cet homebrew.\n\n");
						}
					bool not_has_enough_space_on_sd;
					if (!beta_mode) {
						if (strcmp(pack_custom_files_url, "") == 0) {
							not_has_enough_space_on_sd = get_sd_size_left() <= pack_size;
						} else {
							not_has_enough_space_on_sd = get_sd_size_left() <= pack_size + pack_custom_files_size;
						}
					} else {
						if (strcmp(pack_custom_files_url_beta, "") == 0) {
							not_has_enough_space_on_sd = get_sd_size_left() <= pack_size_beta;
						} else {
							not_has_enough_space_on_sd = get_sd_size_left() <= pack_size_beta + pack_custom_files_size_beta;
						}
					}
					if (not_has_enough_space_on_sd) {
						debug_log_write("Pas assez d'espace sur la SD.\n\n");
						printDisplay("\033[0;31m");
						printDisplay(language_vars["lng_error_not_enough_space_on_sd"].c_str());
					speak_operation_message(language_vars["lng_error_not_enough_space_on_sd"]);
						printDisplay("\033[0;37m\n");
					} else {
						get_last_sha256_pack();
						bool dl_pack_res = false;
						bool unzip_pack = true;
						if (!beta_mode) {
							dl_pack_res = downloadFile(CFW_URL, TEMP_FILE, OFF, true);
							// dl_pack_res = true;
						} else {
							dl_pack_res = downloadFile(CFW_URL_beta, TEMP_FILE, OFF, true);
							// dl_pack_res = true;
						}
						if (dl_pack_res) {
							if (strcmp(pack_sha256, "") != 0) {

								char dl_pack_sha256[65] = "";
								struct stat packZipStat = {};
								const bool showPackSha256Progress = stat(TEMP_FILE, &packZipStat) == 0 && packZipStat.st_size >= 8 * 1024 * 1024;
								calculate_downloaded_file_sha256(TEMP_FILE, dl_pack_sha256, showPackSha256Progress);
								debug_log_write("SHA256 du pack à télécharger: ");
								debug_log_write("%s", pack_sha256);
								debug_log_write("\n");
								debug_log_write("SHA256 du pack téléchargé: ");
								debug_log_write("%s", dl_pack_sha256);
								debug_log_write("\n\n");
								if (strcmp_ignore_case(pack_sha256, dl_pack_sha256) != true) {
									debug_log_write("Erreur de téléchargement du pack, installation annulée\n\n.");
									printDisplay("\033[0;31m");
									printDisplay(language_vars["lng_install_pack_download_pack_error"].c_str());
					speak_operation_message(language_vars["lng_install_pack_download_pack_error"]);
									printDisplay("\033[0;37m\n");
									unzip_pack = ask_question((char*) language_vars["lng_ask_force_error_with_sha256"].c_str());
									if (!unzip_pack) {
										remove(TEMP_FILE);
										select_console(&menu_console);
										if (autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1) {
											goto exit_homebrew;
										}
										pack_update_found_install = false;
										break;
									}
								}
							}
							set_90dns();
							if (clean_theme && agressive_clean) {
								clean_sd(true, true);
							} else if (clean_theme) {
								clean_sd(true, false);
							} else if (agressive_clean) {
								clean_sd(false, true);
							} else {
								clean_sd(false, false);
							}
							if (clean_modules) {
								fnc_clean_modules();
							}
							if (unzip_pack) {
								int unzip_res;
								if (!beta_mode) {
									unzip_res = unzip(TEMP_FILE, subfolder_in_zip, keep_files);
								} else {
									unzip_res = unzip(TEMP_FILE, subfolder_in_zip_beta, keep_files);
								}
									if (unzip_res == 0) {
										remove(TEMP_FILE);
									bool dl_pack_res2 = false;
									bool unzip_custom_pack = true;
									get_last_sha256_custom_files_pack();
									if (!beta_mode && strcmp(pack_custom_files_url, "") != 0) {
										printDisplay(language_vars["lng_installing_pack_custom_files"].c_str());
										printDisplay("\n");
										dl_pack_res2 = downloadFile(pack_custom_files_url, TEMP_FILE, OFF, true);
									} else if (beta_mode && strcmp(pack_custom_files_url_beta, "") != 0) {
										printDisplay(language_vars["lng_installing_pack_custom_files"].c_str());
										printDisplay("\n");
										dl_pack_res2 = downloadFile(pack_custom_files_url_beta, TEMP_FILE, OFF, true);
									}
									if (dl_pack_res2) {
										if (strcmp(custom_files_pack_sha256, "") != 0) {

											char dl_custom_files_pack_sha256[65] = "";
											struct stat customPackZipStat = {};
											const bool showCustomPackSha256Progress = stat(TEMP_FILE, &customPackZipStat) == 0 && customPackZipStat.st_size >= 8 * 1024 * 1024;
											calculate_downloaded_file_sha256(TEMP_FILE, dl_custom_files_pack_sha256, showCustomPackSha256Progress);
											debug_log_write("SHA256 du fichier zip complémentaire au pack à télécharger: ");
											debug_log_write("%s", custom_files_pack_sha256);
											debug_log_write("\n");
											debug_log_write("SHA256 du fichier zip complémentaire au pack téléchargé: ");
											debug_log_write("%s", dl_custom_files_pack_sha256);
											debug_log_write("\n");
											if (strcmp_ignore_case(custom_files_pack_sha256, dl_custom_files_pack_sha256) != true) {
												printDisplay("\033[0;31m");
												printDisplay(language_vars["lng_install_custom_files_pack_download_error"].c_str());
					speak_operation_message(language_vars["lng_install_custom_files_pack_download_error"]);
												printDisplay("\033[0;37m\n");
												unzip_custom_pack = ask_question((char*) language_vars["lng_ask_force_error_with_sha256"].c_str());
												if (!unzip_custom_pack) {
													remove(TEMP_FILE);
												}
											}
										}
										if (unzip_custom_pack) {
											int unzip_res2;
											if (!beta_mode) {
												unzip_res2 = unzip(TEMP_FILE, pack_custom_files_subfolder_in_zip, keep_files);
											} else {
												unzip_res2 = unzip(TEMP_FILE, pack_custom_files_subfolder_in_zip_beta, keep_files);
											}
											if (unzip_res2 == 0) {
												remove(TEMP_FILE);
											}
										}
									}
									}
								if (clean_logos) {
										if (!beta_mode) {
											fnc_clean_logo(atmo_logo_dir, hekate_nologo_file_path);
										} else {
											fnc_clean_logo(atmo_logo_dir_beta, hekate_nologo_file_path_beta);
										}
								}
								printDisplay(language_vars["lng_install_pack_configuring_hekate_autoboot"].c_str());
								printDisplay("\n");
								get_hekate_autoboot_status();
								if (hekate_autoboot_enable) {
									hiddbgInitialize();
									hiddbgDeactivateHomeButton();
									hiddbgExit();
									debug_log_write("Activation de l'auto-boot de Hekate.\n");
									int* temp_hekate_autoboot_chosen;
									while(1) {
										temp_hekate_autoboot_chosen = hekate_config_choice_menu(true);
									refreshScreen(cursor, false);
										select_console(&logs_console);
										if (temp_hekate_autoboot_chosen[0] == -2) {
											debug_log_write("Aucune configuration de Hekate trouvée, désactivation de l'autoboot de Hekate forcée.");
											update_hekate_autoboot_param(false, hekate_autoboot_chosen);
											break;
										} else if (temp_hekate_autoboot_chosen[0] > -1) {
											hekate_autoboot_chosen[0] = temp_hekate_autoboot_chosen[0];
											hekate_autoboot_chosen[1] = temp_hekate_autoboot_chosen[1];
											update_hekate_autoboot_param(true, hekate_autoboot_chosen);
											break;
										}
										
									}
								} else  {
									debug_log_write("Désactivation de l'auto-boot de Hekate.\n");
									update_hekate_autoboot_param(false, hekate_autoboot_chosen);
								}
								if (install_hbmenu_choice) {
									install_hbmenu();
								}
								if (install_app_fwd_choice) {
									install_app_fwd();
								}
								if (update_firmware) {
									fnc_install_firmware();
								}
								debug_log_write("Installation du pack OK.\n\n");
								printDisplay("\033[0;32m\n");
								printDisplay(language_vars["lng_success_reboot_in_five_seconds"].c_str());
								printDisplay("\033[0;37m\n");
								ScreenReader::SpeakContext(language_vars["lng_screenreader_context_operation"],
									language_vars["lng_success_reboot_in_five_seconds"], "", -1, -1, true);
								sleep(5);
								aply_reboot();
							} else {
								debug_log_write("Erreur durant la décompression du pack.\n\n");
								remove(TEMP_FILE);
							}
						} else {
							debug_log_write("Erreur de téléchargement du pack.\n\n");
							printDisplay("\033[0;31m");
							printDisplay(language_vars["lng_install_pack_download_pack_error"].c_str());
					speak_operation_message(language_vars["lng_install_pack_download_pack_error"]);
							printDisplay("\033[0;37m\n");
							remove(TEMP_FILE);
						}
					}
				} else {
					debug_log_write("Annulation de l'installation du pack.\n\n");
					if (autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1) {
						appExit();
						return 0;
					}
				}
			if (autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1) {
				goto exit_homebrew;
			}
				select_console(&menu_console);
				pack_update_found_install = false;
				break;
			}

			case UP_PAYLOAD:
			{
				if (!console_is_erista) break;
				std::string selectedPayloadPath;
				const PayloadSelectionResult selection = select_payload(selectedPayloadPath);
				if (selection == PayloadSelectionError || selection == PayloadSelectionEmpty) {
					select_console(&logs_console);
					const char* message = selection == PayloadSelectionError ? "lng_payload_folder_missing" : "lng_payload_folder_empty";
					printDisplay(language_vars[message].c_str());
					printDisplay("\n");
					ScreenReader::SpeakContext(language_vars["lng_screenreader_context_operation"], language_vars[message], "", -1, -1, true);
				} else if (selection == PayloadSelectionSelected) {
					if (!rebootPayload(selectedPayloadPath.c_str())) {
						select_console(&logs_console);
						printDisplay(language_vars["lng_payload_launch_error"].c_str());
						printDisplay("\n");
						ScreenReader::SpeakContext(language_vars["lng_screenreader_context_operation"], language_vars["lng_payload_launch_error"], "", -1, -1, true);
					}
				}
				select_console(&menu_console);
				break;
			}

			case UP_APP:
			{
				if (!internet_is_connected()) {
					select_console(&logs_console);
					printf("\n\033[0;31m");
					printf(language_vars["lng_error_no_internet_connection_for_function"].c_str());
					speak_operation_message(language_vars["lng_error_no_internet_connection_for_function"]);
					printf("\033[0;37m\n");
					consoleUpdate(&logs_console);
					select_console(&menu_console);
					debug_log_write("Erreur: Aucune connexion à internet pour mettre à jour l'application.\n\n");
					break;;
				}
				if (auto_update_app(true)) {
					return 0;
				}
				break;
			}

			case UP_90DNS:
			{
				debug_log_write("Mise en place de 90DNS.\n");
				select_console(&logs_console);
				if (set_90dns()) {
						debug_log_write("Application de 90DNS OK.\n\n");
					printDisplay("\033[0;32m\n");
					printDisplay(language_vars["lng_success_reboot_in_five_seconds"].c_str());
					printDisplay("\033[0;37m\n");
					ScreenReader::SpeakContext(language_vars["lng_screenreader_context_operation"],
						language_vars["lng_success_reboot_in_five_seconds"], "", -1, -1, true);
					sleep(5);
					simple_reboot();
				} else {
						debug_log_write("Erreur durant l'application de 90DNS.\n\n");
						printDisplay("\033[0;31m");
						printDisplay(language_vars["lng_dns_end_install_error"].c_str());
						printDisplay("\033[0;37m\n");
				}
				select_console(&menu_console);
				break;
			}

			case UP_ATMO_PROTECT_CONFIGS:
			{
				debug_log_write("Mise en place des protections d'Atmosphere.\n");
				select_console(&logs_console);
				printDisplay(language_vars["lng_protect_console_begin"].c_str());
				printDisplay("\n");
				if (get_sd_size_left() <= 100000) {
					debug_log_write("Pas assez d'espace sur la SD.\n\n");
					printDisplay("\033[0;31m");
					printDisplay(language_vars["lng_error_not_enough_space_on_sd"].c_str());
					speak_operation_message(language_vars["lng_error_not_enough_space_on_sd"]);
					printDisplay("\033[0;37m\n");
				} else {
					mkdir((char*) "/atmosphere", 0777);
					mkdir((char*) "/atmosphere/config", 0777);
					mkdir((char*) "/atmosphere/hosts", 0777);
					mkdir((char*) "/bootloader", 0777);
					bool test_cp = true;
					if (!custom_cp((char*) "romfs:/config_files/exosphere.ini", (char*) "/exosphere.ini")) test_cp = false;
					if (!custom_cp((char*) "romfs:/config_files/system_settings.ini", (char*) "/atmosphere/config/system_settings.ini")) test_cp = false;
					if (!custom_cp((char*) "romfs:/config_files/default.txt", (char*) "/atmosphere/hosts/default.txt")) test_cp = false;
					if (!custom_cp((char*) "romfs:/config_files/hekate_ipl.ini", (char*) "/bootloader/hekate_ipl.ini")) test_cp = false;
					if (!set_90dns()) test_cp = false;
					if (test_cp) {
						debug_log_write("Application des protections OK.\n\n");
						printDisplay("\033[0;32m\n");
						printDisplay(language_vars["lng_success_reboot_in_five_seconds"].c_str());
						printDisplay("\033[0;37m\n");
						ScreenReader::SpeakContext(language_vars["lng_screenreader_context_operation"],
							language_vars["lng_success_reboot_in_five_seconds"], "", -1, -1, true);
						sleep(5);
						simple_reboot();
					} else {
						debug_log_write("Erreur durant l'application des protections.\n\n");
						printDisplay("\033[0;31m\n");
						printDisplay(language_vars["lng_protect_console_error"].c_str());
					speak_operation_message(language_vars["lng_protect_console_error"]);
						printDisplay("\033[0;37m\n");
					}
				}
				select_console(&menu_console);
				break;
			}

			case UP_HBMENU_INSTALL:
			{
				select_console(&logs_console);
				install_hbmenu();
				select_console(&menu_console);
				break;
			}

			case UP_APP_INSTALL:
			{
				select_console(&logs_console);
				install_app_fwd();
				select_console(&menu_console);
				break;
			}

			case UP_PARENTAL_RESET:
			{
				select_console(&logs_console);
				if (protected_ask_question((char*) language_vars["lng_ask_validate_choices_for_parental_reset"].c_str())) {
					debug_log_write("Réinitialisation du Contrôle parental.\n");
					printf(language_vars["lng_reset_parental_begin"].c_str());
					pctlInitialize();
					if (R_FAILED(rc = serviceDispatch(pctlGetServiceSession_Service(), 1941))) {
						debug_log_write("Réinitialisation de l'association avec l'application du contrôle parental échouée.\n");
						printf(language_vars["lng_reset_parental_app_error"].c_str(), rc);
					} else {
						debug_log_write("Réinitialisation de l'association avec l'application du contrôle parental réussie.\n");
						printf(language_vars["lng_reset_parental_app_success"].c_str(), rc);
					}
					if (R_FAILED(rc = serviceDispatch(pctlGetServiceSession_Service(), 1043))) {
						debug_log_write("Réinitialisation du contrôle parental échouée.\n\n");
						printf(language_vars["lng_reset_parental_error"].c_str());
					} else {
						debug_log_write("Réinitialisation du contrôle parental réussie.\n\n");
						printf(language_vars["lng_reset_parental_success"].c_str());
					}
					pctlExit();
				}
				select_console(&menu_console);
				break;
			}

			case UP_SYNC_TIME:
			{
				select_console(&logs_console);
				if (ask_question((char*) language_vars["lng_ask_validate_choices_for_sync_time"].c_str())) {
					debug_log_write("Synchronisation de l'heure.\n");
					if (!internet_is_connected()) {
						debug_log_write("Erreur: Aucune connexion à internet pour synchroniser l'heure.\n");
						printDisplay(language_vars["lng_error_no_internet_connection_for_function"].c_str());
					speak_operation_message(language_vars["lng_error_no_internet_connection_for_function"]);
					} else {
						printDisplay(language_vars["lng_sync_time_begin"].c_str());
						printDisplay("\n");
						if (launch_sync_time()) {
							debug_log_write("Synchronisation NTP réussite.\n\n");
							printDisplay(language_vars["lng_sync_time_success"].c_str());
						} else {
							debug_log_write("Synchronisation NTP échouée.\n\n");
							printDisplay(language_vars["lng_sync_time_error"].c_str());
						}
					}
				}
				select_console(&menu_console);
				break;
			}

			case UP_RESET:
			{
				select_console(&logs_console);
				if (protected_ask_question((char*) language_vars["lng_ask_validate_choices_for_reset"].c_str())) {
					debug_log_write("Réinitialisation du système.\n\n");
					nsInitialize();
					if (R_FAILED(rc = nsResetToFactorySettingsForRefurbishment())) {
						if (rc == MAKERESULT(Module_Libnx, LibnxError_IncompatSysVer)) {
							if (R_FAILED(rc = nsResetToFactorySettings())) {
								printf(language_vars["lng_db_install_process_reset_to_factory_error"].c_str(), rc);
								debug_log_write("Réinitialisation échouée.\n\n");
								nsExit();
								select_console(&menu_console);
								break;
							}
						} else {
							printf(language_vars["lng_db_install_process_reset_to_factory_for_refurbishment_error"].c_str(), rc);
							debug_log_write("Réinitialisation d'usine échouée.\n\n");
							nsExit();
							select_console(&menu_console);
							break;
						}
					}
								
					nsExit();
					// if (is_emummc()) {
						// remove_directory(emummc_paths.nintendo);
					// } else {
						// remove_directory("Nintendo");
					// }
					printDisplay("\033[0;32m\n");
					printDisplay(language_vars["lng_success_reboot_in_five_seconds"].c_str());
					printDisplay("\033[0;37m\n");
					ScreenReader::SpeakContext(language_vars["lng_screenreader_context_operation"],
						language_vars["lng_success_reboot_in_five_seconds"], "", -1, -1, true);
					sleep(5);
					simple_reboot();
				}
				select_console(&menu_console);
				break;
			}
			}
			select_console(&menu_console);
			announce_main_menu_return(cursor);

		} else if (kDown & HidNpadButton_X) {
			ScreenReader::Interrupt();
			logs_console_clear();
			hekate_autoboot_enable_combot_disable = false;
			hekate_autoboot_disable_combot_disable = false;
			display_infos(cursor);
			refreshScreen(cursor, false);
			announce_main_menu_return(cursor, true);

		} else if (kDown & HidNpadButton_Y) {
			ScreenReader::Interrupt();
			logs_console_clear();
			hekate_autoboot_enable_combot_disable = false;
			hekate_autoboot_disable_combot_disable = false;
			record_infos();
			select_console(&menu_console);
			announce_main_menu_return(cursor);

		} else if (kDown & HidNpadButton_Minus) {
			ScreenReader::Interrupt();
			logs_console_clear();
			hekate_autoboot_enable_combot_disable = false;
			hekate_autoboot_disable_combot_disable = false;
			switch_app_mode();
			get_last_version_pack();
			get_last_version_app();
			debug_log_write("Dernière version du pack: %s\n\n", last_pack_version);
			remove(TEMP_FILE);
			cursor = 0;
			refreshScreen(cursor, false);
			if (auto_update_app(false)) {
				return 0;
			}
			pack_update_found = verify_update(pack_version, last_pack_version);
			pack_update_found_install = false;
			if (pack_update_found) {
				if (!autoconfig_enabled || autoconfig_config.c1.use_all_app_functions == 1) {
					logs_console_clear();
					select_console(&logs_console);
					printDisplay(language_vars["lng_pack_have_update"].c_str(), pack_version, last_pack_version);
					printDisplay("\n\n");
					if (isApplet()) {
						if ((!beta_mode && strcmp(pack_changelog_url, "") != 0) || (beta_mode && strcmp(pack_changelog_url_beta, "") != 0)) {
							set_next_question_speech_context(build_pack_update_speech());
							pack_update_found_install=ask_question_with_changelog_choice((char*) language_vars["lng_ask_pack_have_update"].c_str());
						} else {
							set_next_question_speech_context(build_pack_update_speech());
							pack_update_found_install=ask_question((char*) language_vars["lng_ask_pack_have_update"].c_str());
						}
					} else {
						set_next_question_speech_context(build_pack_update_speech());
						pack_update_found_install=ask_question((char*) language_vars["lng_ask_pack_have_update"].c_str());
					}
					logs_console_clear();
					select_console(&menu_console);
					if (pack_update_found_install) {
						cursor = UP_CFW;
						kDown = HidNpadButton_A;
					}
				}
			}
			if (!pack_update_found_install)
				announce_main_menu_return(cursor, true);

		// exit...
		} else if (kDown & HidNpadButton_Plus) {
			break;
		}
	}

	if (!beta_mode) {
		if (exit_mode_param != 0) {
			__nx_applet_exit_mode = 1;
		}
	} else {
		if (exit_mode_param_beta != 0) {
			__nx_applet_exit_mode = 1;
		}
	}
	exit_homebrew:
	// cleanup then exit
	if (autoconfig_enabled && autoconfig_config.c1.use_all_app_functions != 1) {
		pause_homebrew();
	}
	appExit();
	return 0;
}
