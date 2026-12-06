// =====================================================================
// 文件：library.cpp —— Library 核心类的实现
// 本文件完成的工作：实现整个图书馆系统的全部业务逻辑与数据持久化：
//   1) 查找类：按ID/编号查找资源、用户、未还借阅记录；
//   2) 时间类：系统模拟时间推进、电子资源到期自动归还；
//   3) 初始化：演示数据加载（防重复）；
//   4) 校验类：ISBN-13 格式与校验位验证；
//   5) 添加类：添加图书/杂志/电子资源（含合法性检查、立即存盘）；
//   6) 核心业务：借书、还书、续借、预约、罚金计算与缴纳；
//   7) 搜索与统计：关键词搜索、按个人借阅次数/总体热度排序、
//      资源借阅次数统计与上下架（下架资源不参与用户端搜索和借阅）；
//   8) 管理员后台：修改用户密码、锁定/解锁借书权限、上架/下架资源；
//   9) 展示类：资源列表、用户列表、预约队列、逾期清单、我的借阅；
//  10) 持久化：用户/资源/借阅记录/预约队列四类数据的存档与恢复，
//      并兼容旧版存档格式、修复旧存档中的不一致。
// =====================================================================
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
// 完成的工作：把字符串整体解析为 int（前后不允许有多余字符），
//   用于读取旧版无引号存档中的数字字段；解析失败返回 false。
static bool toInt(const std::string& s, int& out) {
    if (s.empty()) return false;
    char* end = nullptr;
    long v = std::strtol(s.c_str(), &end, 10);
    if (end == s.c_str() || *end != '\0') return false;
    out = static_cast<int>(v);
    return true;
}

// ===== 搜索辅助 =====
// lowerAscii 完成的工作：只把 ASCII 大写字母转成小写，实现英文不区分大小写；
//   中文字符(GBK 多字节)原样保留，不受系统区域设置影响。
static std::string lowerAscii(std::string s) {
    for (auto& c : s)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return s;
}

// containsCI 完成的工作：判断 hay 是否包含 needle（英文不区分大小写）。
static bool containsCI(const std::string& hay, const std::string& needle) {
    if (needle.empty()) return true;
    return lowerAscii(hay).find(lowerAscii(needle)) != std::string::npos;
}

// matchResource 完成的工作：判断资源是否命中关键词。
//   名称、编号、作者、ISBN、期号、格式任一字段包含关键词即算命中。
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

// 析构函数完成的工作：释放所有 new 出来的资源对象和用户对象，
//   防止程序退出时内存泄漏（vector 本身只释放指针，不释放对象）。
Library::~Library() {
    for (auto r : resources) delete r;
    for (auto u : users) delete u;
}

// ========== 查找 ==========
// findRes 完成的工作：遍历资源列表，按 ID 返回第一个匹配的资源指针，
//   找不到返回 nullptr。const 版本供 const 成员函数/const 对象使用。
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

// findUser 完成的工作：遍历用户列表，按编号返回匹配的用户指针。
User* Library::findUser(const std::string& id) {
    for (auto u : users) if (u && u->getId() == id) return u;
    return nullptr;
}

const User* Library::findUser(const std::string& id) const {
    for (auto u : users) if (u && u->getId() == id) return u;
    return nullptr;
}

// findActive 完成的工作：找某用户借阅某资源且"尚未归还"的记录，
//   用于借书查重、还书定位记录、续借定位记录等场景。
BorrowRecord* Library::findActive(const std::string& uid, int rid) {
    for (auto& r : records)
        if (r.getUserId() == uid && r.getResourceId() == rid && !r.isReturned())
            return &r;
    return nullptr;
}

// rateOf 完成的工作：查某资源每日罚金费率（逾期罚金=天数x费率x身份系数），
//   资源不存在时返回 0（不计罚金）。
double Library::rateOf(int rid) const {
    for (auto r : resources)
        if (r && r->getId() == rid) return r->fineRate();
    return 0.0;
}

