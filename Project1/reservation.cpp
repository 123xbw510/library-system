#include "reservation.h"
#include <iostream>

bool ReservationQueue::add(const std::string& u, int r, bool t) {
    if (has(u, r)) return false;
    ResItem item;
    item.userId = u;
    item.resourceId = r;
    item.teacher = t;
    q.push_back(item);
    return true;
}

const ResItem* ReservationQueue::front(int rid) const {
    // 第一轮优先找教师
    for (const auto& x : q)
        if (x.resourceId == rid && x.teacher) return &x;
    // 第二轮按先来先到
    for (const auto& x : q)
        if (x.resourceId == rid) return &x;
    return nullptr;
}

void ReservationQueue::removeFront(int rid) {
    for (auto it = q.begin(); it != q.end(); ++it) {
        if (it->resourceId == rid && it->teacher) { q.erase(it); return; }
    }
    for (auto it = q.begin(); it != q.end(); ++it) {
        if (it->resourceId == rid) { q.erase(it); return; }
    }
}

bool ReservationQueue::has(const std::string& u, int r) const {
    for (const auto& x : q)
        if (x.userId == u && x.resourceId == r) return true;
    return false;
}

bool ReservationQueue::hasResource(int rid) const {
    for (const auto& x : q)
        if (x.resourceId == rid) return true;
    return false;
}

void ReservationQueue::show() const {
    std::cout << "===== 预约队列 =====" << std::endl;
    if (q.empty()) { std::cout << "  无预约" << std::endl; return; }
    for (const auto& x : q)
        std::cout << "  用户#" << x.userId << " 资源#" << x.resourceId
        << (x.teacher ? " [教师优先]" : "") << std::endl;
}
