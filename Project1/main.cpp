#include<limits>
#include <iostream>
#include <string>
#include <exception>
#include <iomanip>
#include <cctype>
#include <cstdlib>
#include "library.h"
#include "encoding.h"

Library lib;
User* cur = nullptr;

// ===== 安全输入 =====
int readInt() {
    int x;
    while (!(std::cin >> x)) {
        if (std::cin.eof()) return 0;   // 输入流结束，交由上层退出
        std::cin.clear();
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        std::cout << "  输入无效，请重新输入数字: ";
    }
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');   // 吃掉末尾换行，防止后面 getline 读空
    return x;
}

std::string readLine() {
    std::string s;
    std::getline(std::cin, s);
    return s;
}

// ===== 时间推进 =====
void gotoFuture() {
    std::cout << "推进天数: ";
    int d = readInt();
    lib.advanceDays(d);
    std::cout << "  [系统时间已推进" << d << "天]" << std::endl;
}

// ===== 注册 =====
void reg() {
    std::cout << "身份(1学生/2教师): ";
    int t = readInt();
    bool teacher = (t == 2);

    std::cout << "编号: "; std::string id = readLine();
    std::cout << "姓名: "; std::string name = readLine();
    std::cout << "密码(6位,含字母和数字): "; std::string pwd = readLine();
    std::cout << "院系/班级: "; std::string dept = readLine();

    // 编号校验
    bool ok = false;
    if (teacher) {
        ok = (id.size() == 9 && id[0] == 'T');
        for (size_t i = 1; ok && i < 9; ++i)
            if (!std::isdigit((unsigned char)id[i])) ok = false;
    }
    else {
        ok = (id.size() == 10 && id[0] == 'S');
        for (size_t i = 1; ok && i < 10; ++i)
            if (!std::isdigit((unsigned char)id[i])) ok = false;
    }
    if (!ok) {
        std::cout << "  [错误] 编号格式错误(学生:S+9位数字共10位 / 教师:T+8位数字共9位)" << std::endl;
        return;
    }
    // 密码校验
    bool hasLetter = false, hasDigit = false;
    if (pwd.size() != 6) {
        std::cout << "  [错误] 密码须为6位" << std::endl; return;
    }
    for (char c : pwd) {
        if (std::isalpha((unsigned char)c)) hasLetter = true;
        if (std::isdigit((unsigned char)c)) hasDigit = true;
    }
    if (!(hasLetter && hasDigit)) {
        std::cout << "  [错误] 密码须同时含字母和数字" << std::endl;
        return;
    }
    // 查重
    if (lib.idExists(id)) {
        std::cout << "  [错误] 该编号已注册" << std::endl; return;
    }

    User* nu = teacher ? static_cast<User*>(new Teacher(id, name, pwd, dept))
        : static_cast<User*>(new Student(id, name, pwd, dept));
    if (!lib.addUser(nu)) {
        std::cout << "  [错误] 该编号已注册" << std::endl;
        return;
    }
    lib.saveUsers();
    std::cout << "  [成功] 注册完成" << std::endl;
}

// ===== 登录 =====
void doLogin() {
    std::cout << "编号: "; std::string id = readLine();
    std::cout << "密码: "; std::string pwd = readLine();

    User* u = lib.login(id, pwd);
    if (!u) {
        std::cout << "  [错误] 编号或密码错误" << std::endl;
        return;
    }
    cur = u;
    std::cout << "  [成功] 欢迎 " << cur->getName() << std::endl;
    if (cur->isFrozen())
        std::cout << "  【警告】账号已冻结，欠费" << cur->getUnpaidFine() << "元" << std::endl;
    if (cur->isLocked())
        std::cout << "  【警告】借书权限已被管理员锁定" << std::endl;
}

