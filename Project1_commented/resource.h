// =====================================================================
// 文件：resource.h —— 资源类的声明
// 本文件完成的工作：定义馆藏资源体系（面向对象多态设计）：
//   1) ResourceType 枚举：BOOK 图书 / MAGAZINE 杂志 / ELECTRONIC 电子；
//   2) Resource 抽象基类：存放公共属性(ID/名称/总量/可借量/借期/类型/上下架)，
//      提供库存增减、属性读写等通用操作；
//      纯虚函数 fineRate/show 由派生类实现各自行为；
//   3) Book 派生类：图书——借期30天，附加作者、ISBN 字段；
//   4) Magazine 派生类：杂志——借期14天，附加期号字段；
//   5) Electronic 派生类：电子资源——数量视为无限(999999)、借期7天、
//      到期自动归还、不限量不罚款(费率为0)、库存增减无效。
//   系统里用基类指针统一管理三类资源（多态调用）。
// =====================================================================
#pragma once
#include <string>
#include "fine_config.h"

// 资源类型枚举
enum class ResourceType { BOOK, MAGAZINE, ELECTRONIC };

class Resource {
protected:
    // ---- 资源公共属性 ----
    int id;              // 资源唯一ID
    std::string name;    // 资源名称
    int total;           // 馆藏总量
    int available;       // 当前可借数量
    int loanDays;        // 借期（天）
    ResourceType type;   // 资源类型
    bool onShelf;        // 是否上架（管理员下架后用户不可见、不可借）

public:
    // 构造函数：可借量初始等于总量，新资源默认上架
    Resource(int i, std::string n, int t, int days, ResourceType ty)
        : id(i), name(n), total(t), available(t), loanDays(days), type(ty), onShelf(true) {
    }

    // 虚析构：保证通过基类指针删除派生类对象时行为正确
    virtual ~Resource() {}

    // ---- 只读访问接口 ----
    int getId() const { return id; }
    std::string getName() const { return name; }
    int getTotal() const { return total; }
    int getAvailable() const { return available; }
    int getLoanDays() const { return loanDays; }
    ResourceType getType() const { return type; }
    bool isOnShelf() const { return onShelf; }   // 是否已上架

    // ---- 状态修改接口 ----
    void setAvailable(int a) { available = (a < 0 ? 0 : (a > total ? total : a)); } // 可借量限制在[0,总量]
    void setLoanDays(int d) { if (d > 0) loanDays = d; }   // 借期只接受正数
    void setOnShelf(bool s) { onShelf = s; }               // 管理员上架/下架

    // 库存增减（借出/归还时调用）；电子资源重写为空操作
    virtual void decAvailable() { if (available > 0) --available; }
    virtual void incAvailable() { if (available < total) ++available; }

    // ---- 纯虚函数：派生类必须实现 ----
    virtual double fineRate() const = 0;         // 每日罚金费率(元/天)
    virtual bool isElectronic() const { return false; }  // 是否电子资源(默认否)
    virtual void show() const = 0;               // 显示资源信息
};

// Book 完成的工作：图书——借期30天，附加作者与 ISBN。
class Book : public Resource {
    std::string author;   // 作者
    std::string isbn;     // ISBN-13
public:
    Book(int i, std::string n, std::string a, std::string is, int t)
        : Resource(i, n, t, 30, ResourceType::BOOK), author(a), isbn(is) {
    }
    std::string getAuthor() const { return author; }
    std::string getIsbn() const { return isbn; }
    void setAuthor(const std::string& a) { author = a; }
    void setIsbn(const std::string& i) { isbn = i; }
    double fineRate() const override { return FineConfig::BOOK_FINE; }
    void show() const override;
};

// Magazine 完成的工作：杂志——借期14天，附加期号。
class Magazine : public Resource {
    std::string issue;    // 期号（如 2026-01）
public:
    Magazine(int i, std::string n, std::string is, int t)
        : Resource(i, n, t, 14, ResourceType::MAGAZINE), issue(is) {
    }
    std::string getIssue() const { return issue; }
    void setIssue(const std::string& i) { issue = i; }
    double fineRate() const override { return FineConfig::MAG_FINE; }
    void show() const override;
};

// Electronic 完成的工作：电子资源——数量视为无限(999999)、借期7天、
//   费率为0(不罚款)、库存增减无效，到期由系统自动归还。
class Electronic : public Resource {
    std::string format;   // 文件格式（PDF/MP4等）
public:
    Electronic(int i, std::string n, std::string f)
        : Resource(i, n, 999999, 7, ResourceType::ELECTRONIC), format(f) {
    }
    std::string getFormat() const { return format; }
    void setFormat(const std::string& f) { format = f; }
    double fineRate() const override { return FineConfig::ELEC_FINE; }
    bool isElectronic() const override { return true; }
    void decAvailable() override {}   // 电子资源不限量：借出不减库存
    void incAvailable() override {}   // 电子资源不限量：归还不加库存
    void show() const override;
};
