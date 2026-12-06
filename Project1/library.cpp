#include "library.h"
#include "date_util.h"
#include "encoding.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <limits>
#include <cctype>
#include <cstdlib>
#include <stdexcept>
#include <ctime>
#include <algorithm>

// 严格整数解析（旧存档兼容用）
static bool toInt(const std::string& s, int& out) {
    if (s.empty()) return false;
    char* end = nullptr;
    long v = std::strtol(s.c_str(), &end, 10);
    if (end == s.c_str() || *end != '\0') return false;
    out = static_cast<int>(v);
    return true;
}

// ===== 搜索辅助：ASCII 大小写不敏感的子串匹配 =====
// 只转换英文字母，GBK 中文多字节字符原样保留，避免受系统区域设置影响。
static std::string lowerAscii(std::string s) {
    for (auto& c : s)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return s;
}

static bool containsCI(const std::string& hay, const std::string& needle) {
    if (needle.empty()) return true;
    return lowerAscii(hay).find(lowerAscii(needle)) != std::string::npos;
}

// 名称、编号、作者、ISBN、期号、格式均可作为搜索字段
static bool matchResource(const Resource* r, const std::string& key) {
    if (!r) return false;
    if (key.empty()) return true;
    if (containsCI(r->getName(), key)) return true;
    if (containsCI(std::to_string(r->getId()), key)) return true;
    if (r->getType() == ResourceType::BOOK) {
        const Book* b = static_cast<const Book*>(r);
        return containsCI(b->getAuthor(), key) || containsCI(b->getIsbn(), key);
    }
    if (r->getType() == ResourceType::MAGAZINE)
        return containsCI(static_cast<const Magazine*>(r)->getIssue(), key);
    return containsCI(static_cast<const Electronic*>(r)->getFormat(), key);
}

Library::~Library() {
    for (auto r : resources) delete r;
    for (auto u : users) delete u;
}

// ========== 查找 ==========
Resource* Library::findRes(int id) {
    for (auto r : resources) {
        if (r && r->getId() == id) return r;
    }
    return nullptr;
}

const Resource* Library::findRes(int id) const {
    for (auto r : resources) {
        if (r && r->getId() == id) return r;
    }
    return nullptr;
}

User* Library::findUser(const std::string& id) {
    for (auto u : users) if (u && u->getId() == id) return u;
    return nullptr;
}

const User* Library::findUser(const std::string& id) const {
    for (auto u : users) if (u && u->getId() == id) return u;
    return nullptr;
}

BorrowRecord* Library::findActive(const std::string& uid, int rid) {
    for (auto& r : records)
        if (r.getUserId() == uid && r.getResourceId() == rid && !r.isReturned())
            return &r;
    return nullptr;
}

double Library::rateOf(int rid) const {
    for (auto r : resources)
        if (r && r->getId() == rid) return r->fineRate();
    return 0.0;
}

// 电子资源到期自动归还；同时释放用户的借阅配额
void Library::autoExpireElec() {
    bool changed = false;
    for (auto& r : records) {
        if (!r.isReturned() && r.getResType() == ResourceType::ELECTRONIC
            && r.getDueTime() <= currentTime) {
            r.autoExpire();
            User* u = findUser(r.getUserId());
            if (u) u->decBorrowed();
            changed = true;
        }
    }
    if (changed) {
        saveRecords();
        saveUsers();
    }
}

// 逾期判断统一使用系统时间 currentTime（模拟时间），不再误用真实时钟
bool Library::hasOverdueRecord(const std::string& uid) const {
    for (const auto& rec : records) {
        if (rec.getUserId() != uid) continue;
        if (rec.isReturned()) continue;
        if (rec.overdueDays(currentTime) > 0) return true;
    }
    return false;
}

void Library::advanceDays(int days) {
    if (days < 0) throw std::runtime_error("推进天数不能为负");
    currentTime += static_cast<time_t>(days) * 24 * 3600;
    autoExpireElec();
    saveRecords();   // 保存系统时间与到期记录
}

User* Library::login(const std::string& id, const std::string& pwd) {
    autoExpireElec();
    User* u = findUser(id);
    if (!u || u->getPassword() != pwd) return nullptr;
    return u;
}

