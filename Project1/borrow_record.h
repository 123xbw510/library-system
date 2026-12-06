#pragma once
#include <string>
#include <ctime>
#include "resource.h"

class BorrowRecord {
    std::string userId;
    int resourceId;
    ResourceType resType;
    time_t borrowTime;
    time_t dueTime;
    time_t returnTime;
    bool returned;
    double fine;
    int renewCount;

public:
    BorrowRecord(std::string u, int r, ResourceType t, time_t b, time_t d)
        : userId(u), resourceId(r), resType(t), borrowTime(b), dueTime(d),
        returnTime(0), returned(false), fine(0.0), renewCount(0) {
    }

    // 从存档恢复完整记录
    BorrowRecord(std::string u, int r, ResourceType t, time_t b, time_t d,
        time_t rt, bool ret, double f, int rc)
        : userId(u), resourceId(r), resType(t), borrowTime(b), dueTime(d),
        returnTime(rt), returned(ret), fine(f), renewCount(rc) {
    }

    std::string getUserId() const { return userId; }
    int getResourceId() const { return resourceId; }
    ResourceType getResType() const { return resType; }
    time_t getBorrowTime() const { return borrowTime; }
    time_t getDueTime() const { return dueTime; }
    time_t getReturnTime() const { return returnTime; }
    bool isReturned() const { return returned; }
    double getFine() const { return fine; }
    int getRenewCount() const { return renewCount; }

    int overdueDays(time_t now) const {
        if (returned || resType == ResourceType::ELECTRONIC) return 0;
        if (now <= dueTime) return 0;
        return static_cast<int>((now - dueTime) / 86400);
    }

    void renew(long long sec) { dueTime += sec; ++renewCount; }

    void markReturn(time_t now, double f) {
        returned = true;
        returnTime = now;
        fine = f;
    }

    void autoExpire() {
        returned = true;
        returnTime = dueTime;
        fine = 0.0;
    }
};
