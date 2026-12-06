// =====================================================================
// 文件：date_util.h —— 日期格式化工具
// 本文件完成的工作：提供 DateUtil 工具类，把 time_t 时间戳
//   （Unix 秒数，借阅/应还时间都用它存储）转换成
//   "年-月-日" 的可读字符串，用于界面显示，如 2026-12-05。
//   日期按运行设备的本地时间显示，与设备时间保持一致。
// =====================================================================
#pragma once
#include <string>
#include <ctime>

class DateUtil {
public:
    // format 完成的工作：把时间戳 t 格式化为 "YYYY-MM-DD" 字符串。
    //   使用 localtime_s 把时间戳转换成运行设备的本地时间 tm 结构，
    //   再用 strftime 按 "%Y-%m-%d" 格式输出到缓冲区。
    static std::string format(time_t t) {
        tm timeinfo;
        localtime_s(&timeinfo, &t);   // 按运行设备的本地时间显示
        char buf[32];
        strftime(buf, sizeof(buf), "%Y-%m-%d", &timeinfo);
        return std::string(buf);
    }
};