// ===== 添加资源（管理员，ISBN错可重输，可连续添加）=====
void addResource() {
    while (true) {
        std::cout << "\n--- 添加资源 ---\n1图书 2杂志 3电子 0返回: ";
        int type = readInt();
        if (type == 0) { std::cout << "  [已返回]" << std::endl; return; }
        if (type < 1 || type > 3) { std::cout << "  [错误] 无效类型" << std::endl; continue; }

        std::cout << "资源ID: ";
        int id = readInt();

        if (type == 1) {
            // ===== 图书 =====
            std::cout << "书名: ";
            std::string name = readLine();
            std::cout << "作者: ";
            std::string author = readLine();

            std::string isbn;
            while (true) {
                std::cout << "ISBN(13位,可含连字符,输入0取消): ";
                isbn = readLine();
                if (isbn == "0") {
                    std::cout << "  [已取消添加]" << std::endl;
                    goto nextLoop;   // 仅跳到本轮末尾，不跨初始化
                }
                if (Library::isValidISBN(isbn)) break;
                std::cout << "  [错误] ISBN不合法，请重新输入" << std::endl;
            }

            std::cout << "馆藏数量: ";
            int total = readInt();
            try {
                lib.addBook(id, name, author, isbn, total);
            }
            catch (const std::exception& e) {
                std::cout << "  [错误] " << e.what() << std::endl;
            }

        }
        else if (type == 2) {
            // ===== 杂志 =====
            std::cout << "刊名: ";
            std::string name = readLine();
            std::cout << "期号(如2026-03): ";
            std::string issue = readLine();
            std::cout << "馆藏数量: ";
            int total = readInt();
            try {
                lib.addMagazine(id, name, issue, total);
            }
            catch (const std::exception& e) {
                std::cout << "  [错误] " << e.what() << std::endl;
            }

        }
        else if (type == 3) {
            // ===== 电子资源 =====
            std::cout << "资源名: ";
            std::string name = readLine();
            std::cout << "格式(PDF/MP4等): ";
            std::string format = readLine();
            try {
                lib.addElectronic(id, name, format);
            }
            catch (const std::exception& e) {
                std::cout << "  [错误] " << e.what() << std::endl;
            }
        }

    nextLoop:
        // 每轮结束自动回到菜单，可继续添加
        continue;
    }
}

// ===== 管理员后台：修改用户密码 =====
void adminChangePwd() {
    std::cout << "用户编号: "; std::string uid = readLine();
    std::cout << "新密码(6位,含字母和数字): "; std::string np = readLine();
    if (np.size() != 6) {
        std::cout << "  [错误] 密码须为6位" << std::endl; return;
    }
    bool hasLetter = false, hasDigit = false;
    for (char ch : np) {
        if (std::isalpha((unsigned char)ch)) hasLetter = true;
        if (std::isdigit((unsigned char)ch)) hasDigit = true;
    }
    if (!(hasLetter && hasDigit)) {
        std::cout << "  [错误] 密码须同时含字母和数字" << std::endl;
        return;
    }
    lib.adminSetPassword(uid, np);
    std::cout << "  [成功] 已修改用户 " << uid << " 的密码" << std::endl;
}

// ===== 管理员后台：锁定/解锁借书权限 =====
void adminSetLock() {
    std::cout << "用户编号: "; std::string uid = readLine();
    User* u = lib.findUserPub(uid);
    if (!u) { std::cout << "  [错误] 用户不存在" << std::endl; return; }
    std::cout << "  当前状态: " << (u->isLocked() ? "已锁定" : "正常") << std::endl;
    std::cout << "1锁定借书权限 / 0解锁: ";
    int t = readInt();
    lib.adminSetLocked(uid, t == 1);
    std::cout << "  [成功] 已" << (t == 1 ? "锁定" : "解锁") << "用户 " << uid << " 的借书权限" << std::endl;
}

// ===== 管理员后台：查看借阅次数并上架/下架 =====
void adminShelf() {
    while (true) {
        lib.showResourceStats();
        std::cout << "输入要切换上下架的资源ID(0返回): ";
        int id = readInt();
        if (id == 0) break;
        Resource* r = lib.findResPub(id);
        if (!r) { std::cout << "  [错误] 资源不存在" << std::endl; continue; }
        bool on = !r->isOnShelf();      // 已上架则下架，已下架则上架
        lib.setShelf(id, on);
        std::cout << "  [成功] 《" << r->getName() << "》已" << (on ? "上架" : "下架")
            << (on ? "" : "，用户将无法搜索、借阅或预约") << std::endl;
    }
}

// ===== 管理员后台 =====
void adminMenu() {
    // 管理员密码验证
    std::cout << "管理员密码: ";
    std::string pwd = readLine();
    if (pwd != "admin123") {
        std::cout << "  [错误] 密码错误" << std::endl; return;
    }

    int c;
    do {
        std::cout << "\n===== 管理员后台 =====";
        std::cout << "\n1用户列表 2修改用户密码 3锁定/解锁借书权限 4添加资源 5借阅统计/上下架 0返回\n选择: ";
        c = readInt();
        try {
            if (c == 1) lib.showUsers();
            else if (c == 2) adminChangePwd();
            else if (c == 3) adminSetLock();
            else if (c == 4) addResource();
            else if (c == 5) adminShelf();
            else if (c != 0) std::cout << "  [提示] 无效选项" << std::endl;
        }
        catch (const std::exception& e) {
            std::cout << "  [错误] " << e.what() << std::endl;
        }
    } while (c != 0);
}

