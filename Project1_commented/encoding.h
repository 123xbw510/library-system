// =====================================================================
// 文件：encoding.h —— 文本文件编码处理工具
// 本文件完成的工作：解决存档文件编码不统一的问题：
//   程序在中文 Windows 下运行时，自己保存的 txt 是 GBK 编码；
//   而用户可能用 VS Code(默认 UTF-8) 编辑过这些存档。
//   若直接按一种编码读取，另一种编码的中文会显示成乱码。
//   因此提供：
//   1) isValidUtf8()：判断一段文本是否是合法的 UTF-8 编码；
//   2) utf8ToLocal()：把 UTF-8 文本转成本机 ANSI(GBK) 编码；
//   3) readTextFile()：读文件统一入口——先去掉 UTF-8 BOM 头，
//      若整个文件是合法 UTF-8 则转成本机 GBK 使用，否则按原编码
//      (GBK) 直接使用。两种编码的存档都能正确读取。
// =====================================================================
#pragma once
#include <string>
#include <fstream>
#include <sstream>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

// isValidUtf8 完成的工作：用 Windows API MultiByteToWideChar 检测
//   文本是否为合法 UTF-8（用 MB_ERR_INVALID_CHARS 严格校验，
//   有非法字节序列即判定不是 UTF-8）。
inline bool isValidUtf8(const std::string& s) {
    if (s.empty()) return true;
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.c_str(),
        static_cast<int>(s.size()), nullptr, 0);
    return n > 0;
}

// utf8ToLocal 完成的工作：把 UTF-8 文本转换成本机 ANSI(GBK)：
//   先 UTF-8 -> 宽字符(wstring)，再宽字符 -> 本机代码页；
//   任一步失败则原样返回，保证不崩溃。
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
// readTextFile 完成的工作：以二进制方式读入整个文件，返回内容字符串：
//   1) 文件打不开返回空串；
//   2) 若开头是 UTF-8 BOM(EF BB BF)则去掉；
//   3) 内容为合法 UTF-8 则转换为 GBK（与程序内部编码一致）；
//   4) 否则(GBK 存档)原样返回。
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
