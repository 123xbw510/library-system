#pragma once
#include <string>
#include <ctime>

// Windows 用 localtime_s，其他平台用标准库 std::localtime（单线程程序，无并发问题）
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
    static std::string format(std::time_t t) {
        std::tm timeinfo{};
        localTime(timeinfo, t);   // 按运行设备的本地时间显示
        char buf[32];
        std::strftime(buf, sizeof(buf), "%Y-%m-%d", &timeinfo);
        return std::string(buf);
    }
};
