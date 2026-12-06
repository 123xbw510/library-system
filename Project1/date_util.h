#pragma once
#include <string>
#include <ctime>

class DateUtil {
public:
    static std::string format(time_t t) {
        tm timeinfo;
        localtime_s(&timeinfo, &t);   // 按运行设备的本地时间显示
        char buf[32];
        strftime(buf, sizeof(buf), "%Y-%m-%d", &timeinfo);
        return std::string(buf);
    }
};