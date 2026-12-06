// =====================================================================
// 文件：encoding.h —— 文本编码与控制台编码工具
// 本文件完成的工作：程序内部统一使用 UTF-8 编码，并提供跨平台支持：
//   1) isValidUtf8()：不依赖系统 API，严格判断一段文本是否是合法 UTF-8；
//   2) initConsoleEncoding()：把 Windows 控制台切到 UTF-8 代码页，
//      让中文在任意系统语言设置下都能正确显示；其他平台为空操作；
//   3) readTextFile()：读文件统一入口——先去掉 UTF-8 BOM；
//      合法 UTF-8 直接使用；Windows 下旧版 GBK 存档会被转成 UTF-8，
//      其他平台原样返回（建议先把旧存档转成 UTF-8）。
//   数据文件（users.txt 等）由程序以 UTF-8 写出，与本文件的设计一致。
// =====================================================================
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

// isValidUtf8 完成的工作：逐字节严格校验 UTF-8 编码：
//   拒绝非法首字节、被截断的多字节序列、过长编码(overlong)、
//   代理区码点(U+D800~U+DFFF)和超出 U+10FFFF 的码点。
//   不依赖任何系统 API，所有平台行为一致。
inline bool isValidUtf8(const std::string& s) {
    const unsigned char* p = reinterpret_cast<const unsigned char*>(s.data());
    const std::size_t n = s.size();
    std::size_t i = 0;
    while (i < n) {
        const unsigned char c = p[i];
        if (c < 0x80) { ++i; continue; }              // ASCII 单字节
        std::size_t len;
        unsigned int cp;
        if ((c & 0xE0) == 0xC0)      { len = 2; cp = c & 0x1Fu; }
        else if ((c & 0xF0) == 0xE0) { len = 3; cp = c & 0x0Fu; }
        else if ((c & 0xF8) == 0xF0) { len = 4; cp = c & 0x07u; }
        else return false;                            // 非法首字节
        if (i + len > n) return false;                // 被截断
        for (std::size_t k = 1; k < len; ++k) {
            const unsigned char cc = p[i + k];
            if ((cc & 0xC0) != 0x80) return false;    // 非法续字节
            cp = (cp << 6) | (cc & 0x3Fu);
        }
        if ((len == 2 && cp < 0x80u) ||
            (len == 3 && cp < 0x800u) ||
            (len == 4 && cp < 0x10000u)) return false;    // 过长编码
        if ((cp >= 0xD800u && cp <= 0xDFFFu) || cp > 0x10FFFFu)
            return false;                             // 代理区/超出范围
        i += len;
    }
    return true;
}

// ---- Windows 控制台代码页的保存/恢复（其他平台为空操作）----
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

// initConsoleEncoding 完成的工作：把 Windows 控制台的输入/输出代码页
//   都切换为 UTF-8(CP_UTF8)，这样源码里的 UTF-8 中文字面量能正确显示，
//   不受系统区域设置（中文/英文 Windows）影响；切换前先记录原代码页。
//   在 Linux/macOS 上终端本身就是 UTF-8，无需处理（空操作）。
inline void initConsoleEncoding() {
#ifdef _WIN32
    savedOutputCP();
    savedInputCP();
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
}

// restoreConsoleEncoding 完成的工作：程序退出时把控制台代码页恢复为
//   启动时的值，避免影响同一终端窗口里的后续命令。
inline void restoreConsoleEncoding() {
#ifdef _WIN32
    if (savedOutputCP() != 0) SetConsoleOutputCP(savedOutputCP());
    if (savedInputCP() != 0) SetConsoleCP(savedInputCP());
#endif
}

#ifdef _WIN32
// gbkToUtf8 完成的工作：把旧版程序保存的 GBK(代码页 936) 文本转成 UTF-8。
//   固定使用 936 代码页，不依赖当前系统区域设置。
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

// readTextFile 完成的工作：以二进制方式读入整个文件，返回 UTF-8 文本：
//   1) 文件打不开返回空串；
//   2) 若开头是 UTF-8 BOM(EF BB BF)则去掉；
//   3) 内容为合法 UTF-8 则直接使用；
//   4) Windows 下非法 UTF-8 视为旧版 GBK 存档，转成 UTF-8 后返回；
//      其他平台原样返回。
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