// ========== 初始化（防重复）==========
void Library::initDemo() {
    if (demoLoaded) return;

    Resource* r1 = findRes(1);
    if (!r1) {
        resources.push_back(new Book(1, "C++ Primer", "Stanley Lippman", "978-0133976892", 3));
    }
    else if (r1->getType() == ResourceType::BOOK) {
        Book* b = static_cast<Book*>(r1);
        // 旧版存档没有作者/ISBN 字段，补全演示数据（不影响其他资源）
        if (b->getAuthor() == "未知" || b->getAuthor().empty()) b->setAuthor("Stanley Lippman");
        if (b->getIsbn() == "未知" || b->getIsbn().empty()) b->setIsbn("978-0133976892");
    }

    Resource* r2 = findRes(2);
    if (!r2) {
        resources.push_back(new Magazine(2, "计算机学报", "2026-01", 2));
    }
    else if (r2->getType() == ResourceType::MAGAZINE) {
        Magazine* m = static_cast<Magazine*>(r2);
        if (m->getIssue() == "未知" || m->getIssue().empty()) m->setIssue("2026-01");
    }

    Resource* r3 = findRes(3);
    if (!r3) {
        resources.push_back(new Electronic(3, "在线算法课程", "PDF"));
    }
    else if (r3->getType() == ResourceType::ELECTRONIC) {
        Electronic* e = static_cast<Electronic*>(r3);
        if (e->getFormat() == "未知" || e->getFormat().empty()) e->setFormat("PDF");
    }

    if (!idExists("S001000001")) users.push_back(new Student("S001000001", "张三", "123456", "计科1班"));
    if (!idExists("T20260001")) users.push_back(new Teacher("T20260001", "李老师", "123456", "计算机系"));
    demoLoaded = true;
}

bool Library::addUser(User* u) {
    if (!u) return false;
    // 查重：编号已存在则释放对象并返回失败
    if (findUser(u->getId())) {
        delete u;
        return false;
    }
    users.push_back(u);
    return true;
}

// ========== ISBN-13 校验（格式 + 校验位）==========
bool Library::isValidISBN(const std::string& isbn) {
    std::string d;
    for (char c : isbn) {
        if (c == '-' || c == ' ') continue;
        if (!std::isdigit((unsigned char)c)) return false;
        d += c;
    }
    if (d.size() != 13) return false;
    if (d.substr(0, 3) != "978" && d.substr(0, 3) != "979") return false;
    int sum = 0;
    for (int i = 0; i < 12; ++i) {
        int v = d[i] - '0';
        sum += (i % 2 == 0) ? v : v * 3;
    }
    int check = (10 - (sum % 10)) % 10;
    return check == (d[12] - '0');
}

// ========== 添加图书 ==========
bool Library::addBook(int id, const std::string& name, const std::string& author,
    const std::string& isbn, int total) {
    if (findRes(id)) throw std::runtime_error("资源ID已存在");
    if (name.empty()) throw std::runtime_error("书名不能为空");
    if (!isValidISBN(isbn)) throw std::runtime_error("ISBN格式或校验位错误(须合法ISBN-13)");
    if (total <= 0) throw std::runtime_error("馆藏数量须大于0");
    resources.push_back(new Book(id, name, author, isbn, total));
    saveResources();
    std::cout << "  [成功] 已添加图书《" << name << "》" << std::endl;
    return true;
}

// ========== 添加杂志 ==========
bool Library::addMagazine(int id, const std::string& name, const std::string& issue, int total) {
    if (findRes(id)) throw std::runtime_error("资源ID已存在");
    if (name.empty()) throw std::runtime_error("杂志名不能为空");
    if (issue.empty()) throw std::runtime_error("期号不能为空");
    if (total <= 0) throw std::runtime_error("馆藏数量须大于0");
    resources.push_back(new Magazine(id, name, issue, total));
    saveResources();
    std::cout << "  [成功] 已添加杂志《" << name << "》" << std::endl;
    return true;
}

// ========== 添加电子资源 ==========
bool Library::addElectronic(int id, const std::string& name, const std::string& format) {
    if (findRes(id)) throw std::runtime_error("资源ID已存在");
    if (name.empty()) throw std::runtime_error("资源名不能为空");
    if (format.empty()) throw std::runtime_error("格式不能为空(如PDF/MP4)");
    resources.push_back(new Electronic(id, name, format));
    saveResources();
    std::cout << "  [成功] 已添加电子资源《" << name << "》" << std::endl;
    return true;
}

