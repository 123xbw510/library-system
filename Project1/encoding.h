#pragma once
#include <string>
#include <fstream>
#include <sstream>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

inline bool isValidUtf8(const std::string& s) {
    if (s.empty()) return true;
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.c_str(),
        static_cast<int>(s.size()), nullptr, 0);
    return n > 0;
}

inline std::string utf8ToLocal(const std::string& s) {
    if (s.empty()) return s;
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(),
        static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return s;
    std::wstring w(static_cast<size_t>(n), L'\0');
    if (MultiByteToWideChar(CP_UTF8, 0, s.c_str(),
        static_cast<int>(s.size()), &w[0], n) <= 0) return s;
    int m = WideCharToMultiByte(CP_ACP, 0, w.c_str(), n, nullptr, 0, nullptr, nullptr);
    if (m <= 0) return s;
    std::string out(static_cast<size_t>(m), '\0');
    WideCharToMultiByte(CP_ACP, 0, w.c_str(), n, &out[0], m, nullptr, nullptr);
    return out;
}
#endif

// 读取文本文件：整份文件是合法 UTF-8 时转为本机 ANSI(GBK)，否则按原编码使用。
// 这样既能读取 VS Code 保存的 UTF-8 存档，也能读取程序自己保存的 GBK 存档。
inline std::string readTextFile(const char* path) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) return std::string();
    std::ostringstream ss;
    ss << ifs.rdbuf();
    std::string text = ss.str();
    if (text.size() >= 3
        && static_cast<unsigned char>(text[0]) == 0xEF
        && static_cast<unsigned char>(text[1]) == 0xBB
        && static_cast<unsigned char>(text[2]) == 0xBF) {
        text.erase(0, 3);   // 去掉 UTF-8 BOM
    }
    if (text.empty()) return text;
#ifdef _WIN32
    if (isValidUtf8(text)) return utf8ToLocal(text);
#endif
    return text;
}
