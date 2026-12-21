#include <switch.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "TextWindow.hpp"
#include "HtmlParser.hpp"
#include "main_util.h"
#include "hb_translate.hpp"
#include "screenreader/ScreenReader.hpp"
extern PadState pad;


namespace {
	static const u32 FN16_MAGIC = 0x464E3136u;
	static const s32 TEXT_CELL_WIDTH = 16;
	static const s32 TEXT_CELL_HEIGHT = 16;
	static const s32 TEXT_LAYER_Z = 100;

	struct Fn16Header {
		u32 magic;
		u16 version;
		u16 cell_size;
		u32 glyph_count;
		u32 index_offset;
		u32 bitmap_offset;
	} __attribute__((packed));

	struct TextWindowRenderer {
		ConsoleRenderer base;
		Framebuffer framebuffer;
		u16* pixels;
		u32 stride;
		bool initialized;
		Result result;
	};

	static PrintConsole textWindowConsole;
	static TextWindowRenderer textWindowRenderer;

	static const u16 textWindowPalette[] = {
		RGB565_FROM_RGB8(0, 0, 0), RGB565_FROM_RGB8(128, 0, 0),
		RGB565_FROM_RGB8(0, 128, 0), RGB565_FROM_RGB8(128, 128, 0),
		RGB565_FROM_RGB8(0, 0, 128), RGB565_FROM_RGB8(128, 0, 128),
		RGB565_FROM_RGB8(0, 128, 128), RGB565_FROM_RGB8(192, 192, 192),
		RGB565_FROM_RGB8(128, 128, 128), RGB565_FROM_RGB8(255, 0, 0),
		RGB565_FROM_RGB8(0, 255, 0), RGB565_FROM_RGB8(255, 255, 0),
		RGB565_FROM_RGB8(0, 0, 255), RGB565_FROM_RGB8(255, 0, 255),
		RGB565_FROM_RGB8(0, 255, 255), RGB565_FROM_RGB8(255, 255, 255),
		RGB565_FROM_RGB8(0, 0, 0), RGB565_FROM_RGB8(64, 0, 0),
		RGB565_FROM_RGB8(0, 64, 0), RGB565_FROM_RGB8(64, 64, 0),
		RGB565_FROM_RGB8(0, 0, 64), RGB565_FROM_RGB8(64, 0, 64),
		RGB565_FROM_RGB8(0, 64, 64), RGB565_FROM_RGB8(96, 96, 96)
	};

	static TextWindowRenderer* getRenderer(PrintConsole* console) {
		return reinterpret_cast<TextWindowRenderer*>(console->renderer);
	}

	static u16 getForeground(PrintConsole* console) {
		if (console->flags & CONSOLE_FG_CUSTOM)
			return console->fg;
		if (console->flags & CONSOLE_COLOR_FAINT)
			return textWindowPalette[(console->fg & 7) + 16];
		return textWindowPalette[(console->fg & 7) +
			((console->flags & (CONSOLE_COLOR_BOLD | CONSOLE_COLOR_FG_BRIGHT)) ? 8 : 0)];
	}

	static u16 getBackground(PrintConsole* console) {
		if (console->flags & CONSOLE_BG_CUSTOM)
			return console->bg;
		return textWindowPalette[(console->bg & 7) +
			((console->flags & CONSOLE_COLOR_BG_BRIGHT) ? 8 : 0)];
	}

	static bool beginFrame(TextWindowRenderer* renderer) {
		if (renderer->pixels)
			return true;
		renderer->pixels = static_cast<u16*>(framebufferBegin(&renderer->framebuffer, &renderer->stride));
		if (!renderer->pixels) {
			renderer->result = MAKERESULT(Module_Libnx, LibnxError_OutOfMemory);
			return false;
		}
		renderer->stride /= sizeof(u16);
		return true;
	}


	static void rendererDrawChar(PrintConsole* console, int x, int y, int glyph) {
		TextWindowRenderer* renderer = getRenderer(console);
		if (!beginFrame(renderer))
			return;

		const s32 px = x * TEXT_CELL_WIDTH;
		const s32 py = y * TEXT_CELL_HEIGHT;
		const u16 fg = (console->flags & CONSOLE_COLOR_REVERSE) ? getBackground(console) : getForeground(console);
		const u16 bg = (console->flags & CONSOLE_COLOR_REVERSE) ? getForeground(console) : getBackground(console);
		const u32 width = renderer->framebuffer.win->width;
		const u32 height = renderer->framebuffer.win->height;
		if (px < 0 || py < 0 || (u32)px >= width || (u32)py >= height)
			return;

		const u16* glyphRows = NULL;
		if (glyph >= 0 && console->font.gfx) {
			const Fn16Header* header = static_cast<const Fn16Header*>(console->font.gfx);
			if (header->magic == FN16_MAGIC && header->cell_size == 16 && glyph < (s32)header->glyph_count)
				glyphRows = reinterpret_cast<const u16*>(static_cast<const u8*>(console->font.gfx) + header->bitmap_offset) + glyph * 16;
			else if (glyph < console->font.numChars)
				glyphRows = static_cast<const u16*>(console->font.gfx) + glyph * 16;
		}

		for (s32 row = 0; row < TEXT_CELL_HEIGHT && (u32)(py + row) < height; row++) {
			u16* destination = renderer->pixels + (size_t)(py + row) * renderer->stride + px;
			const u16 bits = glyphRows ? glyphRows[row] : 0;
			for (s32 column = 0; column < TEXT_CELL_WIDTH && (u32)(px + column) < width; column++) {
				const bool set = glyphRows && (bits & (0x8000u >> column));
				destination[column] = set ? fg : bg;
			}
		}
	}

