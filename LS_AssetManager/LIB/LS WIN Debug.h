/* version 1.1 */
#pragma once

#include <string>
#include <vector>

void ConsoleLog(const char* message);
void ConsoleLog(const std::wstring& message);

template <typename T>
std::wstring to_wstring_custom(const T& value) {
    return std::to_wstring(value);
}

inline const std::wstring& to_wstring_custom(const std::wstring& value) {
    return value;
}

template <typename T>
void LogVector(const std::vector<T>& vec) {
    for (const auto& element : vec) {
        ConsoleLog(to_wstring_custom(element));
    }
}

template <typename MapType>
void LogMap(const MapType& map) {
    for (const auto& [key, value] : map) {
        std::wstring line = to_wstring_custom(key);
        line += L":\t";
        line += to_wstring_custom(value);
        ConsoleLog(line);
    }
}

template <typename PropertyT>
void ConsoleLog(const char* message, const PropertyT& property) {
    std::wstring line;
    for (const char* ch = message; *ch != '\0'; ++ch) {
        line += static_cast<wchar_t>(*ch);
    }

    line += to_wstring_custom(property);
    ConsoleLog(line);
}