#pragma once
#include <string>
#include "fine_config.h"

enum class ResourceType { BOOK, MAGAZINE, ELECTRONIC };

class Resource {
protected:
    int id;
    std::string name;
    int total;
    int available;
    int loanDays;
    ResourceType type;
    bool onShelf;          // 是否上架：管理员下架后用户不可见、不可借

public:
    Resource(int i, std::string n, int t, int days, ResourceType ty)
        : id(i), name(n), total(t), available(t), loanDays(days), type(ty), onShelf(true) {
    }

    virtual ~Resource() {}

    int getId() const { return id; }
    std::string getName() const { return name; }
    int getTotal() const { return total; }
    int getAvailable() const { return available; }
    int getLoanDays() const { return loanDays; }
    ResourceType getType() const { return type; }
    bool isOnShelf() const { return onShelf; }

    void setAvailable(int a) { available = (a < 0 ? 0 : (a > total ? total : a)); }
    void setLoanDays(int d) { if (d > 0) loanDays = d; }
    void setOnShelf(bool s) { onShelf = s; }

    virtual void decAvailable() { if (available > 0) --available; }
    virtual void incAvailable() { if (available < total) ++available; }

    virtual double fineRate() const = 0;
    virtual bool isElectronic() const { return false; }
    virtual void show() const = 0;
};

class Book : public Resource {
    std::string author;
    std::string isbn;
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

class Magazine : public Resource {
    std::string issue;
public:
    Magazine(int i, std::string n, std::string is, int t)
        : Resource(i, n, t, 14, ResourceType::MAGAZINE), issue(is) {
    }
    std::string getIssue() const { return issue; }
    void setIssue(const std::string& i) { issue = i; }
    double fineRate() const override { return FineConfig::MAG_FINE; }
    void show() const override;
};

class Electronic : public Resource {
    std::string format;
public:
    Electronic(int i, std::string n, std::string f)
        : Resource(i, n, 999999, 7, ResourceType::ELECTRONIC), format(f) {
    }
    std::string getFormat() const { return format; }
    void setFormat(const std::string& f) { format = f; }
    double fineRate() const override { return FineConfig::ELEC_FINE; }
    bool isElectronic() const override { return true; }
    void decAvailable() override {}
    void incAvailable() override {}
    void show() const override;
};
