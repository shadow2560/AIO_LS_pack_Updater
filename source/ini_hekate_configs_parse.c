#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <switch.h>

#include "ini_hekate_configs_parse.h"
#include "getdelim.h"

void stripLeadingTrailingSpaces(char* str) {
	if (str == NULL)
		return;

	char* start = str;
	while (*start && isspace((unsigned char)*start))
		++start;

	size_t len = strlen(start);
	if (len == 0) {
		str[0] = '\0';
		return;
	}
	char* end = start + len - 1;
	while (end > start && isspace((unsigned char)*end))
		--end;

	*(end + 1) = '\0';

	if (start != str)
		memmove(str, start, len + 1);
}

static bool parseKeyValue(const char* line, char** key, char** value) {
	*key = NULL;
	*value = NULL;
	char* keyValueSeparator = strchr(line, '=');
	if (keyValueSeparator != NULL) {
		const size_t keyLength = (size_t)(keyValueSeparator - line);
		*key = malloc(keyLength + 1);
		if (!*key)
			return false;
		memcpy(*key, line, keyLength);
		(*key)[keyLength] = '\0';
		*value = strdup(keyValueSeparator + 1);
		if (!*value) {
			free(*key);
			*key = NULL;
			return false;
		}
		stripLeadingTrailingSpaces(*key);
		stripLeadingTrailingSpaces(*value);
	} else {
		return true;
	}
	return true;
}

static bool parse_ini_stream(FILE* file, const char* sourceName, IniData* iniData, bool is_main_config) {
	if (!file || !sourceName || !iniData)
		return false;
	const size_t initialSectionCount = iniData->numSections;

	char* line = NULL;
	size_t line_size = 0;
	Section* currentSection = NULL; // Track the current section

	// Comment line that starts with a specific character
	const char* comment_start_chars = "#;";

	Commentary commentaries[] = {
		{'{', '}'},
		{'/', '*'}
	};
	size_t num_commentaries = sizeof(commentaries) / sizeof(commentaries[0]);

	// Comment lines that contain a specific character and the rest of the line is a comment
	const char* comment_char_list = "#";

	int lineCount = 0;
	bool allocationFailed = false;

	size_t len;
	while (1) {
		errno = 0;
		const ssize_t line_result = getline(&line, &line_size, file);
		if (line_result < 0) {
			if (errno == ENOMEM || ferror(file))
				allocationFailed = true;
			break;
		}
		len = strlen(line);
		while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
			line[--len] = '\0';
		stripLeadingTrailingSpaces(line); // Strip leading and trailing spaces
		len = strlen(line);

lineCount++;

		// Skip blank lines
		if (strlen(line) == 0) {
			continue;
		}

		// Skip blank lines or lines consisting only of newline characters or carriage return characters
		int isBlankLine = 1;
		for (size_t i = 0; i < strlen(line); i++) {
			if (line[i] != '\n' && line[i] != '\r') {
				isBlankLine = 0;
				break;
			}
		}
		if (isBlankLine) {
			continue;
		}

		// Skip comment lines
		if (comment_start_chars != NULL && strchr(comment_start_chars, line[0]) != NULL) {
			continue;
		}

		// Check if it's a comment line that starts and ends with specific characters
		int isCommentary = 0;
		if (comment_char_list != NULL) {
			for (size_t i = 0; i < num_commentaries; i++) {
				if (line[0] == commentaries[i].start && line[len - 1] == commentaries[i].end) {
					isCommentary = 1;
					break;
				}
			}
		}

		if (isCommentary) {
			continue;
		}

		// Check if it's a comment line that contains a specific character and the rest of the line is a comment
		int isCommentCharList = 0;
		if (comment_char_list != NULL) {
			for (size_t i = 0; i < strlen(comment_char_list); i++) {
				if (strchr(line, comment_char_list[i]) != NULL) {
					isCommentCharList = 1;
					break;
				}
			}
		}

		// Strip leading spaces and tabulations for the line before the commentary character
		if (isCommentCharList) {
			char* commentCharPosition = strchr(line, comment_char_list[0]);
			if (commentCharPosition != NULL) {
				*commentCharPosition = '\0';  // Terminate the line before the commentary character
				stripLeadingTrailingSpaces(line);  // Strip leading and trailing spaces
				len = strlen(line);
			}
		}

		// Skip blank lines
		if (strlen(line) == 0) {
			continue;
		}

		// Skip blank lines or lines consisting only of newline characters or carriage return characters
		isBlankLine = 1;
		for (size_t i = 0; i < strlen(line); i++) {
			if (line[i] != '\n' && line[i] != '\r') {
				isBlankLine = 0;
				break;
			}
		}
		if (isBlankLine) {
			continue;
		}

		if (line[0] == '[') {
			// New section
			char* sectionNameStart = line + 1; // Skip the '['
			char* sectionNameEnd = strchr(sectionNameStart, ']');
			if (sectionNameEnd != NULL) {
				*sectionNameEnd = '\0'; // Terminate the section name
				char* sectionName = strdup(sectionNameStart);
				char* sectionFile = strdup(sourceName);
				Section* newSections = NULL;
				if (sectionName && sectionFile && iniData->numSections < (size_t)-1 / sizeof(Section))
					newSections = realloc(iniData->sections, (iniData->numSections + 1) * sizeof(Section));
				if (!sectionName || !sectionFile || !newSections) {
					free(sectionName);
					free(sectionFile);
					allocationFailed = true;
					break;
				}
				iniData->sections = newSections;
				currentSection = &iniData->sections[iniData->numSections];
				currentSection->section = sectionName;
				currentSection->keyValues = NULL;
				currentSection->lineNumber = lineCount;
				currentSection->numKeyValues = 0;
				currentSection->is_main_config = is_main_config;
				currentSection->filePath = sectionFile;
				
				iniData->numSections++;
			}
		} else {
			// Key-value pair
			if (currentSection != NULL) {
				char* key;
				char* value;
				if (!parseKeyValue(line, &key, &value)) {
					allocationFailed = true;
					break;
				}
				if (!key || !value)
					continue;
				KeyValue* newKeyValues = NULL;
				if (currentSection->numKeyValues < (size_t)-1 / sizeof(KeyValue))
					newKeyValues = realloc(currentSection->keyValues,
						(currentSection->numKeyValues + 1) * sizeof(KeyValue));
				if (!newKeyValues) {
					free(key);
					free(value);
					allocationFailed = true;
					break;
				}
				currentSection->keyValues = newKeyValues;
				KeyValue* keyValue = &currentSection->keyValues[currentSection->numKeyValues];
				keyValue->key = key;
				keyValue->value = value;
				keyValue->lineNumber = lineCount;
				currentSection->numKeyValues++;
			}
		}

	}

	free(line);
	if (allocationFailed) {
		while (iniData->numSections > initialSectionCount) {
			Section* section = &iniData->sections[--iniData->numSections];
			free(section->section);
			for (size_t i = 0; i < section->numKeyValues; i++) {
				free(section->keyValues[i].key);
				free(section->keyValues[i].value);
			}
			free(section->keyValues);
			free(section->filePath);
		}
	}

	return !allocationFailed;
}

