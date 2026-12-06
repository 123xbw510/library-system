// =====================================================================
// 文件：date_util.h —— 日期格式化工具
// 本文件完成的工作：提供 DateUtil 工具类，把 time_t 时间戳
//   （Unix 秒数，借阅/应还时间都用它存储）转换成
//   "年-月-日" 的可读字符串，用于界面显示，如 2026-12-05。
//   所有日期统一按北京时间（UTC+8）显示，不受运行机器时区影响。
// =====================================================================
#pragma once
#include <string>
#include <ctime>

class DateUtil {
public:
    // format 完成的工作：把时间戳 t 格式化为 "YYYY-MM-DD" 字符串。
    //   先加 8 小时偏移（北京时间 UTC+8，中国无夏令时），
    //   再用 gmtime_s 按 UTC 拆分出年月日（等价于北京时间），
    //   最后用 strftime 按 "%Y-%m-%d" 格式输出到缓冲区。
    static std::string format(time_t t) {
        t += 8 * 3600;              // 统一按北京时间（UTC+8）显示
        tm timeinfo;
        gmtime_s(&timeinfo, &t);    // 已偏移到北京时间，再按 UTC 拆分
        char buf[32];
        strftime(buf, sizeof(buf), "%Y-%m-%d", &timeinfo);
        return std::string(buf);
    }
};