	static void rendererScrollWindow(PrintConsole* console) {
		TextWindowRenderer* renderer = getRenderer(console);
		if (!beginFrame(renderer))
			return;
		const u32 x = (u32)(console->windowX - 1) * TEXT_CELL_WIDTH;
		const u32 y = (u32)(console->windowY - 1) * TEXT_CELL_HEIGHT;
		const u32 width = (u32)console->windowWidth * TEXT_CELL_WIDTH;
		const u32 height = (u32)console->windowHeight * TEXT_CELL_HEIGHT;
		if (height <= TEXT_CELL_HEIGHT)
			return;
		for (u32 row = 0; row < height - TEXT_CELL_HEIGHT; row++) {
			u16* destination = renderer->pixels + (size_t)(y + row) * renderer->stride + x;
			u16* source = renderer->pixels + (size_t)(y + row + TEXT_CELL_HEIGHT) * renderer->stride + x;
			memmove(destination, source, width * sizeof(u16));
		}
		const u16 bg = getBackground(console);
		for (u32 row = height - TEXT_CELL_HEIGHT; row < height; row++) {
			u16* destination = renderer->pixels + (size_t)(y + row) * renderer->stride + x;
			for (u32 column = 0; column < width; column++)
				destination[column] = bg;
		}
	}

	static void rendererFlushAndSwap(PrintConsole* console) {
		TextWindowRenderer* renderer = getRenderer(console);
		if (!renderer->initialized)
			return;
		if (!beginFrame(renderer))
			return;
		framebufferEnd(&renderer->framebuffer);
		renderer->pixels = NULL;
		renderer->stride = 0;
	}

	static void rendererDeinit(PrintConsole* console) {
		TextWindowRenderer* renderer = getRenderer(console);
		if (renderer->initialized) {
			if (renderer->pixels)
				rendererFlushAndSwap(console);
			framebufferClose(&renderer->framebuffer);
		}
		renderer->pixels = NULL;
		renderer->stride = 0;
		renderer->initialized = false;
	}

	static const size_t utf8Length(unsigned char first) {
		if (first < 0x80) return 1;
		if ((first & 0xE0) == 0xC0) return 2;
		if ((first & 0xF0) == 0xE0) return 3;
		if ((first & 0xF8) == 0xF0) return 4;
		return 1;
	}

	static void appendWrappedLine(std::vector<std::string>& output, const std::string& line, size_t columns) {
		if (line.empty()) {
			output.push_back("");
			return;
		}
		std::string current;
		size_t characters = 0;
		for (size_t offset = 0; offset < line.size();) {
			const unsigned char value = (unsigned char)line[offset];
			if (value == '\r') {
				offset++;
				continue;
			}
			if (value == '\t') {
				if (characters + 4 > columns && !current.empty()) {
					output.push_back(current);
					current.clear();
					characters = 0;
				}
				const size_t spaces = std::min((size_t)4, columns - characters);
				current.append(spaces, ' ');
				characters += spaces;
				offset++;
				continue;
			}
			const size_t length = std::min(utf8Length(value), line.size() - offset);
			if (characters >= columns) {
				output.push_back(current);
				current.clear();
				characters = 0;
			}
			current.append(line, offset, length);
			characters++;
			offset += length;
		}
		output.push_back(current);
	}


	static std::string clipText(const std::string& text, size_t maxCharacters) {
		size_t offset = 0;
		size_t count = 0;
		while (offset < text.size() && count < maxCharacters) {
			offset += std::min(utf8Length((unsigned char)text[offset]), text.size() - offset);
			count++;
		}
		return text.substr(0, offset);
	}

	struct TextWindowTab {
		std::string title;
		std::vector<std::string> lines;
		std::vector<unsigned char> headingLevels;
	};

