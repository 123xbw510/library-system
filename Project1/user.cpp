#include "user.h"
#include <iostream>

void Student::show() const {
    std::cout << "[学生]" << id << " " << name << " 院系:" << dept
        << " 已借:" << borrowedCount << "/" << maxBorrow
        << " 罚金:" << unpaidFine << "元"
        << (frozen ? " 【冻结】" : " 正常")
        << (adminLocked ? " 【权限锁定】" : "") << std::endl;
}

void Teacher::show() const {
    std::cout << "[教师]" << id << " " << name << " 院系:" << dept
        << " 已借:" << borrowedCount << "/" << maxBorrow
        << " 罚金:" << unpaidFine << "元"
        << (frozen ? " 【冻结】" : " 正常")
        << (adminLocked ? " 【权限锁定】" : "") << " 预约优先" << std::endl;
}
