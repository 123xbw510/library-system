#pragma once
#include <string>
#include <fstream>
#include <sstream>
#include <cstddef>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

// 严格校验 UTF-8（不依赖系统 API，各平台行为一致）
inline bool isValidUtf8(const std::string& s) {
    const unsigned char* p = reinterpret_cast<const unsigned char*>(s.data());
    const std::size_t n = s.size();
    std::size_t i = 0;
    while (i < n) {
        const unsigned char c = p[i];
        if (c < 0x80) { ++i; continue; }
        std::size_t len;
        unsigned int cp;
        if ((c & 0xE0) == 0xC0)      { len = 2; cp = c & 0x1Fu; }
        else if ((c & 0xF0) == 0xE0) { len = 3; cp = c & 0x0Fu; }
        else if ((c & 0xF8) == 0xF0) { len = 4; cp = c & 0x07u; }
        else return false;
        if (i + len > n) return false;
        for (std::size_t k = 1; k < len; ++k) {
            const unsigned char cc = p[i + k];
            if ((cc & 0xC0) != 0x80) return false;
            cp = (cp << 6) | (cc & 0x3Fu);
        }
        if ((len == 2 && cp < 0x80u) ||
            (len == 3 && cp < 0x800u) ||
            (len == 4 && cp < 0x10000u)) return false;
        if ((cp >= 0xD800u && cp <= 0xDFFFu) || cp > 0x10FFFFu) return false;
        i += len;
    }
    return true;
}

#ifdef _WIN32
inline UINT& savedOutputCP() {
    static UINT cp = GetConsoleOutputCP();
    return cp;
}
inline UINT& savedInputCP() {
    static UINT cp = GetConsoleCP();
    return cp;
}
#endif

// Windows 控制台切换为 UTF-8，保证中文在任意系统区域设置下正常显示
inline void initConsoleEncoding() {
#ifdef _WIN32
    savedOutputCP();
    savedInputCP();
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
}

// 程序退出时恢复控制台原代码页，不影响同一终端里的后续命令
inline void restoreConsoleEncoding() {
#ifdef _WIN32
    if (savedOutputCP() != 0) SetConsoleOutputCP(savedOutputCP());
    if (savedInputCP() != 0) SetConsoleCP(savedInputCP());
#endif
}

#ifdef _WIN32
// 旧版 GBK(代码页 936) 存档转 UTF-8，不依赖当前系统区域设置
inline std::string gbkToUtf8(const std::string& s) {
    if (s.empty()) return s;
    int n = MultiByteToWideChar(936, 0, s.c_str(), static_cast<int>(s.size()),
                                nullptr, 0);
    if (n <= 0) return s;
    std::wstring w(static_cast<std::size_t>(n), L'\0');
    if (MultiByteToWideChar(936, 0, s.c_str(), static_cast<int>(s.size()),
                            &w[0], n) <= 0) return s;
    int m = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), n,
                                nullptr, 0, nullptr, nullptr);
    if (m <= 0) return s;
    std::string out(static_cast<std::size_t>(m), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), n, &out[0], m, nullptr, nullptr);
    return out;
}
#endif

// 读取文本文件：去掉 UTF-8 BOM；合法 UTF-8 直接使用；
// Windows 下旧版 GBK 存档自动转成 UTF-8，其他平台按原样返回。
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
    if (text.empty() || isValidUtf8(text)) return text;
#ifdef _WIN32
    return gbkToUtf8(text);
#else
    return text;
#endif
}