	class TextWindowSession {
	public:
		std::string title;
		std::string windowTitle;
		std::vector<TextWindowTab> tabs;
		std::vector<std::string> wrappedLines;
		std::vector<unsigned char> wrappedHeadingLevels;
		ViDisplay* display = NULL;
		ViLayer layer = {};
		NWindow window = {};
		PrintConsole* previousConsole = NULL;
		s32 width = 0;
		s32 height = 0;
		s32 columns = 0;
		s32 rows = 0;
		s32 baseContentRows = 0;
		s32 contentRows = 0;
		s32 contentFirstRow = 5;
		s32 visibleContentFirstRow = 5;
		size_t selectedTab = 0;
		size_t scrollOffset = 0;
		size_t readingLine = 0;
		bool contentHidden = false;
		bool layerCreated = false;
		bool windowCreated = false;
		bool consoleReady = false;
		bool selectionMode = false;
		bool cancelOnB = false;
		std::string selectionHelp;
		size_t selectedItem = 0;
		bool selectionConfirmed = false;
		const char* stage = "start";
		Result result = 0;

		bool initialize() {
			display = nwindowGetDefaultDisplay();
			if (!display)
				return fail(MAKERESULT(Module_Libnx, LibnxError_NotInitialized), "nwindowGetDefaultDisplay");

			stage = "viGetDisplayLogicalResolution";
			result = viGetDisplayLogicalResolution(display, &width, &height);
			if (R_FAILED(result)) return fail(result, stage);
			debug_log_write("TextWindow: logical resolution=%dx%d, cell=%dx%d.\n",
				width, height, TEXT_CELL_WIDTH, TEXT_CELL_HEIGHT);
			if (width < 640 || height < 480 || width / TEXT_CELL_WIDTH < 40 || height / TEXT_CELL_HEIGHT < 30)
				return fail(MAKERESULT(Module_Libnx, LibnxError_BadInput), "logical-resolution-validation");

			columns = width / TEXT_CELL_WIDTH;
			rows = height / TEXT_CELL_HEIGHT;
			contentFirstRow = tabs.size() > 1 ? 8 : 6;
			baseContentRows = rows - (tabs.size() > 1 ? 10 : 8);
			contentRows = baseContentRows;
			visibleContentFirstRow = contentFirstRow;
			if (baseContentRows <= 0)
				return fail(MAKERESULT(Module_Libnx, LibnxError_BadInput), "console-grid-validation");

			stage = "viSetContentVisibility(false)";
			result = viSetContentVisibility(false);
			if (R_FAILED(result)) return fail(result, stage);
			contentHidden = true;

			stage = "viCreateStrayLayer";
			result = viCreateStrayLayer(display, &layer);
			layerCreated = layer.initialized;
			if (R_FAILED(result)) return fail(result, stage);

			stage = "viSetLayerSize";
			result = viSetLayerSize(&layer, width, height);
			if (R_FAILED(result)) return fail(result, stage);
			stage = "viSetLayerPosition";
			result = viSetLayerPosition(&layer, 0.0f, 0.0f);
			if (R_FAILED(result)) return fail(result, stage);
			stage = "viSetLayerScalingMode";
			result = viSetLayerScalingMode(&layer, ViScalingMode_FitToLayer);
			if (R_FAILED(result)) return fail(result, stage);
			stage = "viSetLayerZ";
			result = viSetLayerZ(&layer, TEXT_LAYER_Z);
			if (R_FAILED(result)) return fail(result, stage);

			stage = "nwindowCreateFromLayer";
			result = nwindowCreateFromLayer(&window, &layer);
			if (R_FAILED(result)) return fail(result, stage);
			windowCreated = true;

			stage = "framebufferCreate";
			result = framebufferCreate(&textWindowRenderer.framebuffer, &window,
				width, height, PIXEL_FORMAT_RGB_565, 2);
			if (R_FAILED(result)) return fail(result, stage);
			textWindowRenderer.initialized = true;
			stage = "framebufferMakeLinear";
			result = framebufferMakeLinear(&textWindowRenderer.framebuffer);
			if (R_FAILED(result)) return fail(result, stage);
			textWindowRenderer.pixels = NULL;
			textWindowRenderer.stride = 0;
			textWindowRenderer.result = 0;

			stage = "text-console-initialize";
			initializeConsole();
			if (!consoleReady)
				return fail(textWindowRenderer.result ? textWindowRenderer.result : MAKERESULT(Module_Libnx, LibnxError_OutOfMemory), stage);

			previousConsole = select_console(&textWindowConsole);
			if (!previousConsole)
				previousConsole = &menu_console;
			ScreenReader::RegisterConsole(&textWindowConsole, "TextWindow");
			return true;
		}

