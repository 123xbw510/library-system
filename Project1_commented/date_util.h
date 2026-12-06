// =====================================================================
// 文件：date_util.h —— 日期格式化工具
// 本文件完成的工作：提供 DateUtil 工具类，把 time_t 时间戳
//   （Unix 秒数，借阅/应还时间都用它存储）转换成
//   "年-月-日" 的可读字符串，用于界面显示，如 2026-12-05。
//   日期按运行设备的本地时间显示，与设备时间保持一致。
//   跨平台说明：Windows 使用 localtime_s，其他平台使用标准库 std::localtime，
//   由 localTime() 统一封装，因此本文件可在任意平台编译。
// =====================================================================
#pragma once
#include <string>
#include <ctime>

// localTime 完成的工作：把时间戳 t 转换成本地时间 tm 结构。
//   Windows(MSVC/MinGW) 用 localtime_s；其他平台用标准库 std::localtime
//   （本程序为单线程控制台程序，不存在线程安全问题）。
inline void localTime(std::tm& out, const std::time_t& t) {
#ifdef _WIN32
    localtime_s(&out, &t);
#else
    const std::tm* p = std::localtime(&t);
    if (p) out = *p;
#endif
}

class DateUtil {
public:
    // format 完成的工作：把时间戳 t 格式化为 "YYYY-MM-DD" 字符串。
    //   先用 localTime 把时间戳转成本地时间 tm 结构，
    //   再用 strftime 按 "%Y-%m-%d" 格式输出到缓冲区。
    static std::string format(std::time_t t) {
        std::tm timeinfo{};
        localTime(timeinfo, t);
        char buf[32];
        std::strftime(buf, sizeof(buf), "%Y-%m-%d", &timeinfo);
        return std::string(buf);
    }
};