// ========== 展示 ==========
void Library::showResources(bool includeOffShelf) const {
    std::cout << "===== 资源列表 =====" << std::endl;
    bool any = false;
    for (auto r : resources) {
        if (!includeOffShelf && !r->isOnShelf()) continue;   // 用户端不显示已下架资源
        r->show();
        any = true;
    }
    if (!any) std::cout << "  (暂无资源)" << std::endl;
}

// ========== 搜索与借阅统计 ==========
int Library::borrowCountOf(int rid) const {
    int n = 0;
    for (const auto& br : records)
        if (br.getResourceId() == rid) ++n;   // 历史全部借阅记录（含已还）
    return n;
}

int Library::userBorrowCountOf(const std::string& uid, int rid) const {
    int n = 0;
    for (const auto& br : records)
        if (br.getUserId() == uid && br.getResourceId() == rid) ++n;
    return n;
}

std::vector<const Resource*> Library::searchResources(const std::string& key, int sortMode,
    const std::string& uid, bool includeOffShelf) const {
    std::vector<const Resource*> out;
    for (auto r : resources) {
        if (!r) continue;
        if (!includeOffShelf && !r->isOnShelf()) continue;
        if (matchResource(r, key)) out.push_back(r);
    }

    if (sortMode == 1) {
        // 1) 自己先前借过该资源越多越靠前；相同则按总体热度，最后按编号
        std::stable_sort(out.begin(), out.end(),
            [&](const Resource* a, const Resource* b) {
                int ca = userBorrowCountOf(uid, a->getId());
                int cb = userBorrowCountOf(uid, b->getId());
                if (ca != cb) return ca > cb;
                int ta = borrowCountOf(a->getId());
                int tb = borrowCountOf(b->getId());
                if (ta != tb) return ta > tb;
                return a->getId() < b->getId();
            });
    }
    else if (sortMode == 2) {
        // 2) 总体借阅热度：历史借阅次数越多越靠前
        std::stable_sort(out.begin(), out.end(),
            [&](const Resource* a, const Resource* b) {
                int ta = borrowCountOf(a->getId());
                int tb = borrowCountOf(b->getId());
                if (ta != tb) return ta > tb;
                return a->getId() < b->getId();
            });
    }
    else {
        std::stable_sort(out.begin(), out.end(),
            [](const Resource* a, const Resource* b) {
                return a->getId() < b->getId();
            });
    }
    return out;
}

void Library::showUsers() const {
    std::cout << "===== 用户列表 =====" << std::endl;
    for (auto u : users) u->show();
}

void Library::showReservations() const { reservations.show(); }

void Library::showOverdue() {
    autoExpireElec();
    std::cout << "===== 逾期清单 =====" << std::endl;
    bool any = false;
    for (auto& r : records) {
        if (r.isReturned()) continue;
        int d = r.overdueDays(currentTime);
        if (d > 0) {
            any = true;
            std::cout << "  用户#" << r.getUserId() << " 资源#" << r.getResourceId()
                << " 逾期" << d << "天" << std::endl;
        }
    }
    if (!any) std::cout << "  无逾期" << std::endl;
}

