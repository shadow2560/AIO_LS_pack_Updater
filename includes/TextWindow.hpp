#ifndef _TEXT_WINDOW_HPP_
#define _TEXT_WINDOW_HPP_

#include <string>
#include <vector>

class TextWindow {
public:
	static bool Show(const std::string& title, const std::string& windowTitle, const std::vector<std::vector<std::string>>& tabs, bool parseHtml = false);
	static int Select(const std::string& title, const std::string& windowTitle, const std::vector<std::string>& choices, const std::string& selectionHelp = "", bool cancelOnB = false);
};

#endif
