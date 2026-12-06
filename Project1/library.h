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
    std::vector<Resource*> resources;
    std::vector<User*> users;
    std::vector<BorrowRecord> records;
    ReservationQueue reservations;
    time_t currentTime;

    bool demoLoaded = false;
    // ===== 私有辅助 =====
    Resource* findRes(int id);
    const Resource* findRes(int id) const;
    User* findUser(const std::string& id);
    const User* findUser(const std::string& id) const;
    BorrowRecord* findActive(const std::string& uid, int rid);
    double rateOf(int rid) const;
    void autoExpireElec();

public:
    Library() : currentTime(std::time(nullptr)) {}
    ~Library();

    // ===== 供 main 调用（public 转发，解决 C2248）=====
    Resource* findResPub(int id) { return findRes(id); }
    const Resource* findResPub(int id) const { return findRes(id); }
    User* findUserPub(const std::string& id) { return findUser(id); }
    const User* findUserPub(const std::string& id) const { return findUser(id); }

    // ===== 时间控制 =====
    void setCurrentTime(time_t t) { currentTime = t; }
    time_t getCurrentTime() const { return currentTime; }
    void advanceDays(int days);

    // ===== 查重 =====
    bool idExists(const std::string& id) const { return findUser(id) != nullptr; }
    bool resIdExists(int id) const { return findRes(id) != nullptr; }

    const std::vector<User*>& getUsers() const { return users; }
    const std::vector<Resource*>& getResources() const { return resources; }

    void initDemo();
    bool addUser(User* u);

    // ===== 添加资源（管理员）=====
    bool addBook(int id, const std::string& name, const std::string& author,
        const std::string& isbn, int total);
    bool addMagazine(int id, const std::string& name, const std::string& issue, int total);
    bool addElectronic(int id, const std::string& name, const std::string& format);

    // ===== ISBN 校验 =====
    static bool isValidISBN(const std::string& isbn);

    // ===== 查询展示 =====
    void showResources(bool includeOffShelf = false) const;   // 用户默认只看已上架资源
    void showUsers() const;
    void showReservations() const;
    void showOverdue();
    void showMyBorrow(const std::string& uid);

    // ===== 搜索与借阅统计 =====
    // 按关键词(名称/作者/ISBN/期号/格式/编号)模糊匹配已上架资源。
    // sortMode: 0=按编号升序 1=按当前用户借阅该资源的次数降序 2=按总体借阅热度降序
    std::vector<const Resource*> searchResources(const std::string& key, int sortMode,
        const std::string& uid, bool includeOffShelf = false) const;
    int borrowCountOf(int rid) const;                       // 某资源历史总借阅次数
    int userBorrowCountOf(const std::string& uid, int rid) const;  // 某用户借过该资源的次数

    // ===== 业务 =====
    User* login(const std::string& id, const std::string& pwd);
    void borrow(const std::string& uid, int rid);
    void returnBook(const std::string& uid, int rid);
    void renew(const std::string& uid, int rid);
    void reserve(const std::string& uid, int rid);
    bool hasReserve(int rid) const;
    bool hasOverdueRecord(const std::string& uid) const;

    double getUserFine(const std::string& uid) const;
    void payFine(const std::string& uid);

    // ===== 管理员后台 =====
    bool adminSetPassword(const std::string& uid, const std::string& newPwd);
    bool adminSetLocked(const std::string& uid, bool locked);
    void showResourceStats() const;          // 每种资源的借阅次数与上下架状态
    bool setShelf(int rid, bool onShelf);    // 上架/下架某资源（立即存盘）

    // ===== 持久化 =====
    void saveUsers() const;
    void loadUsers();
    void saveResources() const;
    void loadResources();
    void saveRecords() const;
    void loadRecords();
    void saveReservations() const;
    void loadReservations();
};
