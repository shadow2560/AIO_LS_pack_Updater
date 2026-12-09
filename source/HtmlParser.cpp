#include "HtmlParser.hpp"
#include <cctype>
#include <cstring>
#include <cstdlib>

namespace {
	static std::string lower(const std::string& value) {
		std::string result(value);
		for (size_t i = 0; i < result.size(); i++) result[i] = (char)tolower((unsigned char)result[i]);
		return result;
	}

	static void decodeEntities(std::string& text) {
		struct Entity { const char* source; const char* target; };
		static const Entity entities[] = {
			{"&nbsp;", "\001"}, {"&lt;", "<"}, {"&gt;", ">"}, {"&amp;", "&"},
			{"&quot;", "\""}, {"&#39;", "'"}, {"&apos;", "'"}
		};
		for (const Entity& entity : entities) {
			size_t position = 0;
			while ((position = text.find(entity.source, position)) != std::string::npos) {
				text.replace(position, strlen(entity.source), entity.target);
				position += strlen(entity.target);
			}
		}
	}
}

std::vector<HtmlParsedLine> HtmlParser::Parse(const std::string& html) {
	std::vector<HtmlParsedLine> output;
	std::string line;
	unsigned char heading = 0;
	int blockDepth = 0;
	int listDepth = 0;
	bool inListItem = false;
	bool lineStarted = false;
	auto flush = [&]() {
		if (lineStarted || !line.empty()) {
			while (!line.empty() && (line.back() == ' ' || line.back() == '\t'))
				line.pop_back();
			output.push_back({line, heading});
			line.clear();
			lineStarted = false;
			heading = 0;
		}
	};
	auto append = [&](const std::string& value) {
		if (!blockDepth) return;
		if (!lineStarted && listDepth > 0 && inListItem) {
			line.append((size_t)(listDepth - 1) * 2, ' ');
			line += "- ";
			lineStarted = true;
		}
		line += value;
		if (!value.empty()) lineStarted = true;
	};

	for (size_t i = 0; i < html.size();) {
		if (html[i] == '<') {
			size_t end = html.find('>', i + 1);
			if (end == std::string::npos) break;
			std::string tag = html.substr(i + 1, end - i - 1);
			size_t trim = tag.find_first_not_of(" \t\r\n/");
			bool closing = !tag.empty() && tag[0] == '/';
			if (trim == std::string::npos) { i = end + 1; continue; }
			if (closing) trim = tag.find_first_not_of(" \t\r\n/", 1);
			size_t nameEnd = tag.find_first_of(" \t\r\n/", trim);
			std::string name = lower(tag.substr(trim, nameEnd == std::string::npos ? std::string::npos : nameEnd - trim));
			if (name.size() == 2 && name[0] == 'h' && name[1] >= '1' && name[1] <= '6') {
				if (closing) { flush(); if (blockDepth > 0) blockDepth--; }
				else { flush(); if (!output.empty() && !output.back().text.empty()) output.push_back({"", 0}); blockDepth++; heading = (unsigned char)(name[1] - '0'); }
			} else if (name == "p") {
				if (closing) { flush(); if (blockDepth > 0) blockDepth--; } else { flush(); if (!output.empty() && !output.back().text.empty()) output.push_back({"", 0}); blockDepth++; }
			} else if (name == "ul") {
				if (closing) { flush(); if (listDepth > 0) listDepth--; if (blockDepth > 0) blockDepth--; }
				else { flush(); listDepth++; blockDepth++; inListItem = false; }
			} else if (name == "li") {
				if (closing) { flush(); inListItem = false; if (blockDepth > 0) blockDepth--; }
				else { flush(); blockDepth++; inListItem = true; }
			} else if (name == "br") { if (lineStarted) flush(); else if (output.empty() || !output.back().text.empty()) output.push_back({"", 0}); }
			i = end + 1;
			continue;
		}
		if (blockDepth > 0) {
			size_t end = html.find('<', i);
			std::string text = html.substr(i, end == std::string::npos ? std::string::npos : end - i);
			decodeEntities(text);
			/* Ignore indentation/newlines between HTML block elements. */
			bool whitespaceOnly = true;
			for (size_t j = 0; j < text.size(); j++) {
				if (text[j] != ' ' && text[j] != '\t' && text[j] != '\r' && text[j] != '\n') {
					whitespaceOnly = false;
					break;
				}
			}
			if (whitespaceOnly && !lineStarted) {
				i = end == std::string::npos ? html.size() : end;
				continue;
			}
			for (size_t j = 0; j < text.size(); j++) {
				if (text[j] == '\001') {
					flush();
					if (output.empty() || !output.back().text.empty()) output.push_back({"", 0});
					heading = 0;
				} else if (text[j] == '\n' || text[j] == '\r') {
					/* Source formatting whitespace must not split list items. */
					if (listDepth == 0) flush();
				} 
				else append(std::string(1, text[j]));
			}
			i = end == std::string::npos ? html.size() : end;
		} else i++;
	}
	flush();
	return output;
}