		void run() {
			prepareSelectedTab();
			readingLine = scrollOffset;
			render();
			announcePage(true);
			int repeatDelay = 0;
			int repeatCounter = 0;
			u64 pendingTabButton = 0;
			bool pendingTabBlocked = false;
			while (appletMainLoop()) {
				padUpdate(&pad);
				u64 buttonsDown = padGetButtonsDown(&pad);
				const u64 rawButtonsDown = buttonsDown;
				const u64 buttonsHeld = padGetButtons(&pad);
				const u64 buttonsUp = padGetButtonsUp(&pad);
				const bool reviewWasActiveBeforeInput = ScreenReader::IsVirtualReviewActive();
				ScreenReader::HandleInput(&pad, buttonsDown);
				if (pendingTabButton && ScreenReader::IsVirtualReviewActive())
					pendingTabBlocked = true;
				const u64 tabButtons = HidNpadButton_L | HidNpadButton_ZL |
					HidNpadButton_R | HidNpadButton_ZR;
				const u64 rawTabPresses = rawButtonsDown & tabButtons;
				if (rawTabPresses) {
					if (pendingTabButton == 0 && (rawTabPresses & (rawTabPresses - 1)) == 0) {
						pendingTabButton = rawTabPresses;
						pendingTabBlocked = reviewWasActiveBeforeInput || ScreenReader::IsVirtualReviewActive();
					} else {
						pendingTabButton = ~0ULL;
						pendingTabBlocked = true;
					}
				}
				if (pendingTabButton && pendingTabButton != ~0ULL &&
					(rawButtonsDown & ~pendingTabButton)) {
					pendingTabButton = ~0ULL;
					pendingTabBlocked = true;
				}
				if (pendingTabButton == ~0ULL && (buttonsUp & tabButtons)) {
					pendingTabButton = 0;
					pendingTabBlocked = false;
				}
				if (pendingTabButton && (buttonsUp & pendingTabButton)) {
					const u64 released = pendingTabButton;
					pendingTabButton = 0;
					const bool allowTabChange = !pendingTabBlocked && !ScreenReader::IsVirtualReviewActive();
					pendingTabBlocked = false;
					if (allowTabChange && tabs.size() > 1) {
						bool tabChanged = false;
						if ((released & (HidNpadButton_L | HidNpadButton_ZL)) && selectedTab > 0) {
							selectedTab--;
							tabChanged = true;
						} else if ((released & (HidNpadButton_R | HidNpadButton_ZR)) && selectedTab + 1 < tabs.size()) {
							selectedTab++;
							tabChanged = true;
						}
						if (tabChanged) {
							scrollOffset = 0;
							prepareSelectedTab();
							readingLine = scrollOffset;
							render();
							ScreenReader::Speak(tabs[selectedTab].title);
						}
					}
				}
				if (ScreenReader::IsVirtualReviewActive()) {
					svcSleepThread(16000000ULL);
					continue;
				}
				if (buttonsDown & HidNpadButton_B)
					break;

				int directionX = 0;
				int directionY = 0;
				if (buttonsHeld & HidNpadButton_Left) directionX = -1;
				else if (buttonsHeld & HidNpadButton_Right) directionX = 1;
				if (buttonsHeld & HidNpadButton_Up) directionY = -1;
				else if (buttonsHeld & HidNpadButton_Down) directionY = 1;

				const HidAnalogStickState leftStick = padGetStickPos(&pad, 0);
				const HidAnalogStickState rightStick = padGetStickPos(&pad, 1);
				const int stickX = leftStick.x > 16000 || rightStick.x > 16000 ? 1 :
					(leftStick.x < -16000 || rightStick.x < -16000 ? -1 : 0);
				const int stickY = leftStick.y > 16000 || rightStick.y > 16000 ? -1 :
					(leftStick.y < -16000 || rightStick.y < -16000 ? 1 : 0);
				if (!directionX) directionX = stickX;
				if (!directionY) directionY = stickY;
				if (buttonsHeld & tabButtons) {
					directionX = 0;
					directionY = 0;
				}
				if (directionX || directionY) {
					if (repeatDelay > 0) repeatDelay--;
					if (repeatDelay == 0) {
						repeatDelay = repeatCounter == 0 ? 12 : (repeatCounter < 5 ? 5 : 2);
						repeatCounter++;
					} else {
						directionX = 0;
						directionY = 0;
					}
				} else {
					repeatDelay = 0;
					repeatCounter = 0;
				}

				const size_t previousScrollOffset = scrollOffset;
				bool changed = false;
				bool pageChanged = false;
				const bool screenReaderEnabled = ScreenReader::IsEnabled();
				if (directionX < 0) {
					const size_t next = getPreviousPageOffset(scrollOffset);
					changed = next != scrollOffset;
					scrollOffset = next;
					pageChanged = changed;
					if (changed)
						readingLine = scrollOffset;
				} else if (directionX > 0) {
					const size_t next = getNextPageOffset(scrollOffset);
					changed = next != scrollOffset;
					scrollOffset = next;
					pageChanged = changed;
					if (changed)
						readingLine = scrollOffset;
				} else if (directionY < 0) {
					if (screenReaderEnabled) {
						if (readingLine > 0) {
							readingLine--;
							if (readingLine < scrollOffset)
								scrollOffset = readingLine;
							changed = true;
						}
					} else if (scrollOffset > 0) {
						scrollOffset--;
						readingLine = scrollOffset;
						changed = true;
					}
				} else if (directionY > 0) {
					if (screenReaderEnabled) {
						if (readingLine + 1 < wrappedLines.size()) {
							readingLine++;
							while (readingLine >= scrollOffset + (size_t)getContentRowsAtOffset(scrollOffset) &&
								scrollOffset < readingLine)
								scrollOffset++;
							changed = true;
						}
					} else {
						const size_t maximum = getMaximumScrollOffset();
						if (scrollOffset < maximum) {
							scrollOffset++;
							readingLine = scrollOffset;
							changed = true;
						}
					}
				}
				if (changed) {
					if (scrollOffset != previousScrollOffset)
						render();
					if (screenReaderEnabled) {
						if (pageChanged)
							readVisiblePage();
						else
							readCurrentLine();
					}
				}
				if (buttonsDown & HidNpadButton_A)
					readVisiblePage();
				svcSleepThread(16000000ULL);
			}
		}

