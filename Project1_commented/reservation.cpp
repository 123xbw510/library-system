// =====================================================================
// 文件：reservation.cpp —— 预约队列的实现
// 本文件完成的工作：实现预约队列的全部操作：
//   1) add()：把新预约追加到队列末尾；同一用户重复预约同一资源拒绝；
//   2) front()：查找某资源的"队首"预约者——两轮查找：
//      第一轮优先找教师，第二轮按加入顺序先来先到；
//   3) removeFront()：借书成功后移除该资源的队首（与 front 同样的优先级）；
//   4) has()：判断某用户是否已预约某资源（防止重复预约）；
//   5) hasResource()：判断某资源是否有人预约（决定"直接借"还是"排队"）；
//   6) show()：打印预约队列（教师功能）。
// =====================================================================
#include "reservation.h"
#include <iostream>

// add 完成的工作：把一条预约追加到队列末尾；重复预约返回 false。
bool ReservationQueue::add(const std::string& u, int r, bool t) {
    if (has(u, r)) return false;
    ResItem item;
    item.userId = u;
    item.resourceId = r;
    item.teacher = t;
    q.push_back(item);
    return true;
}

// front 完成的工作：返回某资源的队首预约者指针（教师优先，其次先来先到），
//   无人预约返回 nullptr。
const ResItem* ReservationQueue::front(int rid) const {
    // 第一轮优先找教师
    for (const auto& x : q)
        if (x.resourceId == rid && x.teacher) return &x;
    // 第二轮按先来先到
    for (const auto& x : q)
        if (x.resourceId == rid) return &x;
    return nullptr;
}

// removeFront 完成的工作：移除某资源的队首预约（优先级与 front 一致），
//   借书成功后调用；找不到则不做任何事。
void ReservationQueue::removeFront(int rid) {
    for (auto it = q.begin(); it != q.end(); ++it) {
        if (it->resourceId == rid && it->teacher) { q.erase(it); return; }
    }
    for (auto it = q.begin(); it != q.end(); ++it) {
        if (it->resourceId == rid) { q.erase(it); return; }
    }
}

// has 完成的工作：某用户是否已预约某资源。
bool ReservationQueue::has(const std::string& u, int r) const {
    for (const auto& x : q)
        if (x.userId == u && x.resourceId == r) return true;
    return false;
}

// hasResource 完成的工作：某资源是否已被任何人预约。
bool ReservationQueue::hasResource(int rid) const {
    for (const auto& x : q)
        if (x.resourceId == rid) return true;
    return false;
}

// show 完成的工作：打印全部预约记录，教师额外标注"[教师优先]"。
void ReservationQueue::show() const {
    std::cout << "===== 预约队列 =====" << std::endl;
    if (q.empty()) { std::cout << "  无预约" << std::endl; return; }
    for (const auto& x : q)
        std::cout << "  用户#" << x.userId << " 资源#" << x.resourceId
        << (x.teacher ? " [教师优先]" : "") << std::endl;
}
