// =====================================================================
// 文件：library.h —— Library 核心类的声明
// 本文件完成的工作：声明整个系统的"数据与业务核心" Library 类。
//   Library 统一管理四类数据和系统时间：
//   1) resources   所有资源(图书 Book / 杂志 Magazine / 电子 Electronic)；
//   2) users       所有用户(学生 Student / 教师 Teacher)；
//   3) records     所有借阅记录 BorrowRecord(含历史已还记录)；
//   4) reservations预约队列 ReservationQueue(教师优先)；
//   5) currentTime 系统模拟时间(可人为推进，用于测试逾期等场景)。
//   对外提供两大类接口：
//   a) 业务接口：登录、借书、还书、续借、预约、罚金查询/缴纳、各种展示、
//      管理员后台(修改用户密码 / 锁定解锁借书权限)；
//   b) 持久化接口：把上述数据保存到 txt 文件 / 从文件加载。
// =====================================================================
#pragma once
#include <string>
#include <vector>
#include <ctime>
#include "resource.h"
#include "user.h"
#include "borrow_record.h"
#include "reservation.h"

class Library {
private:
    // ---- 核心数据成员 ----
    std::vector<Resource*> resources;        // 全部资源（基类指针，多态管理）
    std::vector<User*> users;                // 全部用户（基类指针，多态管理）
    std::vector<BorrowRecord> records;       // 全部借阅记录
    ReservationQueue reservations;           // 预约队列
    time_t currentTime;                      // 系统模拟时间（Unix 秒）

    bool demoLoaded = false;                 // 演示数据是否已初始化（防重复添加）
    // ===== 私有辅助 =====
    // 以下函数只供类内部使用，故放在 private：
    Resource* findRes(int id);               // 按ID找资源
    const Resource* findRes(int id) const;   // 按ID找资源(const版)
    User* findUser(const std::string& id);   // 按编号找用户
    const User* findUser(const std::string& id) const;   // 按编号找用户(const版)
    BorrowRecord* findActive(const std::string& uid, int rid); // 找"未归还"的借阅记录
    double rateOf(int rid) const;            // 查资源每日罚金费率
    void autoExpireElec();                   // 电子资源到期自动归还

public:
    // 构造函数：系统时间初始化为当前真实时间
    Library() : currentTime(std::time(nullptr)) {}
    // 析构函数：释放所有 new 出来的资源和用户对象
    ~Library();

    // ===== 供 main 调用（public 转发，解决 C2248）=====
    // 把私有的查找函数转发成公开接口，供 main 等外部代码使用
    Resource* findResPub(int id) { return findRes(id); }
    const Resource* findResPub(int id) const { return findRes(id); }
    User* findUserPub(const std::string& id) { return findUser(id); }
    const User* findUserPub(const std::string& id) const { return findUser(id); }

    // ===== 时间控制 =====
    void setCurrentTime(time_t t) { currentTime = t; }   // 直接设定系统时间
    time_t getCurrentTime() const { return currentTime; } // 读取系统时间
    void advanceDays(int days);                          // 推进N天(并触发电子资源到期检查)

    // ===== 查重 =====
    bool idExists(const std::string& id) const { return findUser(id) != nullptr; }   // 用户编号是否已存在
    bool resIdExists(int id) const { return findRes(id) != nullptr; }                // 资源ID是否已存在

    // 供外部只读遍历用户/资源列表
    const std::vector<User*>& getUsers() const { return users; }
    const std::vector<Resource*>& getResources() const { return resources; }

    void initDemo();                 // 初始化演示数据（资源1/2/3 + 两个演示账号）
    bool addUser(User* u);           // 添加用户（编号重复则失败）

    // ===== 添加资源（管理员）=====
    bool addBook(int id, const std::string& name, const std::string& author,
        const std::string& isbn, int total);                       // 添加图书
    bool addMagazine(int id, const std::string& name, const std::string& issue, int total); // 添加杂志
    bool addElectronic(int id, const std::string& name, const std::string& format);         // 添加电子资源

    // ===== ISBN 校验 =====
    static bool isValidISBN(const std::string& isbn);   // 校验 ISBN-13 格式与校验位

    // ===== 查询展示 =====
    // 展示资源列表；includeOffShelf=false（默认）时只显示已上架资源，
    // 管理员查看统计时传 true 可看到全部资源。
    void showResources(bool includeOffShelf = false) const;
    void showUsers() const;              // 展示用户列表（教师功能/管理员后台）
    void showReservations() const;       // 展示预约队列（教师功能）
    void showOverdue();                  // 展示逾期清单（教师功能）
    void showMyBorrow(const std::string& uid);  // 展示我的在借图书

    // ===== 搜索与借阅统计 =====
    // 按关键词模糊匹配资源：名称/编号/作者/ISBN/期号/格式均可命中，
    // 默认只搜索已上架资源（下架资源用户看不到）。
    // sortMode：0=按编号升序；1=按当前用户借阅该资源的次数降序；2=按总体借阅热度降序。
    std::vector<const Resource*> searchResources(const std::string& key, int sortMode,
        const std::string& uid, bool includeOffShelf = false) const;
    int borrowCountOf(int rid) const;                             // 某资源历史总借阅次数（热度）
    int userBorrowCountOf(const std::string& uid, int rid) const; // 某用户借过该资源的次数

    // ===== 业务 =====
    User* login(const std::string& id, const std::string& pwd);   // 登录校验
    void borrow(const std::string& uid, int rid);      // 借书
    void returnBook(const std::string& uid, int rid);  // 还书
    void renew(const std::string& uid, int rid);       // 续借
    void reserve(const std::string& uid, int rid);     // 预约
    bool hasReserve(int rid) const;                    // 某资源是否有人预约
    bool hasOverdueRecord(const std::string& uid) const; // 某用户是否有逾期未还记录

    double getUserFine(const std::string& uid) const;  // 查询用户在借图书的实时逾期罚金
    void payFine(const std::string& uid);              // 缴纳已产生的罚金并解冻

    // ===== 管理员后台 =====
    // 管理员修改任意用户的登录密码（用户不存在抛异常），修改后立即存盘
    bool adminSetPassword(const std::string& uid, const std::string& newPwd);
    // 管理员锁定/解锁某用户的借书权限（用户不存在抛异常），修改后立即存盘
    bool adminSetLocked(const std::string& uid, bool locked);
    // 管理员查看每种资源被借阅的总次数与当前上下架状态
    void showResourceStats() const;
    // 管理员上架/下架某资源（资源不存在抛异常），修改后立即存盘
    bool setShelf(int rid, bool onShelf);

    // ===== 持久化 =====
    // 以下函数把内存数据写入 txt 文件 / 从文件恢复（文件名固定）
    void saveUsers() const;
    void loadUsers();
    void saveResources() const;
    void loadResources();
    void saveRecords() const;
    void loadRecords();
    void saveReservations() const;
    void loadReservations();
};
