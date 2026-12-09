#ifndef _HTML_PARSER_HPP_
#define _HTML_PARSER_HPP_

#include <string>
#include <vector>

struct HtmlParsedLine {
	std::string text;
	unsigned char heading;
};

class HtmlParser {
public:
	static std::vector<HtmlParsedLine> Parse(const std::string& html);
};

#endif
