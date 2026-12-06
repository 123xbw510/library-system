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