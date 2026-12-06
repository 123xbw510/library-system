#pragma once
#include <string>
#include "fine_config.h"
#include <algorithm>

class User {
protected:
    std::string id;
    std::string name;
    std::string password;
    std::string dept;
    int borrowedCount;
    int maxBorrow;
    bool frozen;
    bool adminLocked;
    double unpaidFine;


public:
    User(std::string i, std::string n, std::string p, std::string d, int m)
        : id(i), name(n), password(p), dept(d), borrowedCount(0), maxBorrow(m), frozen(false), adminLocked(false), unpaidFine(0.0) {
    }

    virtual ~User() {}

    std::string getId() const { return id; }
    std::string getName() const { return name; }
    std::string getPassword() const { return password; }
    std::string getDept() const { return dept; }
    int getBorrowedCount() const { return borrowedCount; }
    int getMaxBorrow() const { return maxBorrow; }
    bool isFrozen() const { return frozen; }
    bool isLocked() const { return adminLocked; }
    double getUnpaidFine() const { return unpaidFine; }

    void incBorrowed() { ++borrowedCount; }
    void decBorrowed() { if (borrowedCount > 0) --borrowedCount; }
    void addFine(double f) { unpaidFine += f; if (unpaidFine > 0) frozen = true; }
    void payFine() { unpaidFine = 0.0; frozen = false; }
    void setPassword(const std::string& p) { password = p; }
    void setLocked(bool l) { adminLocked = l; }
    void setUnpaidFine(double val) {
        unpaidFine = std::max(0.0, val); // 罚金不能小于0
        if (unpaidFine > 0) {
            frozen = true;
        }
        else {
            frozen = false;
        }
    }
    // 从存档恢复：借阅数量、冻结状态、未缴罚金
    void restoreState(int bc, bool fz, double fine) {
        borrowedCount = std::min(std::max(0, bc), maxBorrow);
        unpaidFine = std::max(0.0, fine);
        frozen = fz || unpaidFine > 0;
    }
    virtual double fineFactor() const = 0;
    virtual bool isTeacher() const = 0;
    virtual void show() const = 0;
};

class Student : public User {
public:
    Student(std::string i, std::string n, std::string p, std::string d)
        : User(i, n, p, d, 5) {
    }
    double fineFactor() const override { return FineConfig::STUDENT_FINE; }
    bool isTeacher() const override { return false; }
    void show() const override;
};

class Teacher : public User {
public:
    Teacher(std::string i, std::string n, std::string p, std::string d)
        : User(i, n, p, d, 10) {
    }
    double fineFactor() const override { return FineConfig::TEACHER_FINE; }
    bool isTeacher() const override { return true; }
    void show() const override;
};
