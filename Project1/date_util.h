#pragma once
#include <string>
#include <ctime>

class DateUtil {
public:
    static std::string format(time_t t) {
        t += 8 * 3600;              // 统一按北京时间（UTC+8）显示
        tm timeinfo;
        gmtime_s(&timeinfo, &t);    // 已偏移到北京时间，再按 UTC 拆分
        char buf[32];
        strftime(buf, sizeof(buf), "%Y-%m-%d", &timeinfo);
        return std::string(buf);
    }
};