// ===== 借书（支持先搜索，可按个人借阅次数/总体热度排序）=====
void borrowFlow() {
    std::cout << "输入资源ID直接借阅，或输入关键词搜索(直接回车取消): ";
    std::string q = readLine();
    if (q.empty()) { std::cout << "  [已取消]" << std::endl; return; }

    bool allDigits = true;
    for (char ch : q)
        if (!std::isdigit(static_cast<unsigned char>(ch))) { allDigits = false; break; }
    if (allDigits) {
        // 纯数字且确实存在该资源ID时直接借阅，保持原有借阅方式；
        // 编号不存在时仍按关键词搜索（书名可能全是数字，如"1984"）
        long v = std::strtol(q.c_str(), nullptr, 10);
        if (v >= 0 && v <= 2147483647L && lib.resIdExists(static_cast<int>(v))) {
            lib.borrow(cur->getId(), static_cast<int>(v));
            return;
        }
    }

    std::cout << "排序方式: 0默认 1按我的借阅次数 2按总体借阅热度: ";
    int mode = readInt();
    if (mode < 0 || mode > 2) mode = 0;

    auto found = lib.searchResources(q, mode, cur->getId());
    if (found.empty()) {
        std::cout << "  [提示] 未找到匹配的已上架资源" << std::endl;
        return;
    }

    std::cout << "\n===== 搜索结果（共 " << found.size() << " 条）=====" << std::endl;
    int idx = 0;
    for (auto r : found) {
        std::cout << "  " << (++idx) << ") ";
        r->show();
        std::cout << "      我的借阅:" << lib.userBorrowCountOf(cur->getId(), r->getId())
            << "次  总体借阅:" << lib.borrowCountOf(r->getId()) << "次" << std::endl;
    }
    std::cout << "输入要借阅的资源ID(0取消): ";
    int rid = readInt();
    if (rid != 0) lib.borrow(cur->getId(), rid);
}

// ===== 用户菜单 =====
void menu() {
    bool teacher = cur->isTeacher();
    int c;
    do {
        std::cout << "\n===== " << (teacher ? "教师" : "学生") << "菜单 =====";
        if (cur->isFrozen()) std::cout << " 【冻结中】";
        if (cur->isLocked()) std::cout << " 【权限锁定】";
        std::cout << "\n1浏览资源 2借书(可搜索) 3还书 4续借 5预约 6查在借罚金 7缴已还图书罚金";
        if (teacher) std::cout << " 8逾期清单 9我的借阅 10预约队列 11用户列表 12时间推进";
        else std::cout << " 8时间推进 9我的借阅";
        std::cout << " 0退出\n选择: ";
        c = readInt();

        try {
            if (c == 1) lib.showResources();
            else if (c == 2) borrowFlow();
            else if (c == 3) { std::cout << "资源ID: "; int r = readInt(); lib.returnBook(cur->getId(), r); }
            else if (c == 4) { std::cout << "资源ID: "; int r = readInt(); lib.renew(cur->getId(), r); }
            else if (c == 5) { std::cout << "资源ID: "; int r = readInt(); lib.reserve(cur->getId(), r); }
            else if (c == 6) std::cout << "未缴罚金: " << lib.getUserFine(cur->getId()) << "元" << std::endl;
            else if (c == 7) lib.payFine(cur->getId());
            else if (c == 8 && teacher) lib.showOverdue();
            else if (c == 9) lib.showMyBorrow(cur->getId());
            else if (c == 10 && teacher) lib.showReservations();
            else if (c == 11 && teacher) lib.showUsers();
            else if ((c == 12 && teacher) || (c == 8 && !teacher)) gotoFuture();
            else if (c != 0) std::cout << "  [提示] 无效选项" << std::endl;
        }
        catch (const std::exception& e) {
            std::cout << "  [错误] " << e.what() << std::endl;
        }
    } while (c != 0);
    cur = nullptr;
}

// ===== 主函数 =====
int main() {
    initConsoleEncoding();   // Windows 控制台切换为 UTF-8，保证中文正确显示
    lib.loadUsers();
    lib.loadResources();
    lib.initDemo();
    lib.loadRecords();         // 恢复借阅记录并校正库存
    // 打开程序时，系统时间同步为设备当前时间（时间推进仅本次运行期间有效）
    lib.setCurrentTime(std::time(nullptr));
    lib.loadReservations();    // 恢复预约队列

    int c;
    do {
        std::cout << "\n===== 图书馆借阅管理系统 =====" << std::endl;
        std::cout << "1注册 2登录 3浏览资源 4管理员后台 0退出" << std::endl;
        std::cout << "选择: ";
        c = readInt();
        if (c == 1) reg();
        else if (c == 2) { doLogin(); if (cur) menu(); }
        else if (c == 3) lib.showResources();
        else if (c == 4) adminMenu();
        else if (c != 0) std::cout << "  [提示] 无效选项" << std::endl;
    } while (c != 0);

    lib.saveUsers();
    lib.saveResources();
    lib.saveRecords();
    lib.saveReservations();
    std::cout << "  [已保存数据，再见]" << std::endl;
    restoreConsoleEncoding();   // 恢复控制台原代码页
    return 0;
}
