#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <switch.h>

#include "main_util.h"
#include "web_launch.h"

static void web_log_result(const char *stage, Result rc)
{
	debug_log_write("[WEB] %s: rc=0x%08X (%s).\n",
		stage, (unsigned int)rc, R_SUCCEEDED(rc) ? "success" : "failure");
}

static void web_log_reply_tlvs(const WebCommonReply *reply)
{
	const WebArgHeader *header;
	size_t offset;
	u16 i;

	if (!reply->type) {
		debug_log_write("[WEB] Reply uses WebCommonReturnValue, not TLV storage.\n");
		return;
	}

	header = (const WebArgHeader*)reply->storage.data;
	debug_log_write("[WEB] Reply TLV header: entries=%d, shimKind=%d.\n",
		(int)header->total_entries, (int)header->shimKind);

	offset = sizeof(WebArgHeader);
	for (i = 0; i < header->total_entries; i++) {
		const WebArgTLV *tlv;
		if (offset + sizeof(WebArgTLV) > sizeof(reply->storage.data)) {
			debug_log_write("[WEB] Reply TLV parsing stopped: header exceeds storage.\n");
			break;
		}

		tlv = (const WebArgTLV*)&reply->storage.data[offset];
		if (offset + sizeof(WebArgTLV) + tlv->size > sizeof(reply->storage.data)) {
			debug_log_write("[WEB] Reply TLV parsing stopped: entry exceeds storage.\n");
			break;
		}

		debug_log_write("[WEB] Reply TLV[%d]: type=0x%04X, size=%d",
			(int)i, (unsigned int)tlv->type, (int)tlv->size);
		if (tlv->type == WebReplyType_ExitReason && tlv->size == sizeof(u32)) {
			u32 value;
			memcpy(&value, &reply->storage.data[offset + sizeof(WebArgTLV)], sizeof(value));
			debug_log_write(", exitReason=0x%08X (%d)", (unsigned int)value, (int)value);
		}
		debug_log_write(".\n");
		offset += sizeof(WebArgTLV) + tlv->size;
	}
}

void showError(char* errorText1, char* errorText2, Result outrc)
{
	AppletHolder err;
	AppletStorage errStor;
	LibAppletArgs errArgs;

	appletCreateLibraryApplet(&err, AppletId_LibraryAppletError, LibAppletMode_AllForeground);
	libappletArgsCreate(&errArgs, 1);
	libappletArgsPush(&errArgs, &err);
	appletCreateStorage(&errStor, 4120);
	u8 args[4120] = {0};
	args[0] = 1;

	u64 e = (((outrc & 0x1ffu) + 2000) | (((outrc >> 9) & 0x1fff & 0x1fffll) << 32));
	*(u64*)&args[8] = e;
	strcpy((char*) &args[24], errorText1);
	strcpy((char*) &args[2072], errorText2);
	appletStorageWrite(&errStor, 0, args, 4120);
	appletHolderPushInData(&err, &errStor);

	appletHolderStart(&err);
	appletHolderJoin(&err);
	exit(1);
}

void web_launch(const char* url) {
	Result rc=0;
	nsvmInitialize();
	pminfoInitialize();

	bool nagOn;
	nsvmNeedsUpdateVulnerability(&nagOn);
	if(nagOn) {
		s32 pCount;
		u64 pids[100];
		u64 cId;
		u32 i = 0;
		bool isPatched = false;
		svcGetProcessList(&pCount, pids, 100);
		while (i <= pCount-1) {
			pminfoGetProgramId(&cId, pids[i]);
			if(cId == 0x00FF747765616BFF || cId == 0x01FF415446660000) {
				// printf(CONSOLE_GREEN "Supernag enabled, but patched via switch-sys-tweak!\n");
				isPatched = true;
				break;
			}
			i++;
		}
		if(!isPatched) {
			debug_log_write("[WEB] Launch blocked: supernag is active and no supported patch process was detected.\n");
			showError("Error: Nag active, check more details", "Browser won't launch if supernag is active\n\nUse gagorder or switch-sys-tweak (the latter is bundled with BrowseNX) to disable supernag.", 0);
		}
	}

	pminfoExit();
	nsvmExit();

	if(!isApplet()) { // Running as a title
		WebCommonConfig conf;
		WebCommonReply out = {0};

		debug_log_write("[WEB] Launch requested. URL: %s\n", url ? url : "(null)");
		rc = webPageCreate(&conf, url);
		web_log_result("webPageCreate", rc);
		if (R_FAILED(rc)) {
			showError("Error starting Browser\nLookup error code for more info", "", rc);
		}
		debug_log_write("[WEB] System version: 0x%08X, WebApplet config version: 0x%08X.\n", (unsigned int)hosversionGet(), (unsigned int)conf.version);

		rc = webConfigSetJsExtension(&conf, true);
		web_log_result("webConfigSetJsExtension(true)", rc);

		rc = webConfigSetPageCache(&conf, true);
		web_log_result("webConfigSetPageCache(true)", rc);

		rc = webConfigSetWhitelist(&conf, ".*");
		web_log_result("webConfigSetWhitelist(.*)", rc);

		debug_log_write("[WEB] Calling webConfigShow; waiting for WebApplet to return.\n");
		rc = webConfigShow(&conf, &out);
		web_log_result("webConfigShow", rc);
		if (R_FAILED(rc)) {
			showError("Error starting Browser\nLookup error code for more info", "", rc);
		}

		debug_log_write("[WEB] WebApplet returned. reply.type=%d, reply.shimKind=%d.\n",
			(int)out.type, (int)out.shimKind);
		web_log_reply_tlvs(&out);
		WebExitReason exit_reason;
		Result reply_rc = webReplyGetExitReason(&out, &exit_reason);
		web_log_result("webReplyGetExitReason", reply_rc);
		if (R_SUCCEEDED(reply_rc)) {
			debug_log_write("[WEB] WebApplet exit reason: 0x%08X (%d).\n", (unsigned int)exit_reason, (int)exit_reason);
			if (exit_reason == WebExitReason_ErrorDialog)
				debug_log_write("[WEB] WebApplet reports ErrorDialog: an error was displayed by the system browser.\n");
			else if (exit_reason == (WebExitReason)0xA)
				debug_log_write("[WEB] WebApplet returned undocumented exit reason 0x0000000A; this is not WebExitReason_ErrorDialog in the bundled libnx headers.\n");
		} else {
			debug_log_write("[WEB] Unable to decode WebApplet exit reason from reply.\n");
		}

		/* Capture LastUrl even for undocumented exit reasons. The browser may
		 * still provide useful navigation context in this reply field. */
		{
			char last_url[0x1000];
			size_t last_url_size = 0;
			Result last_url_rc = webReplyGetLastUrl(&out, last_url, sizeof(last_url), &last_url_size);
			web_log_result("webReplyGetLastUrl", last_url_rc);
			if (R_SUCCEEDED(last_url_rc)) {
				debug_log_write("[WEB] Reply LastUrl size=%d, value=%s.\n",
					(int)last_url_size, last_url[0] ? last_url : "(empty)");
			}
		}
	} else { // Running under applet
		debug_log_write("[WEB] Launch refused: homebrew is running in applet mode.\n");
		showError("Running in applet mode\nPlease launch hbmenu by holding R on an APP (e.g. a game) NOT an applet (e.g. Gallery)", "", 0);
	}
}