// ========== 业务 ==========
void Library::borrow(const std::string& uid, int rid) {
    autoExpireElec();
    User* u = findUser(uid);
    Resource* r = findRes(rid);
    if (!u || !r) throw std::runtime_error("用户或资源不存在");
    if (!r->isOnShelf()) throw std::runtime_error("该资源已下架，暂停借阅");
    bool overdue = hasOverdueRecord(uid);
    if (u->isFrozen() || overdue)
        throw std::runtime_error("账号已冻结：存在逾期图书或未缴罚金，请处理后再操作");
    if (u->isLocked()) throw std::runtime_error("借书权限已被管理员锁定，请联系管理员");
    if (u->getBorrowedCount() >= u->getMaxBorrow()) throw std::runtime_error("借阅数量超限");
    if (findActive(uid, rid)) throw std::runtime_error("已借阅该资源");
    if (!r->isElectronic() && r->getAvailable() <= 0) throw std::runtime_error("无库存，请预约");

    // 预约优先：有预约时只有队首可借
    if (!r->isElectronic()) {
        const ResItem* head = reservations.front(rid);
        if (head && head->userId != uid)
            throw std::runtime_error("该资源已有预约，请先预约并等待通知");
        if (head) reservations.removeFront(rid);
    }

    if (!r->isElectronic()) r->decAvailable();
    time_t due = currentTime + static_cast<time_t>(r->getLoanDays()) * 86400;
    records.push_back(BorrowRecord(uid, rid, r->getType(), currentTime, due));
    u->incBorrowed();
    saveResources();
    saveRecords();
    saveUsers();
    saveReservations();
    std::cout << "  [成功] 借阅《" << r->getName() << "》应还:"
        << DateUtil::format(due) << std::endl;
}

void Library::returnBook(const std::string& uid, int rid) {
    autoExpireElec();
    User* u = findUser(uid);
    Resource* r = findRes(rid);
    if (!u || !r) throw std::runtime_error("用户或资源不存在");
    BorrowRecord* br = findActive(uid, rid);
    if (!br) throw std::runtime_error("未找到未归还记录（电子资源可能已自动到期）");

    int od = br->overdueDays(currentTime);
    double fineVal = od * r->fineRate() * u->fineFactor();
    if (fineVal > 20.0) fineVal = 20.0;
    br->markReturn(currentTime, fineVal);

    if (!r->isElectronic()) r->incAvailable();
    u->decBorrowed();

    std::cout << "  [成功] 归还《" << r->getName() << "》";
    if (od > 0) {
        std::cout << " 逾期" << od << "天，罚金:" << br->getFine() << "元";
        u->addFine(br->getFine());
        std::cout << "，账号已冻结";
    }
    std::cout << std::endl;

    // 预约保留在队列中，只有队首可借；这里仅通知
    const ResItem* head = reservations.front(rid);
    if (head)
        std::cout << "  [通知] 预约者 " << head->userId << " 可优先借阅" << std::endl;

    saveResources();
    saveRecords();
    saveUsers();
}

void Library::renew(const std::string& uid, int rid) {
    autoExpireElec();
    User* u = findUser(uid);
    Resource* r = findRes(rid);
    BorrowRecord* br = findActive(uid, rid);
    if (!u || !r || !br) throw std::runtime_error("未找到未归还记录");
    bool overdue = hasOverdueRecord(uid);
    if (u->isFrozen() || overdue)
        throw std::runtime_error("账号已冻结：存在逾期图书或未缴罚金，请处理后再操作");
    if (u->isLocked()) throw std::runtime_error("借书权限已被管理员锁定，请联系管理员");

    if (r->isElectronic()) throw std::runtime_error("电子资源无需续借");
    if (br->getRenewCount() >= 2) throw std::runtime_error("续借次数超限");
    if (br->overdueDays(currentTime) > 0) throw std::runtime_error("逾期不可续借");
    if (hasReserve(rid)) {
        throw std::runtime_error("该资源已有预约，无法续借");
    }
    br->renew(static_cast<long long>(r->getLoanDays()) * 86400);
    saveRecords();
    std::cout << "  [成功] 续借，新应还:" << DateUtil::format(br->getDueTime()) << std::endl;
}

void Library::reserve(const std::string& uid, int rid) {
    autoExpireElec();
    User* u = findUser(uid);
    Resource* r = findRes(rid);
    if (!u || !r) throw std::runtime_error("用户或资源不存在");
    if (!r->isOnShelf()) throw std::runtime_error("该资源已下架，暂停预约");
    bool overdue = hasOverdueRecord(uid);
    if (u->isFrozen() || overdue)
        throw std::runtime_error("账号已冻结：存在逾期图书或未缴罚金，请处理后再操作");
    if (u->isLocked()) throw std::runtime_error("借书权限已被管理员锁定，请联系管理员");

    if (r->isElectronic()) throw std::runtime_error("电子资源不限量，无需预约");
    if (findActive(uid, rid)) throw std::runtime_error("您已借阅该资源，无需预约");
    if (r->getAvailable() > 0 && !reservations.hasResource(rid))
        throw std::runtime_error("还有库存，请直接借");
    if (reservations.has(uid, rid)) throw std::runtime_error("您已预约该资源");
    reservations.add(uid, rid, u->isTeacher());
    saveReservations();
    std::cout << "  [成功] 已加入预约队列" << std::endl;
}