// 电子资源到期自动归还；同时释放用户的借阅配额
// autoExpireElec 完成的工作：扫描所有未归还记录，凡是电子资源且
//   应还时间已到(<=系统时间)的，标记为自动归还、释放该用户一个借阅额度；
//   有变化则立即保存记录与用户数据。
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
// hasOverdueRecord 完成的工作：判断某用户是否存在逾期未还的记录，
//   借书/续借/预约前都要用它检查，有逾期则冻结所有新业务。
bool Library::hasOverdueRecord(const std::string& uid) const {
    for (const auto& rec : records) {
        if (rec.getUserId() != uid) continue;
        if (rec.isReturned()) continue;
        if (rec.overdueDays(currentTime) > 0) return true;
    }
    return false;
}

// advanceDays 完成的工作：把系统模拟时间向前推进 N 天，
//   随后立即触发电子资源到期自动归还，并把新的系统时间保存到存档。
void Library::advanceDays(int days) {
    if (days < 0) throw std::runtime_error("推进天数不能为负");
    currentTime += static_cast<time_t>(days) * 24 * 3600;
    autoExpireElec();
    saveRecords();   // 保存系统时间与到期记录
}

// login 完成的工作：登录校验——编号存在且密码完全一致才返回用户指针，
//   否则返回 nullptr。登录前先触发电子资源到期检查。
//   注意：借书权限被管理员锁定的用户仍可登录，只是不能借书/续借/预约。
User* Library::login(const std::string& id, const std::string& pwd) {
    autoExpireElec();
    User* u = findUser(id);
    if (!u || u->getPassword() != pwd) return nullptr;
    return u;
}

// ========== 初始化（防重复）==========
// initDemo 完成的工作：向空系统注入演示数据，方便首次运行即可测试：
//   资源：1号图书《C++ Primer》、2号杂志《计算机学报》、3号电子资源；
//   用户：学生 S001000001(张三)、教师 T20260001(李老师)；
//   demoLoaded 标记保证只初始化一次；旧版存档缺作者/ISBN/期号等字段时补全。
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

// addUser 完成的工作：把新用户加入系统；编号已存在则删除新对象
//   （防止内存泄漏）并返回 false，否则加入列表返回 true。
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
// isValidISBN 完成的工作：校验 ISBN-13 是否合法：
//   1) 去掉连字符/空格后必须恰好 13 位数字；
//   2) 前缀必须是 978 或 979；
//   3) 按公式计算校验位：奇数位(第1,3,...位)乘1、偶数位乘3，
//      前12位加权求和后，校验位=(10-和%10)%10，须与第13位一致。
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
// addBook 完成的工作：管理员添加一本图书：
//   校验 ID 不重复、书名非空、ISBN 合法、馆藏数量>0（不合法抛异常），
//   通过后创建 Book 对象加入列表并立即存盘。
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
// addMagazine 完成的工作：管理员添加一种杂志：
//   校验 ID 不重复、刊名非空、期号非空、馆藏数量>0，通过后存盘。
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
// addElectronic 完成的工作：管理员添加一个电子资源：
//   校验 ID 不重复、资源名非空、格式非空，通过后存盘。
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
// showResources 完成的工作：显示资源列表（调用每个资源的多态 show）。
//   默认只显示已上架资源；管理员统计界面传 true 可查看含下架在内的全部资源。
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
// borrowCountOf 完成的工作：统计某资源的历史总借阅次数（含已归还记录），
//   作为"总体借阅热度"的排序依据，也是管理员统计表的借阅次数。
int Library::borrowCountOf(int rid) const {
    int n = 0;
    for (const auto& br : records)
        if (br.getResourceId() == rid) ++n;
    return n;
}