		int runSelection() {
			selectionMode = true;
			prepareSelectedTab();
			selectedItem = 0;
			scrollOffset = 0;
			render();
			announceSelection(true);
			int repeatDelay = 0;
			int repeatCounter = 0;
			while (appletMainLoop()) {
				padUpdate(&pad);
				u64 buttonsDown = padGetButtonsDown(&pad);
				u64 buttonsHeld = padGetButtons(&pad);
				ScreenReader::HandleInput(&pad, buttonsDown);
				if (ScreenReader::IsVirtualReviewActive()) {
					svcSleepThread(16000000ULL);
					continue;
				}
				if (buttonsDown & HidNpadButton_A) {
					selectionConfirmed = true;
					break;
				}
				if (buttonsDown & HidNpadButton_B) {
					if (!cancelOnB) {
						selectedItem = 0;
						selectionConfirmed = true;
					}
					break;
				}
				int directionX = 0;
				int directionY = 0;
				if (buttonsHeld & HidNpadButton_Left) directionX = -1;
				else if (buttonsHeld & HidNpadButton_Right) directionX = 1;
				if (buttonsHeld & HidNpadButton_Up) directionY = -1;
				else if (buttonsHeld & HidNpadButton_Down) directionY = 1;
				const HidAnalogStickState leftStick = padGetStickPos(&pad, 0);
				const HidAnalogStickState rightStick = padGetStickPos(&pad, 1);
				if (!directionX && (leftStick.x > 16000 || rightStick.x > 16000)) directionX = 1;
				else if (!directionX && (leftStick.x < -16000 || rightStick.x < -16000)) directionX = -1;
				if (!directionY && (leftStick.y > 16000 || rightStick.y > 16000)) directionY = -1;
				else if (!directionY && (leftStick.y < -16000 || rightStick.y < -16000)) directionY = 1;
				if (directionX || directionY) {
					if (repeatDelay > 0) repeatDelay--;
					if (repeatDelay == 0) {
						repeatDelay = repeatCounter == 0 ? 12 : (repeatCounter < 5 ? 5 : 2);
						repeatCounter++;
					} else { directionX = 0; directionY = 0; }
				} else {
					repeatDelay = 0;
					repeatCounter = 0;
				}
				bool selectionChanged = false;
				if (directionX) {
					const size_t next = directionX < 0 ? getPreviousPageOffset(scrollOffset) :
						getNextPageOffset(scrollOffset);
					if (next != scrollOffset) { scrollOffset = next; selectedItem = scrollOffset; selectionChanged = true; }
				} else if (directionY < 0 && selectedItem > 0) {
					selectedItem--; selectionChanged = true;
				} else if (directionY > 0 && selectedItem + 1 < wrappedLines.size()) {
					selectedItem++; selectionChanged = true;
				}
				if (selectionChanged) {
					if (selectedItem < scrollOffset) scrollOffset = selectedItem;
					else {
						while (selectedItem >= scrollOffset + (size_t)getContentRowsAtOffset(scrollOffset) &&
							scrollOffset < selectedItem)
							scrollOffset++;
					}
					render();
					announceSelection();
				}
				svcSleepThread(16000000ULL);
			}
			return selectionConfirmed ? (int)selectedItem : -1;
		}

		void announceSelection(bool includeWindowTitle = false) {
			if (!ScreenReader::IsEnabled() || selectedItem >= wrappedLines.size()) return;
			ScreenReader::SpeakContext(includeWindowTitle ? windowTitle : "", wrappedLines[selectedItem],
				selectionHelp.empty() ? language_vars["lng_firmware_selector_help"] : selectionHelp,
				(int)selectedItem + 1, (int)tabs[0].lines.size(), includeWindowTitle);
		}