bool Library::hasReserve(int rid) const {
    return reservations.hasResource(rid);
}

// 与归还结算保持同一公式：逾期天数 x 资源费率 x 身份系数，单本上限20元
double Library::getUserFine(const std::string& uid) const {
    const User* u = findUser(uid);
    if (!u) return 0.0;
    double total = 0.0;
    for (const auto& br : records) {
        if (br.getUserId() != uid || br.isReturned()) continue;
        int od = br.overdueDays(currentTime);
        if (od <= 0) continue;
        double f = od * rateOf(br.getResourceId()) * u->fineFactor();
        if (f > 20.0) f = 20.0;
        total += f;
    }
    return total;
}

void Library::payFine(const std::string& uid) {
    autoExpireElec();
    User* u = findUser(uid);
    if (!u) return;
    if (u->getUnpaidFine() <= 0) {
        std::cout << "  无欠费（注：在借图书逾期罚金需归还图书时结算）" << std::endl;
        return;
    }
    std::cout << "  应缴:" << u->getUnpaidFine() << "元，确认缴纳?(1确认/0取消): ";
    int c = 0;
    while (!(std::cin >> c)) {
        if (std::cin.eof()) { std::cout << std::endl; return; }
        std::cin.clear();
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        std::cout << "  输入无效，请输入数字: ";
    }
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    if (c == 1) {
        u->payFine();
        saveUsers();
        std::cout << "  [成功] 罚金已缴清，账号已解冻" << std::endl;
    }
    else {
        std::cout << "  已取消" << std::endl;
    }
}

// ========== 管理员后台 ==========
bool Library::adminSetPassword(const std::string& uid, const std::string& newPwd) {
    User* u = findUser(uid);
    if (!u) throw std::runtime_error("用户不存在");
    u->setPassword(newPwd);
    saveUsers();
    return true;
}

bool Library::adminSetLocked(const std::string& uid, bool locked) {
    User* u = findUser(uid);
    if (!u) throw std::runtime_error("用户不存在");
    u->setLocked(locked);
    saveUsers();
    return true;
}

// 管理员查看每种资源被借阅的总次数与当前上下架状态
void Library::showResourceStats() const {
    std::cout << "===== 资源借阅统计（历史总借阅次数）=====" << std::endl;
    if (resources.empty()) { std::cout << "  (暂无资源)" << std::endl; return; }
    for (auto r : resources)
        std::cout << "  #" << r->getId() << " 《" << r->getName() << "》"
        << " 借阅:" << borrowCountOf(r->getId()) << "次"
        << " 状态:" << (r->isOnShelf() ? "已上架" : "已下架") << std::endl;
}

// 管理员上架/下架：下架后用户搜索和列表中都看不到，也不能借阅/预约
bool Library::setShelf(int rid, bool onShelf) {
    Resource* r = findRes(rid);
    if (!r) throw std::runtime_error("资源不存在");
    r->setOnShelf(onShelf);
    saveResources();
    return true;
}

// ========== 持久化（用户）==========
void Library::saveUsers() const {
    std::ofstream ofs("users.txt");
    if (!ofs) return;
    for (auto u : users)
        ofs << std::quoted(u->getId()) << " " << std::quoted(u->getName()) << " "
        << std::quoted(u->getPassword()) << " " << std::quoted(u->getDept()) << " "
        << u->getBorrowedCount() << " " << u->getMaxBorrow() << " "
        << (u->isFrozen() ? 1 : 0) << " " << u->getUnpaidFine() << " "
        << (u->isTeacher() ? 1 : 0) << " " << (u->isLocked() ? 1 : 0) << "\n";
}

