// THE CODE IS NOT FROM ME !
#include <string.h>
#include <stdio.h>
#include <stdbool.h>
#include <unistd.h> // chdir
#include <switch.h>

#include "reboot_to_payload.hpp"
#include "main_util.h"
#include "hb_translate.hpp"

#define IRAM_PAYLOAD_MAX_SIZE 0x2F000
#define IRAM_PAYLOAD_BASE 0x40010000

alignas(0x1000) u8 g_reboot_payload[IRAM_PAYLOAD_MAX_SIZE];
alignas(0x1000) u8 g_ff_page[0x1000];
alignas(0x1000) u8 g_work_page[0x1000];

void do_iram_dram_copy(void *buf, uintptr_t iram_addr, size_t size, int option) {
	memcpy(g_work_page, buf, size);

	SecmonArgs args = {0};
	args.X[0] = 0xF0000201; /* smcAmsIramCopy */
	args.X[1] = (uintptr_t)g_work_page; /* DRAM Address */
	args.X[2] = iram_addr; /* IRAM Address */
	args.X[3] = size; /* Copy size */
	args.X[4] = option; /* 0 = Read, 1 = Write */
	svcCallSecureMonitor(&args);

	memcpy(buf, g_work_page, size);
}

void copy_to_iram(uintptr_t iram_addr, void *buf, size_t size) {
	do_iram_dram_copy(buf, iram_addr, size, 1);
}

void copy_from_iram(void *buf, uintptr_t iram_addr, size_t size) {
	do_iram_dram_copy(buf, iram_addr, size, 0);
}

static void clear_iram(void) {
	memset(g_ff_page, 0xFF, sizeof(g_ff_page));
	for (size_t i = 0; i < IRAM_PAYLOAD_MAX_SIZE; i += sizeof(g_ff_page))
		copy_to_iram(IRAM_PAYLOAD_BASE + i, g_ff_page, sizeof(g_ff_page));
}

static void reboot_to_payload(void) {
	splInitialize();
	clear_iram();
	for (size_t i = 0; i < IRAM_PAYLOAD_MAX_SIZE; i += 0x1000)
		copy_to_iram(IRAM_PAYLOAD_BASE + i, &g_reboot_payload[i], 0x1000);
	splSetConfig((SplConfigItem)65001, 2);
	splExit();
}

static bool rebootPayloadInternal(const char* payloadPath, bool markUpdaterLaunch) {
	if (!payloadPath || !*payloadPath) return false;
	FILE* file = fopen(payloadPath, "rb");
	if (!file) {
		debug_log_write("Erreur: impossible d'ouvrir le payload %s.\n", payloadPath);
		return false;
	}
	if (fseek(file, 0, SEEK_END) != 0) {
		fclose(file);
		debug_log_write("Erreur: impossible de déterminer la taille du payload %s.\n", payloadPath);
		return false;
	}
	const long payloadSize = ftell(file);
	if (payloadSize <= 0 || (unsigned long)payloadSize > sizeof(g_reboot_payload) || fseek(file, 0, SEEK_SET) != 0) {
		fclose(file);
		debug_log_write("Erreur: taille de payload invalide (%ld octets): %s.\n", payloadSize, payloadPath);
		return false;
	}
	memset(g_reboot_payload, 0, sizeof(g_reboot_payload));
	const size_t bytesRead = fread(g_reboot_payload, 1, (size_t)payloadSize, file);
	fclose(file);
	if (bytesRead != (size_t)payloadSize) {
		debug_log_write("Erreur: lecture incomplète du payload %s (%u/%ld octets).\n",
			payloadPath, (unsigned)bytesRead, payloadSize);
		return false;
	}

	debug_log_write("Redémarrage sur le payload %s (%ld octets).\n", payloadPath, payloadSize);
	if (markUpdaterLaunch)
		create_empty_file("/switch/AIO_LS_pack_Updater/called_via_AIO_LS_pack_Updater");
	reboot_to_payload();
	spsmInitialize();
	socketExit();
	romfsExit();
	consoleExit(&logs_console);
	consoleExit(&menu_console);
	appletUnlockExit();
	if (R_FAILED(appletRequestToReboot()))
		spsmShutdown(true);
	spsmExit();
	return true;
}

bool rebootPayload(const char* payloadPath) {
	return rebootPayloadInternal(payloadPath, false);
}

void rebootAms_rcm() {
	if (!rebootPayloadInternal("romfs:/payload/ams_rcm.bin", true)) {
		printf("\033[0;31m");
		printf(language_vars["lng_error_reboot_to_payload"].c_str());
		printf("\033[0;37m\n");
		consoleUpdate(&logs_console);
	}
}