		void close() {
			ScreenReader::Interrupt();
			if (ScreenReader::IsVirtualReviewActive())
				ScreenReader::ToggleVirtualReview();
			ScreenReader::UnregisterConsole(&textWindowConsole);
			if (previousConsole)
				select_console(previousConsole);
			if (consoleReady) {
				consoleExit(&textWindowConsole);
				consoleReady = false;
			} else if (textWindowRenderer.initialized) {
				if (textWindowRenderer.pixels)
					rendererFlushAndSwap(&textWindowConsole);
				framebufferClose(&textWindowRenderer.framebuffer);
				textWindowConsole.consoleInitialised = false;
				textWindowRenderer.initialized = false;
			}
			if (windowCreated) {
				nwindowClose(&window);
				windowCreated = false;
			}
			if (layerCreated) {
				Result closeResult = viCloseLayer(&layer);
				if (R_FAILED(closeResult))
					debug_log_write("TextWindow: viCloseLayer failed: 0x%08X.\n", (unsigned)closeResult);
				layerCreated = false;
			}
			if (contentHidden) {
				Result visibilityResult = viSetContentVisibility(true);
				if (R_FAILED(visibilityResult))
					debug_log_write("TextWindow: restoring content visibility failed: 0x%08X.\n", (unsigned)visibilityResult);
				contentHidden = false;
			}
		}

	private:
		bool fail(Result error, const char* failedStage) {
			result = error;
			stage = failedStage;
			debug_log_write("TextWindow: initialization failed at %s, result=0x%08X, module=%u, description=%u.\n",
				stage, (unsigned)result, R_MODULE(result), R_DESCRIPTION(result));
			return false;
		}

		void initializeConsole() {
			textWindowRenderer.base.init = NULL;
			textWindowRenderer.base.deinit = rendererDeinit;
			textWindowRenderer.base.drawChar = rendererDrawChar;
			textWindowRenderer.base.scrollWindow = rendererScrollWindow;
			textWindowRenderer.base.flushAndSwap = rendererFlushAndSwap;
			memset(&textWindowConsole, 0, sizeof(textWindowConsole));
			textWindowConsole.font = consoleGetDefault()->font;
			textWindowConsole.renderer = &textWindowRenderer.base;
			textWindowConsole.consoleWidth = columns;
			textWindowConsole.consoleHeight = rows;
			textWindowConsole.windowX = 1;
			textWindowConsole.windowY = 1;
			textWindowConsole.windowWidth = columns;
			textWindowConsole.windowHeight = rows;
			textWindowConsole.tabSize = 3;
			textWindowConsole.fg = 7;
			textWindowConsole.bg = RGB565_FROM_RGB8(18, 27, 43);
			textWindowConsole.flags = CONSOLE_BG_CUSTOM;
			textWindowConsole.baseBg = textWindowConsole.bg;
			textWindowConsole.baseBgCustom = true;
			textWindowConsole.consoleInitialised = true;
			consoleReady = true;
			if (!consoleEnableTextBuffer(&textWindowConsole)) {
				consoleReady = false;
				return;
			}
			consoleConfigureTextBufferHistory(&textWindowConsole, false, CONSOLE_TEXT_HISTORY_DEFAULT_LINES);
		}

		void prepareSelectedTab() {
			wrappedLines.clear();
			wrappedHeadingLevels.clear();
			for (size_t i = 0; i < tabs[selectedTab].lines.size(); i++) {
				if (selectionMode) {
					wrappedLines.push_back(clipText(tabs[selectedTab].lines[i], (size_t)columns));
					wrappedHeadingLevels.push_back(0);
					continue;
				}
				std::vector<std::string> wrapped;
				appendWrappedLine(wrapped, tabs[selectedTab].lines[i], (size_t)columns);
				for (size_t j = 0; j < wrapped.size(); j++) {
					wrappedLines.push_back(wrapped[j]);
					wrappedHeadingLevels.push_back(i < tabs[selectedTab].headingLevels.size() ? tabs[selectedTab].headingLevels[i] : 0);
				}
			}
			if (wrappedLines.empty()) {
				wrappedLines.push_back(language_vars["lng_textwindow_empty"]);
				wrappedHeadingLevels.push_back(0);
			}
			scrollOffset = std::min(scrollOffset, getMaximumScrollOffset());
			updateViewport();
		}

		size_t getMaximumScrollOffset() const {
			const size_t minimumLastPageRows = baseContentRows > 1 ? (size_t)baseContentRows - 1 : 1;
			return wrappedLines.size() > (size_t)baseContentRows ?
				wrappedLines.size() - minimumLastPageRows : 0;
		}