void Library::loadUsers() {
    std::istringstream in(readTextFile("users.txt"));
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream ls(line);
        std::string id, name, pwd, dept;
        int bc = 0, mb = 0, fr = 0, isT = 0;
        double uf = 0.0;
        if (!(ls >> std::quoted(id) >> std::quoted(name) >> std::quoted(pwd)
            >> std::quoted(dept) >> bc >> mb >> fr >> uf >> isT)) continue;
        int lock = 0;
        ls >> lock;   // 新字段：是否被管理员锁定借书权限（旧存档无此字段，默认0）
        (void)mb;   // 上限由身份类型决定，避免存档篡改
        if (findUser(id)) continue;
        User* u = isT ? static_cast<User*>(new Teacher(id, name, pwd, dept))
            : static_cast<User*>(new Student(id, name, pwd, dept));
        u->restoreState(bc, fr != 0, uf);
        u->setLocked(lock != 0);
        users.push_back(u);
    }
}

// ========== 持久化（资源）==========
void Library::saveResources() const {
    std::ofstream ofs("resources.txt");
    if (!ofs) return;
    for (auto r : resources) {
        ofs << static_cast<int>(r->getType()) << " " << r->getId() << " "
            << std::quoted(r->getName()) << " " << r->getTotal() << " "
            << r->getAvailable() << " " << r->getLoanDays() << " ";
        if (r->getType() == ResourceType::BOOK) {
            const Book* b = static_cast<const Book*>(r);
            ofs << std::quoted(b->getAuthor()) << " " << std::quoted(b->getIsbn());
        }
        else if (r->getType() == ResourceType::MAGAZINE) {
            ofs << std::quoted(static_cast<const Magazine*>(r)->getIssue());
        }
        else {
            ofs << std::quoted(static_cast<const Electronic*>(r)->getFormat());
        }
        ofs << " " << (r->isOnShelf() ? 1 : 0);   // 新增字段：1上架 / 0下架
        ofs << "\n";
    }
}

void Library::loadResources() {
    std::istringstream in(readTextFile("resources.txt"));
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream ls(line);
        int type = -1, id = 0, total = 0, avail = 0, days = 0;
        std::string name;
        bool legacy = false;

        if (!(ls >> type >> id >> std::quoted(name) >> total >> avail >> days)) {
            // 兼容旧版无引号格式：名称可能含空格，最后三个整数为 total/avail/days
            std::istringstream old(line);
            std::vector<std::string> tok;
            std::string w;
            while (old >> w) tok.push_back(w);
            if (tok.size() < 6) continue;
            int v0 = 0, v1 = 0, v2 = 0, v3 = 0, v4 = 0;
            if (!toInt(tok[0], v0) || !toInt(tok[1], v1)) continue;
            size_t n = tok.size();
            if (!toInt(tok[n - 3], v2) || !toInt(tok[n - 2], v3) || !toInt(tok[n - 1], v4))
                continue;
            type = v0;
            id = v1;
            total = v2;
            avail = v3;
            days = v4;
            name.clear();
            for (size_t i = 2; i + 3 < n; ++i) {
                if (!name.empty()) name += " ";
                name += tok[i];
            }
            if (name.empty()) continue;
            legacy = true;
        }
        if (type < 0 || type > 2) continue;
        if (findRes(id)) continue;

        std::string extra1 = "未知", extra2 = "未知";
        if (!legacy && !(ls >> std::quoted(extra1))) extra1 = "未知";

        Resource* r = nullptr;
        if (type == 0) {
            if (!legacy && !(ls >> std::quoted(extra2))) extra2 = "未知";
            r = new Book(id, name, extra1, extra2, total);
        }
        else if (type == 1) {
            r = new Magazine(id, name, extra1, total);
        }
        else {
            r = new Electronic(id, name, extra1);
        }
        if (!legacy) {
            int shelf = 0;
            // 可选字段：旧存档没有该字段，读取失败时保持默认上架
            if (ls >> shelf) r->setOnShelf(shelf != 0);
        }
        r->setAvailable(avail);
        r->setLoanDays(days);
        resources.push_back(r);
    }
}

// ========== 持久化（借阅记录）==========
void Library::saveRecords() const {
    std::ofstream ofs("records.txt");
    if (!ofs) return;
    ofs << "#time " << static_cast<long long>(currentTime) << "\n";
    for (const auto& r : records) {
        ofs << r.getUserId() << " " << r.getResourceId() << " "
            << static_cast<int>(r.getResType()) << " " << (r.isReturned() ? 1 : 0) << " "
            << r.getFine() << " " << r.getRenewCount() << " "
            << static_cast<long long>(r.getBorrowTime()) << " "
            << static_cast<long long>(r.getDueTime()) << " "
            << static_cast<long long>(r.getReturnTime()) << "\n";
    }
}

