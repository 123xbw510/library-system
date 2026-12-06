// =====================================================================
// 文件：resource.cpp —— 资源类 show() 的实现
// 本文件完成的工作：实现三类资源的控制台显示：
//   1) Book::show()：显示 [图书] ID 《书名》 作者 ISBN 可借/总量；
//   2) Magazine::show()：显示 [杂志] ID 《刊名》 期号 可借/总量；
//   3) Electronic::show()：显示 [电子] ID 《资源名》 格式 不限量 不罚款。
// =====================================================================
#include "resource.h"
#include <iostream>

void Book::show() const {
    std::cout << "[图书]#" << id << " 《" << name << "》 作者:" << author
        << " ISBN:" << isbn << " 可借:" << available << "/" << total << std::endl;
}

void Magazine::show() const {
    std::cout << "[杂志]#" << id << " 《" << name << "》 期号:" << issue
        << " 可借:" << available << "/" << total << std::endl;
}

void Electronic::show() const {
    std::cout << "[电子]#" << id << " 《" << name << "》 格式:" << format
        << " 不限量 不罚款" << std::endl;
}
