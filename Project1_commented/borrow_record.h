// =====================================================================
// 文件：borrow_record.h —— 借阅记录的声明
// 本文件完成的工作：定义一条借阅记录的完整数据结构 BorrowRecord：
//   1) 记录"谁(userId)借了哪个资源(resourceId)"、资源类型、
//      借出时间 borrowTime、应还时间 dueTime、归还时间 returnTime、
//      是否已还 returned、罚金 fine、续借次数 renewCount；
//   2) overdueDays()：计算已逾期天数（未还且超过应还时间才计）；
//   3) renew()：续借——应还时间顺延、续借次数+1；
//   4) markReturn()：人工归还——记录归还时间与罚金；
//   5) autoExpire()：电子资源到期自动归还（无罚金）。
//   所有记录（含已还的历史记录）都保存在 Library::records 中，
//   已还记录用于查询与存档，未还记录参与借还业务。
// =====================================================================
#pragma once
#include <string>
#include <ctime>
#include "resource.h"

class BorrowRecord {
    // ---- 一条借阅记录的全部字段 ----
    std::string userId;        // 借阅者编号
    int resourceId;            // 被借资源ID
    ResourceType resType;      // 资源类型（电子资源特殊处理）
    time_t borrowTime;         // 借出时间
    time_t dueTime;            // 应还时间
    time_t returnTime;         // 实际归还时间（未还时为0）
    bool returned;             // 是否已归还
    double fine;               // 本次借阅产生的罚金
    int renewCount;            // 已续借次数（最多2次）

public:
    // 构造函数1：新借阅时使用——借出时间=当前时间、应还时间=传入值，
    // 未归还、无罚金、续借0次
    BorrowRecord(std::string u, int r, ResourceType t, time_t b, time_t d)
        : userId(u), resourceId(r), resType(t), borrowTime(b), dueTime(d),
        returnTime(0), returned(false), fine(0.0), renewCount(0) {
    }

    // 构造函数2：从存档恢复完整记录（含归还状态、罚金、续借次数）
    BorrowRecord(std::string u, int r, ResourceType t, time_t b, time_t d,
        time_t rt, bool ret, double f, int rc)
        : userId(u), resourceId(r), resType(t), borrowTime(b), dueTime(d),
        returnTime(rt), returned(ret), fine(f), renewCount(rc) {
    }

    // ---- 只读访问接口 ----
    std::string getUserId() const { return userId; }
    int getResourceId() const { return resourceId; }
    ResourceType getResType() const { return resType; }
    time_t getBorrowTime() const { return borrowTime; }
    time_t getDueTime() const { return dueTime; }
    time_t getReturnTime() const { return returnTime; }
    bool isReturned() const { return returned; }
    double getFine() const { return fine; }
    int getRenewCount() const { return renewCount; }

    // overdueDays 完成的工作：计算逾期天数：
    //   已归还、电子资源或未到应还时间都不算逾期(返回0)；
    //   否则返回"当前时间-应还时间"的整天数。
    int overdueDays(time_t now) const {
        if (returned || resType == ResourceType::ELECTRONIC) return 0;
        if (now <= dueTime) return 0;
        return static_cast<int>((now - dueTime) / 86400);
    }

    // renew 完成的工作：续借——应还时间向后顺延 sec 秒，续借次数+1。
    void renew(long long sec) { dueTime += sec; ++renewCount; }

    // markReturn 完成的工作：标记人工归还——记录归还时间与罚金。
    void markReturn(time_t now, double f) {
        returned = true;
        returnTime = now;
        fine = f;
    }

    // autoExpire 完成的工作：电子资源到期自动归还——归还时间记为
    //   应还时间，且不产生罚金。
    void autoExpire() {
        returned = true;
        returnTime = dueTime;
        fine = 0.0;
    }
};
