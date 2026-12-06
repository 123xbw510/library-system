#pragma once
#include <string>
#include <vector>

struct ResItem {
    std::string userId;
    int resourceId;
    bool teacher;
};

class ReservationQueue {
    std::vector<ResItem> q;
public:
    // 加入队列；同一用户重复预约同一资源返回 false
    bool add(const std::string& u, int r, bool t);
    // 队首：教师优先，其次先来先到；无预约返回 nullptr
    const ResItem* front(int rid) const;
    // 移除该资源的队首
    void removeFront(int rid);
    bool has(const std::string& u, int r) const;
    bool hasResource(int rid) const;
    void show() const;

    const std::vector<ResItem>& getItems() const { return q; }
    int size() const { return static_cast<int>(q.size()); }
};
