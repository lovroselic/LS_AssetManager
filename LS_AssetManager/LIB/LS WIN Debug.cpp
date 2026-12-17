/* version 1.1 */

#include "LS WIN Debug.h"
#include <Windows.h>
#include <string_view>

void ConsoleLog(const char* message) {
    const std::string_view text(message);
    ConsoleLog(std::wstring(text.begin(), text.end()));
}

void ConsoleLog(const std::wstring& message) {
    std::wstring line = message;
    line += L'\n';
    OutputDebugStringW(line.c_str());
}