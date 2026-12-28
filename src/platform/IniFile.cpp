// IniFile.cpp -- port: settings in a text file, in place of the registry.
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include "IniFile.h"
#include "PlatformFile.h"

static bool ReadText(const char *path, std::string &text)
{
    cPlatformFile *file = PlatformOpenFile(path, FILE_MODE_READ);
    if (file == 0)
        return false;
    char part[512];
    int size;
    while ((size = PlatformReadFile(file, part, sizeof(part))) > 0)
        text.append(part, (size_t)size);
    PlatformCloseFile(file);
    return true;
}

// Is text[start, end) without the spaces around it the same as `name`?
static bool IsName(const std::string &text, size_t start, size_t end, const char *name)
{
    while (start < end && isspace((unsigned char)text[start]))
        start++;
    while (end > start && isspace((unsigned char)text[end - 1]))
        end--;
    for (; start < end; start++, name++)
        if (tolower((unsigned char)text[start]) != tolower((unsigned char)*name))
            return false;
    return *name == 0;
}

// Finds the line of `name`. If there is none, both positions are where it belongs: after the last line of its section that is not
// empty, or npos without the section.
static bool FindLine(const std::string &text, const char *section, const char *name, size_t &start, size_t &end)
{
    bool inside = false;
    start = end = std::string::npos;
    for (size_t line = 0, next; line < text.size(); line = next) {
        size_t stop = text.find('\n', line);
        next = stop == std::string::npos ? text.size() : stop + 1;
        if (stop == std::string::npos)
            stop = text.size();
        size_t first = text.find_first_not_of(" \t\r\n", line);
        if (first >= stop)
            continue;
        if (text[first] == '[') {
            size_t close = text.find(']', first);
            inside = close < stop && IsName(text, first + 1, close, section);
        } else if (inside && text[first] != ';' && text[first] != '#') {
            size_t equals = text.find('=', first);
            if (equals < stop && IsName(text, first, equals, name)) {
                start = line;
                end = next;
                return true;
            }
        }
        if (inside)
            start = end = next;
    }
    return false;
}

int ReadIniNumber(const char *path, const char *section, const char *name, int *value)
{
    std::string text;
    size_t start, end;
    if (!ReadText(path, text) || !FindLine(text, section, name, start, end))
        return 0;
    const char *number = text.c_str() + text.find('=', start) + 1;
    char *rest;
    long result = strtol(number, &rest, 10);
    if (rest == number || rest > text.c_str() + end)
        return 0;
    *value = (int)result;
    return 1;
}

int ReadIniText(const char *path, const char *section, const char *name, char *value, int size)
{
    std::string text;
    size_t start, end;
    if (!ReadText(path, text) || !FindLine(text, section, name, start, end))
        return 0;
    start = text.find('=', start) + 1;
    while (start < end && isspace((unsigned char)text[start]))
        start++;
    while (end > start && isspace((unsigned char)text[end - 1]))
        end--;
    if (start == end || size <= 0 || end - start >= (size_t)size)
        return 0;
    value[text.copy(value, end - start, start)] = 0;
    return 1;
}

int WriteIniNumber(const char *path, const char *section, const char *name, int value)
{
    std::string text;
    size_t start, end;
    // A file that is there but cannot be read must not be replaced by one with a single line.
    if (!ReadText(path, text) && PlatformPathExists(path))
        return 0;
    char number[16];
    snprintf(number, sizeof(number), "%d", value);
    std::string line = std::string(name) + " = " + number + "\n";
    if (!FindLine(text, section, name, start, end) && start == std::string::npos) {
        if (!text.empty())
            text += text.back() == '\n' ? "\n" : "\n\n";
        text += std::string("[") + section + "]\n" + line;
    } else {
        if (start == text.size() && !text.empty() && text.back() != '\n')
            line = "\n" + line;
        text.replace(start, end - start, line);
    }

    cPlatformFile *file = PlatformOpenFile(path, FILE_MODE_WRITE);
    int written = PlatformWriteFile(file, text.data(), (int)text.size());
    return PlatformCloseFile(file) && written == (int)text.size();
}
