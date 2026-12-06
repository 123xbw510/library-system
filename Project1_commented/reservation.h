// =====================================================================
// 文件：reservation.h —— 预约队列的声明
// 本文件完成的工作：定义资源预约排队功能所需的数据结构与类：
//   1) ResItem 结构体：一条预约记录（谁预约了哪个资源、是否教师）；
//   2) ReservationQueue 类：预约队列——用 vector 顺序存储所有预约，
//      实现入队、查队首、移除队首、查重、展示等操作。
//   排队规则：同一资源的多个预约者中，教师优先，其余按先来先到。
// =====================================================================
#pragma once
#include <string>
#include <vector>

// 一条预约记录
struct ResItem {
    std::string userId;   // 预约者用户编号
    int resourceId;       // 被预约的资源ID
    bool teacher;         // 预约者是否教师（教师优先）
};

class ReservationQueue {
    std::vector<ResItem> q;   // 顺序存储的全部预约记录
public:
    // 加入队列；同一用户重复预约同一资源返回 false
    bool add(const std::string& u, int r, bool t);
    // 队首：教师优先，其次先来先到；无预约返回 nullptr
    const ResItem* front(int rid) const;
    // 移除该资源的队首
    void removeFront(int rid);
    // 某用户是否已预约某资源
    bool has(const std::string& u, int r) const;
    // 某资源是否有人预约
    bool hasResource(int rid) const;
    // 显示整个预约队列
    void show() const;

    // 只读访问全部预约（存档用）
    const std::vector<ResItem>& getItems() const { return q; }
    // 预约总数
    int size() const { return static_cast<int>(q.size()); }
};