		s32 getContentRowsAtOffset(size_t offset) const {
			const bool hasPrevious = offset > 0;
			s32 availableRows = baseContentRows - (hasPrevious ? 1 : 0);
			if (availableRows < 1)
				availableRows = 1;
			const bool hasNext = wrappedLines.size() > offset + (size_t)availableRows;
			if (hasNext && availableRows > 1)
				availableRows--;
			return availableRows;
		}

		void updateViewport() {
			contentRows = getContentRowsAtOffset(scrollOffset);
			visibleContentFirstRow = contentFirstRow + (scrollOffset > 0 ? 1 : 0);
		}

		size_t getPreviousPageOffset(size_t currentOffset) const {
			if (currentOffset == 0)
				return 0;
			size_t pageOffset = 0;
			size_t previousPageOffset = 0;
			while (pageOffset < currentOffset) {
				const size_t nextPageOffset = pageOffset + (size_t)getContentRowsAtOffset(pageOffset);
				if (nextPageOffset == currentOffset)
					return pageOffset;
				if (nextPageOffset > currentOffset || nextPageOffset <= pageOffset)
					break;
				previousPageOffset = pageOffset;
				pageOffset = nextPageOffset;
			}
			return previousPageOffset;
		}

		size_t getNextPageOffset(size_t currentOffset) const {
			const size_t nextPageOffset = currentOffset + (size_t)getContentRowsAtOffset(currentOffset);
			return nextPageOffset < wrappedLines.size() ? nextPageOffset : currentOffset;
		}

		void renderTabBar() {
			const size_t maximum = (size_t)columns;
			size_t used = 0;
			printf("\x1b[6;1H\x1b[36m");
			if (selectedTab > 0) {
				printf("< ");
				used = 2;
			}
			const std::string active = " " + clipText(tabs[selectedTab].title, maximum > used + 2 ? maximum - used - 2 : 0) + " ";
			if (used + active.size() <= maximum) {
				printf("\x1b[1;36;7m%s\x1b[0m\x1b[36m", active.c_str());
				used += active.size();
			}
			for (size_t i = selectedTab + 1; i < tabs.size() && used < maximum; i++) {
				const std::string item = "  " + clipText(tabs[i].title, maximum - used > 2 ? maximum - used - 2 : 0);
				if (item.size() > maximum - used) {
					printf("  >");
					break;
				}
				printf("%s", item.c_str());
				used += item.size();
			}
			printf("\x1b[0m");
		}

		void render() {
			updateViewport();
			select_console(&textWindowConsole);
			consoleClear();
			printf("\x1b[0m\x1b[1;1H\x1b[1;36m%s\x1b[0m", clipText(title, (size_t)columns).c_str());
			printf("\x1b[3;1H\x1b[1;37m%s\x1b[0m", clipText(windowTitle, (size_t)columns).c_str());
			if (tabs.size() > 1) {
				renderTabBar();
				printf("\x1b[7;1H\x1b[90m%.*s\x1b[0m", columns, "------------------------------------------------------------------------------------------------------------------------");
			} else {
				printf("\x1b[5;1H\x1b[90m%.*s\x1b[0m", columns, "------------------------------------------------------------------------------------------------------------------------");
			}
			const bool hasPreviousContent = scrollOffset > 0;
			const bool hasNextContent = scrollOffset + (size_t)contentRows < wrappedLines.size();
			/* Markers occupy dedicated rows inside the viewport, never the text
			 * rows themselves. Normal page reads exclude them; virtual review may
			 * still encounter the indicators. */
			if (hasPreviousContent)
				printf("\x1b[%d;%dH\x1b[2K\x1b[36m^\x1b[90m",
					contentFirstRow, columns > 1 ? (columns + 1) / 2 : 1);
			for (s32 row = 0; row < contentRows; row++) {
				printf("\x1b[%d;1H\x1b[37m", visibleContentFirstRow + row);
				const size_t lineIndex = scrollOffset + (size_t)row;
				if (lineIndex < wrappedLines.size()) {
					const unsigned char level = lineIndex < wrappedHeadingLevels.size() ? wrappedHeadingLevels[lineIndex] : 0;
					static const char* headingColors[] = {"37", "1;33", "1;36", "1;32", "1;35", "1;34", "1;37"};
					if (selectionMode && lineIndex == selectedItem) printf("\x1b[31m%s\x1b[0m", wrappedLines[lineIndex].c_str());
					else if (level > 0 && level <= 6) printf("\x1b[%sm%s\x1b[0m", headingColors[level], wrappedLines[lineIndex].c_str());
					else printf("%s", wrappedLines[lineIndex].c_str());
				}
			}
			if (hasNextContent)
				printf("\x1b[%d;%dH\x1b[2K\x1b[36mv\x1b[90m",
					visibleContentFirstRow + contentRows, columns > 1 ? (columns + 1) / 2 : 1);
			printf("\x1b[%d;1H\x1b[90m%.*s\x1b[0m", rows - 2, columns,
				"------------------------------------------------------------------------------------------------------------------------");
			if (selectionMode) {
				char position[128];
				snprintf(position, sizeof(position), language_vars["lng_textwindow_position"].c_str(),
					(unsigned long long)(selectedItem + 1), (unsigned long long)wrappedLines.size());
				printf("\x1b[%d;1H\x1b[36m%s\x1b[0m", rows - 1, clipText(position, (size_t)columns).c_str());
			} else {
				printf("\x1b[%d;1H\x1b[33m%s\x1b[0m", rows - 1,
					clipText(language_vars["lng_textwindow_help_tabs"], (size_t)columns).c_str());
			}
			printf("\x1b[%d;1H\x1b[33m%s\x1b[0m", rows,
				clipText(selectionMode ? (selectionHelp.empty() ? language_vars["lng_firmware_selector_help"] : selectionHelp) : language_vars["lng_textwindow_help_scroll"], (size_t)columns).c_str());
			consoleUpdate(&textWindowConsole);
		}