bool parseIniFile(const char* fileName, IniData* iniData, bool is_main_config) {
	if (!fileName || !iniData)
		return false;
	FILE* file = fopen(fileName, "r");
	if (!file)
		return false;
	const bool result = parse_ini_stream(file, fileName, iniData, is_main_config);
	fclose(file);
	return result;
}

bool parseIniBuffer(const char* buffer, size_t bufferSize, const char* sourceName, IniData* iniData, bool is_main_config) {
	if (!buffer || !bufferSize || !sourceName || !iniData)
		return false;
	FILE* file = fmemopen((void*)buffer, bufferSize, "r");
	if (!file)
		return false;
	const bool result = parse_ini_stream(file, sourceName, iniData, is_main_config);
	if (fclose(file) != 0)
		return false;
	return result;
}

void removeSection(IniData* iniData, size_t sectionIndex) {
	if (iniData == NULL || sectionIndex >= iniData->numSections)
		return;

	Section* section = &iniData->sections[sectionIndex];
	free(section->section);

	for (size_t i = 0; i < section->numKeyValues; i++) {
		KeyValue* keyValue = &section->keyValues[i];
		free(keyValue->key);
		free(keyValue->value);
	}

	free(section->keyValues);
	free(section->filePath);

	// Shift remaining sections
	for (size_t i = sectionIndex + 1; i < iniData->numSections; i++) {
		iniData->sections[i - 1] = iniData->sections[i];
	}

	iniData->numSections--;
	if (iniData->numSections == 0) {
		free(iniData->sections);
		iniData->sections = NULL;
	} else {
		Section* smallerSections = realloc(iniData->sections, iniData->numSections * sizeof(Section));
		if (smallerSections)
			iniData->sections = smallerSections;
	}
}

void removeKeyInSection(IniData* iniData, size_t sectionIndex, size_t keyIndex) {
	if (iniData == NULL || sectionIndex >= iniData->numSections)
		return;

	Section* section = &iniData->sections[sectionIndex];
	if (keyIndex >= section->numKeyValues)
		return;

	KeyValue* keyValue = &section->keyValues[keyIndex];
	free(keyValue->key);
	free(keyValue->value);

	// Shift remaining keys
	for (size_t i = keyIndex + 1; i < section->numKeyValues; i++) {
		section->keyValues[i - 1] = section->keyValues[i];
	}

	section->numKeyValues--;
	if (section->numKeyValues == 0) {
		free(section->keyValues);
		section->keyValues = NULL;
	} else {
		KeyValue* smallerKeyValues = realloc(section->keyValues, section->numKeyValues * sizeof(KeyValue));
		if (smallerKeyValues)
			section->keyValues = smallerKeyValues;
	}
}

void freeIniData(IniData* iniData) {
	if (iniData == NULL)
		return;

	for (size_t i = 0; i < iniData->numSections; i++) {
		Section* section = &(iniData->sections[i]);
		free(section->section);
		for (size_t j = 0; j < section->numKeyValues; j++) {
			KeyValue* keyValue = &(section->keyValues[j]);
			free(keyValue->key);
			free(keyValue->value);
		}
		free(section->keyValues);
		free(section->filePath);
	}
	free(iniData->sections);
	iniData->sections = NULL;
	iniData->numSections = 0;
}

/*
void printIniData(const IniData* iniData) {
	for (size_t i = 0; i < iniData->numSections; i++) {
		Section* section = &(iniData->sections[i]);
		printf("Section: %s\n", section->section);

		for (size_t j = 0; j < section->numKeyValues; j++) {
			printf("Key: %s, Value: %s\n", section->keyValues[j].key, section->keyValues[j].value);
		}

		printf("\n");
	}
}

int test() {
	IniData iniData = {NULL, 0};
	parseIniFile("hekate_ipl.ini", &iniData);
	parseIniFile("unbrick.ini", &iniData);
	printIniData(&iniData);

	// Clean up the allocated memory
	freeIniData(&iniData);

	return 0;
}
*/