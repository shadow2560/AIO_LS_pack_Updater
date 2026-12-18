#ifndef _PAYLOAD_MANAGER_HPP_
#define _PAYLOAD_MANAGER_HPP_

#include <string>

enum PayloadSelectionResult {
	PayloadSelectionError = -2,
	PayloadSelectionEmpty = -3,
	PayloadSelectionCancelled = -1,
	PayloadSelectionSelected = 0
};

PayloadSelectionResult select_payload(std::string& payloadPath);

#endif
