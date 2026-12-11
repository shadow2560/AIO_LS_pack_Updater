#ifndef _FIRMWARE_MANAGER_HPP_
#define _FIRMWARE_MANAGER_HPP_

#include <string>

struct FirmwareChoice {
	std::string name;
	std::string url;
	std::string sha256;
};

enum FirmwareSelectionResult {
	FirmwareSelectionError = -1,
	FirmwareSelectionPack = 0,
	FirmwareSelectionExternal = 1
};

FirmwareSelectionResult select_external_firmware(FirmwareChoice& choice);
bool prepare_external_firmware(const FirmwareChoice& choice, std::string& firmwarePath);

#endif
