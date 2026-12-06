// =====================================================================
// 文件：user.h —— 用户类的声明
// 本文件完成的工作：定义用户体系（面向对象多态设计）：
//   1) User 抽象基类：存放用户公共信息(编号/姓名/密码/院系)、
//      借阅状态(已借数/上限)、冻结状态、未缴罚金与管理员锁定状态；
//      提供借阅数增减、罚金累加/缴纳/恢复、密码修改、锁定/解锁等操作；
//      用纯虚函数 fineFactor/isTeacher/show 定制不同身份的行为；
//   2) Student 派生类：学生身份——借阅上限5本、罚金系数1.0；
//   3) Teacher 派生类：教师身份——借阅上限10本、罚金系数0.5、
//      预约队列中优先。
//   系统里用基类指针统一管理两类用户（多态调用）。
//   注意：adminLocked(管理员锁定) 与 frozen(欠费冻结) 是两个独立开关，
//   缴清罚金只会解除冻结，不会解除管理员锁定。
// =====================================================================
#pragma once
#include <string>
#include "fine_config.h"
#include <algorithm>

class User {
protected:
    // ---- 用户基本信息 ----
    std::string id;          // 用户编号（学生 S+9位数字 / 教师 T+8位数字）
    std::string name;        // 姓名
    std::string password;    // 登录密码
    std::string dept;        // 院系/班级
    // ---- 借阅与罚金状态 ----
    int borrowedCount;       // 当前已借数量
    int maxBorrow;           // 借阅上限（学生5/教师10，由派生类决定）
    bool frozen;             // 是否冻结（有未缴罚金时冻结，禁止借/续/预约）
    bool adminLocked;        // 是否被管理员锁定借书权限（与罚金冻结相互独立）
    double unpaidFine;       // 未缴罚金总额


public:
    // 构造函数：初始化基本信息；借阅数0、未冻结、未锁定、无欠费；
    // 借阅上限 m 由派生类构造时传入（学生5、教师10）
    User(std::string i, std::string n, std::string p, std::string d, int m)
        : id(i), name(n), password(p), dept(d), borrowedCount(0), maxBorrow(m), frozen(false), adminLocked(false), unpaidFine(0.0) {
    }

    // 虚析构：保证通过基类指针删除派生类对象时能正确调用派生类析构
    virtual ~User() {}

    // ---- 只读访问接口（getter）----
    std::string getId() const { return id; }
    std::string getName() const { return name; }
    std::string getPassword() const { return password; }
    std::string getDept() const { return dept; }
    int getBorrowedCount() const { return borrowedCount; }
    int getMaxBorrow() const { return maxBorrow; }
    bool isFrozen() const { return frozen; }
    bool isLocked() const { return adminLocked; }   // 借书权限是否被管理员锁定
    double getUnpaidFine() const { return unpaidFine; }

    // ---- 状态修改接口 ----
    void incBorrowed() { ++borrowedCount; }   // 借书成功：已借数+1
    void decBorrowed() { if (borrowedCount > 0) --borrowedCount; } // 还书成功：已借数-1(下限0)
    void addFine(double f) { unpaidFine += f; if (unpaidFine > 0) frozen = true; } // 累加罚金并冻结账号
    void payFine() { unpaidFine = 0.0; frozen = false; }   // 缴清罚金：清零并解冻(不影响管理员锁定)
    void setPassword(const std::string& p) { password = p; }   // 管理员后台修改密码
    void setLocked(bool l) { adminLocked = l; }                // 管理员锁定/解锁借书权限
    void setUnpaidFine(double val) {
        unpaidFine = std::max(0.0, val); // 罚金不能小于0
        if (unpaidFine > 0) {
            frozen = true;    // 有欠费则冻结
        }
        else {
            frozen = false;   // 无欠费则解冻
        }
    }
    // 从存档恢复：借阅数量、冻结状态、未缴罚金
    // restoreState 完成的工作：读取存档后恢复用户状态；
    //   借阅数限制在[0,上限]内，罚金不小于0，有欠费则强制冻结。
    //   （管理员锁定状态由 loadUsers 单独调用 setLocked 恢复，此处不涉及）
    void restoreState(int bc, bool fz, double fine) {
        borrowedCount = std::min(std::max(0, bc), maxBorrow);
        unpaidFine = std::max(0.0, fine);
        frozen = fz || unpaidFine > 0;
    }
    // ---- 纯虚函数：派生类必须实现（体现身份差异）----
    virtual double fineFactor() const = 0;   // 罚金身份系数（教师0.5/学生1.0）
    virtual bool isTeacher() const = 0;      // 是否教师身份
    virtual void show() const = 0;           // 显示用户信息
};

// Student 完成的工作：学生用户——借阅上限5本、罚金系数1.0、无预约优先。
class Student : public User {
public:
    Student(std::string i, std::string n, std::string p, std::string d)
        : User(i, n, p, d, 5) {
    }
    double fineFactor() const override { return FineConfig::STUDENT_FINE; }
    bool isTeacher() const override { return false; }
    void show() const override;
};

// Teacher 完成的工作：教师用户——借阅上限10本、罚金系数0.5、
//   预约队列中优先于学生。
class Teacher : public User {
public:
    Teacher(std::string i, std::string n, std::string p, std::string d)
        : User(i, n, p, d, 10) {
    }
    double fineFactor() const override { return FineConfig::TEACHER_FINE; }
    bool isTeacher() const override { return true; }
    void show() const override;
};