void Library::loadRecords() {
    std::istringstream in(readTextFile("records.txt"));
    records.clear();
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        if (line[0] == '#') {
            std::istringstream hs(line.substr(1));
            std::string tag;
            long long t = 0;
            if (hs >> tag >> t && tag == "time")
                currentTime = static_cast<time_t>(t);
            continue;
        }
        std::istringstream ls(line);
        std::string uid;
        int rid = 0, type = 0, ret = 0, renew = 0;
        double fine = 0.0;
        long long bt = 0, dt = 0, rt = 0;
        if (ls >> uid >> rid >> type >> ret >> fine >> renew >> bt >> dt >> rt) {
            if (!findUser(uid) || !findRes(rid)) continue;   // 跳过孤儿记录
            records.push_back(BorrowRecord(uid, rid, static_cast<ResourceType>(type),
                static_cast<time_t>(bt), static_cast<time_t>(dt),
                static_cast<time_t>(rt), ret != 0, fine, renew));
            continue;
        }
        // 兼容旧版 6 字段存档（无时间字段）：以当前时间为基准补全
        std::istringstream old(line);
        if (!(old >> uid >> rid >> type >> ret >> fine >> renew)) continue;
        if (!findUser(uid) || !findRes(rid)) continue;
        Resource* res = findRes(rid);
        time_t b = currentTime;
        time_t d = currentTime + static_cast<time_t>(res->getLoanDays()) * 86400;
        time_t r = ret ? currentTime : 0;
        records.push_back(BorrowRecord(uid, rid, static_cast<ResourceType>(type),
            b, d, r, ret != 0, fine, renew));
    }

    // 由记录反推库存与借阅数，修复旧存档中的不一致
    for (auto r : resources) {
        if (r->isElectronic()) continue;
        int active = 0;
        for (const auto& br : records)
            if (!br.isReturned() && br.getResourceId() == r->getId()
                && br.getResType() != ResourceType::ELECTRONIC)
                ++active;
        r->setAvailable(r->getTotal() - active);
    }
    for (auto u : users) {
        int active = 0;
        for (const auto& br : records)
            if (br.getUserId() == u->getId() && !br.isReturned())
                ++active;
        u->restoreState(active, u->isFrozen(), u->getUnpaidFine());
    }
}

// ========== 持久化（预约队列）==========
void Library::saveReservations() const {
    std::ofstream ofs("reservations.txt");
    if (!ofs) return;
    for (const auto& x : reservations.getItems())
        ofs << x.userId << " " << x.resourceId << " " << (x.teacher ? 1 : 0) << "\n";
}

void Library::loadReservations() {
    std::istringstream in(readTextFile("reservations.txt"));
    std::string uid;
    int rid = 0, t = 0;
    while (in >> uid >> rid >> t) {
        User* u = findUser(uid);
        Resource* r = findRes(rid);
        if (u && r && !r->isElectronic())
            reservations.add(uid, rid, u->isTeacher());
    }
}

void Library::showMyBorrow(const std::string& uid) {
    User* u = findUser(uid);
    if (!u)
        throw std::runtime_error("用户不存在");

    std::cout << "\n===== 我的借阅列表 =====\n";
    bool hasRecord = false;
    for (auto& br : this->records) {
        if (br.getUserId() == uid && !br.isReturned()) {
            hasRecord = true;
            int rid = br.getResourceId();
            Resource* r = findRes(rid);
            int od = br.overdueDays(currentTime);

            std::cout << "资源ID：" << rid
                << " 书名：" << (r ? r->getName() : std::string("已删除"))
                << " 应还时间：" << DateUtil::format(br.getDueTime());
            if (od > 0) {
                std::cout << " 【已逾期" << od << "天】";
            }
            std::cout << std::endl;
        }
    }
    if (!hasRecord) {
        std::cout << "暂无在借图书\n";
    }
    std::cout << "========================\n";
}
