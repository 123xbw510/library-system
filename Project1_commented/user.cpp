// =====================================================================
// 文件：user.cpp —— 用户类 show() 的实现
// 本文件完成的工作：实现学生与教师信息的控制台显示。
//   1) Student::show()：显示 [学生] 编号 姓名 院系 已借/上限 罚金 状态；
//   2) Teacher::show()：显示 [教师] 同样信息，另标注"预约优先"。
//   状态列：有欠费时显示【冻结】，否则显示"正常"；
//   被管理员锁定借书权限时额外显示【权限锁定】（管理员后台"用户列表"中可见）。
// =====================================================================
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