// userBorrowCountOf 完成的工作：统计某用户此前借过某资源的次数，
//   作为"按自己先前借阅数量"排序的依据。
int Library::userBorrowCountOf(const std::string& uid, int rid) const {
    int n = 0;
    for (const auto& br : records)
        if (br.getUserId() == uid && br.getResourceId() == rid) ++n;
    return n;
}

// searchResources 完成的工作：按关键词搜索资源并排序，返回匹配结果。
//   sortMode=0：按资源编号升序（默认，便于按 ID 查找）；
//   sortMode=1：按当前用户借过该资源的次数降序（自己的借阅偏好优先），
//               次数相同时按总体热度、再按编号排序；
//   sortMode=2：按总体借阅热度（历史借阅次数）降序。
//   默认过滤掉已下架资源，下架资源不会出现在借书搜索结果里。
std::vector<const Resource*> Library::searchResources(const std::string& key, int sortMode,
    const std::string& uid, bool includeOffShelf) const {
    std::vector<const Resource*> out;
    for (auto r : resources) {
        if (!r) continue;
        if (!includeOffShelf && !r->isOnShelf()) continue;
        if (matchResource(r, key)) out.push_back(r);
    }

    if (sortMode == 1) {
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

// showUsers 完成的工作：显示所有用户列表（教师功能/管理员后台），
//   可看到每个账号的已借数量、罚金、冻结与权限锁定状态。
void Library::showUsers() const {
    std::cout << "===== 用户列表 =====" << std::endl;
    for (auto u : users) u->show();
}

// showReservations 完成的工作：显示预约队列（转交给 ReservationQueue）。
void Library::showReservations() const { reservations.show(); }

// showOverdue 完成的工作：逾期清单（教师功能）——先处理电子资源到期，
//   再逐条检查未还记录，列出所有逾期记录及逾期天数。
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
// borrow 完成的工作：借书核心流程，依次检查：
//   1) 用户/资源必须存在，且资源处于上架状态（下架资源暂停借阅）；
//   2) 账号未冻结、未被管理员锁定、没有逾期未还记录（否则拒绝一切新借阅）；
//   3) 未超过借阅上限（学生5本/教师10本）；
//   4) 未重复借阅同一资源；
//   5) 非电子资源库存必须>0，否则提示先预约；
//   6) 预约优先：该资源有预约队列时，只有队首用户可借，借成功后移除队首；
//   7) 全部通过后：库存-1、生成借阅记录(应还=当前时间+借期)、借阅数+1，
//      并保存资源/记录/用户/预约四类数据。
void Library::borrow(const std::string& uid, int rid) {
    autoExpireElec();
    User* u = findUser(uid);
    Resource* r = findRes(rid);
    if (!u || !r) throw std::runtime_error("用户或资源不存在");
    if (!r->isOnShelf()) throw std::runtime_error("该资源已下架，暂停借阅");
    bool overdue = hasOverdueRecord(uid);
    if (u->isFrozen() || overdue)
        throw std::runtime_error("账号已冻结：存在逾期图书或未缴罚金，请处理后再操作");
    // 管理员锁定的账号禁止借书（登录与还书不受影响）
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

// returnBook 完成的工作：还书核心流程：
//   1) 定位用户、资源及"未归还"借阅记录（不存在则报错）；
//   2) 计算逾期天数与罚金：逾期天数x资源费率x身份系数(教师0.5)，单本封顶20元；
//   3) 标记记录已归还，库存+1，用户借阅数-1；
//   4) 若有罚金：累加到用户欠费、冻结账号；
//   5) 若有预约者，提示队首可优先借阅（预约仍保留在队列中）；
//   6) 保存资源/记录/用户数据。
//   注：管理员锁定只禁止借书，还书始终允许，不受锁定影响。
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

// renew 完成的工作：续借——把应还时间向后顺延一个借期：
//   1) 必须有未归还记录；
//   2) 账号未冻结、未被管理员锁定、无逾期（否则不可续借）；
//   3) 电子资源无需续借（自动到期）；
//   4) 续借次数最多2次；
//   5) 该资源已有人预约时不可续借（须还书排队）。
void Library::renew(const std::string& uid, int rid) {
    autoExpireElec();
    User* u = findUser(uid);
    Resource* r = findRes(rid);
    BorrowRecord* br = findActive(uid, rid);
    if (!u || !r || !br) throw std::runtime_error("未找到未归还记录");
    bool overdue = hasOverdueRecord(uid);
    if (u->isFrozen() || overdue)
        throw std::runtime_error("账号已冻结：存在逾期图书或未缴罚金，请处理后再操作");
    // 管理员锁定的账号禁止续借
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

// reserve 完成的工作：预约——在无库存时登记排队：
//   1) 用户/资源存在且资源已上架，账号未冻结、未被管理员锁定且无逾期；
//   2) 电子资源不限量，无需预约；
//   3) 已借该资源者无需预约；
//   4) 还有库存且无人预约时直接提示"请直接借"；
//   5) 同一用户不可重复预约同一资源；
//   6) 通过后加入预约队列（教师身份在队首判定时优先），并保存。
void Library::reserve(const std::string& uid, int rid) {
    autoExpireElec();
    User* u = findUser(uid);
    Resource* r = findRes(rid);
    if (!u || !r) throw std::runtime_error("用户或资源不存在");
    if (!r->isOnShelf()) throw std::runtime_error("该资源已下架，暂停预约");
    bool overdue = hasOverdueRecord(uid);
    if (u->isFrozen() || overdue)
        throw std::runtime_error("账号已冻结：存在逾期图书或未缴罚金，请处理后再操作");
    // 管理员锁定的账号禁止预约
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

// hasReserve 完成的工作：查询某资源是否有人预约。
bool Library::hasReserve(int rid) const {
    return reservations.hasResource(rid);
}

// 与归还结算保持同一公式：逾期天数 x 资源费率 x 身份系数，单本上限20元
// getUserFine 完成的工作：实时计算用户所有"在借"图书当前的逾期罚金
//   （尚未归还的逾期图书按当前时间估算，与还书时结算公式一致）。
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

// payFine 完成的工作：缴纳罚金——显示欠费金额，用户确认(输入1)后
//   清零欠费并自动解冻账号，同时保存用户数据。
//   注意：这里只解除"欠费冻结"，不会解除管理员的借书权限锁定。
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
// adminSetPassword 完成的工作：管理员在后台修改任意学生/教师的登录密码：
//   按编号找到用户后替换密码并立即存盘；用户不存在则抛异常，
//   由后台菜单统一捕获提示。修改后下次登录须使用新密码。
bool Library::adminSetPassword(const std::string& uid, const std::string& newPwd) {
    User* u = findUser(uid);
    if (!u) throw std::runtime_error("用户不存在");
    u->setPassword(newPwd);
    saveUsers();
    return true;
}

// adminSetLocked 完成的工作：管理员锁定/解锁某用户的借书权限：
//   锁定后该用户不能借书/续借/预约（登录与还书不受影响）；
//   该状态与罚金冻结相互独立（缴清罚金不会解除管理员锁定，
//   必须由管理员再次解锁）；修改后立即存盘；用户不存在则抛异常。
bool Library::adminSetLocked(const std::string& uid, bool locked) {
    User* u = findUser(uid);
    if (!u) throw std::runtime_error("用户不存在");
    u->setLocked(locked);
    saveUsers();
    return true;
}

// showResourceStats 完成的工作：管理员后台的借阅统计表——
//   逐个资源列出历史总借阅次数（热度）与当前上下架状态，
//   管理员据此决定上架还是下架哪一种资源。
void Library::showResourceStats() const {
    std::cout << "===== 资源借阅统计（历史总借阅次数）=====" << std::endl;
    if (resources.empty()) { std::cout << "  (暂无资源)" << std::endl; return; }
    for (auto r : resources)
        std::cout << "  #" << r->getId() << " 《" << r->getName() << "》"
        << " 借阅:" << borrowCountOf(r->getId()) << "次"
        << " 状态:" << (r->isOnShelf() ? "已上架" : "已下架") << std::endl;
}

// setShelf 完成的工作：管理员上架/下架某资源并立即存盘。
//   下架后：用户资源列表与搜索结果中都不再出现该资源，也不能借阅/预约；
//   已经借出的副本仍可正常归还（归还逻辑不检查上下架状态）。
//   资源不存在时抛异常，由后台菜单统一捕获提示。
bool Library::setShelf(int rid, bool onShelf) {
    Resource* r = findRes(rid);
    if (!r) throw std::runtime_error("资源不存在");
    r->setOnShelf(onShelf);
    saveResources();
    return true;
}

// ========== 持久化（用户）==========
// saveUsers 完成的工作：把全部用户保存到 users.txt。
//   每行一个用户，字符串字段用 std::quoted 加引号，
//   防止姓名/院系中含空格导致读取时错位；
//   数字字段依次为：已借数、借阅上限、是否冻结、未缴罚金、是否教师、
//   是否被管理员锁定借书权限。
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

// loadUsers 完成的工作：从 users.txt 恢复用户数据：
//   逐行按带引号格式解析，按"是否教师"字段创建对应派生类对象，
//   并恢复借阅数、冻结状态、欠费与管理员锁定状态；
//   借阅上限 mb 忽略(以身份类型为准，防止存档被篡改)；重复编号跳过。
//   兼容：旧存档没有最后的"锁定"字段，读取失败时按 0(未锁定)处理。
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
// saveResources 完成的工作：把全部资源保存到 resources.txt。
//   每行：类型号(0图书/1杂志/2电子) ID 名称(加引号) 总量 可借量 借期，
//   再按类型追加附加字段：图书=作者+ISBN、杂志=期号、电子=格式，
//   行尾最后一项是上下架标记(1上架/0下架)。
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

// loadResources 完成的工作：从 resources.txt 恢复资源数据。
//   优先按"带引号"的新格式解析；解析失败则按旧版"无引号"格式兼容处理
//   （名称可能含空格，取开头两个数与末尾三个数为 type/id/total/avail/days，
//     中间其余部分拼成名称）。恢复时同步可借量、借期与上下架状态；
//   旧存档行尾没有上下架字段，读取失败时保持默认上架。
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
// saveRecords 完成的工作：把借阅记录与系统时间保存到 records.txt：
//   首行 "#time 时间戳" 记录系统模拟时间（下次启动恢复）；
//   之后每行一条记录：用户编号 资源ID 资源类型 是否已还 罚金
//   续借次数 借出时间 应还时间 归还时间（均为时间戳秒数）。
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

// loadRecords 完成的工作：从 records.txt 恢复借阅记录与系统时间：
//   1) 读 "#time" 行恢复系统模拟时间；
//   2) 按新格式(9字段含时间)逐行恢复，跳过用户/资源已不存在的孤儿记录；
//   3) 兼容旧版6字段格式：以当前时间+借期补全借出/应还时间；
//   4) 最后根据未还记录反推每个资源的库存和每个用户的借阅数，
//      修复旧存档中可能的不一致。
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
// saveReservations 完成的工作：把预约队列保存到 reservations.txt，
//   每行一条预约：用户编号 资源ID 是否教师。
void Library::saveReservations() const {
    std::ofstream ofs("reservations.txt");
    if (!ofs) return;
    for (const auto& x : reservations.getItems())
        ofs << x.userId << " " << x.resourceId << " " << (x.teacher ? 1 : 0) << "\n";
}

// loadReservations 完成的工作：从 reservations.txt 恢复预约队列，
//   只恢复用户/资源都存在且非电子资源的有效预约。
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

// showMyBorrow 完成的工作：显示当前用户所有未归还的借阅记录，
//   包括资源名、应还时间，逾期时额外标注"已逾期N天"。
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