		std::string navigationHelp() const {
			if (tabs.size() > 1)
				return language_vars["lng_textwindow_help_tabs"] + ". " + language_vars["lng_textwindow_help_scroll"];
			return language_vars["lng_textwindow_help_scroll"];
		}

		void readVisiblePage() {
			ScreenReader::ReadConsole(&textWindowConsole,
				visibleContentFirstRow - 1,
				visibleContentFirstRow + contentRows - 2,
				"", "", false, false);
		}

		void readCurrentLine() {
			if (readingLine >= wrappedLines.size()) return;
			std::string text = wrappedLines[readingLine];
			ScreenReader::Speak(text);
		}

		void announcePage(bool readContent) {
			std::string context = windowTitle + ". " + tabs[selectedTab].title;
			ScreenReader::SpeakContext("", context, "", -1, -1, true);
			if (readContent)
				readVisiblePage();
		}

	};
}

bool TextWindow::Show(const std::string& title, const std::string& windowTitle, const std::vector<std::vector<std::string>>& sourceTabs, bool parseHtml) {
	if (sourceTabs.empty())
		return false;

	TextWindowSession session;
	session.title = title;
	session.windowTitle = windowTitle;
	session.tabs.reserve(sourceTabs.size());
	for (size_t i = 0; i < sourceTabs.size(); i++) {
		TextWindowTab tab;
		size_t contentStart = 0;
		if (sourceTabs.size() == 1) {
			tab.title = title;
		} else if (sourceTabs[i].empty()) {
			tab.title = language_vars["lng_textwindow_tab_default"] + " " + std::to_string(i + 1);
		} else {
			tab.title = sourceTabs[i][0];
			contentStart = 1;
		}
		if (parseHtml) {
			std::string html;
			for (size_t j = contentStart; j < sourceTabs[i].size(); j++) {
				if (!html.empty()) html += "\n";
				html += sourceTabs[i][j];
			}
			const std::vector<HtmlParsedLine> parsed = HtmlParser::Parse(html);
			for (const HtmlParsedLine& line : parsed) {
				tab.lines.push_back(line.text);
				tab.headingLevels.push_back(line.heading);
			}
		} else if (contentStart < sourceTabs[i].size()) {
			tab.lines.assign(sourceTabs[i].begin() + contentStart, sourceTabs[i].end());
		}
		session.tabs.push_back(tab);
	}

	if (!session.initialize()) {
		ScreenReader::Speak(language_vars["lng_textwindow_init_error"]);
		session.close();
		return false;
	}

	debug_log_write("TextWindow: opened, display_id=%llu, layer_id=%llu, logical_resolution=%dx%d, tabs=%d.\n",
		(unsigned long long)session.display->display_id,
		(unsigned long long)session.layer.layer_id, session.width, session.height,
		(int)session.tabs.size());
	session.run();
	session.close();
	debug_log_write("TextWindow: closed and underlying application content restored.\n");
	return true;
}

int TextWindow::Select(const std::string& title, const std::string& windowTitle, const std::vector<std::string>& choices, const std::string& selectionHelp, bool cancelOnB) {
	if (choices.empty()) return -1;
	TextWindowSession session;
	session.title = title;
	session.windowTitle = windowTitle;
	session.selectionMode = true;
	session.selectionHelp = selectionHelp;
	session.cancelOnB = cancelOnB;
	TextWindowTab tab;
	tab.title = title;
	tab.lines = choices;
	session.tabs.push_back(tab);
	if (!session.initialize()) {
		ScreenReader::Speak(language_vars["lng_textwindow_init_error"]);
		session.close();
		return -1;
	}
	debug_log_write("TextWindow selector: opened, choices=%d.\n", (int)choices.size());
	int result = session.runSelection();
	session.close();
	debug_log_write("TextWindow selector: closed, selected=%d.\n", result);
	return result;
}

