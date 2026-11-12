#pragma once

#include <sqlite3.h>

#include <string>

#include "common.h"

namespace ledger {

class Statement {
public:
    Statement(sqlite3* database, const std::string& sql);
    ~Statement();

    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;
    Statement(Statement&& other) noexcept;
    Statement& operator=(Statement&& other) noexcept;

    void bind(int index, const std::string& value);
    void bind(int index, long long value);
    void bind(int index, int value);
    void bindNull(int index);

    bool step();
    long long getInt64(int column) const;
    int getInt(int column) const;
    std::string getText(int column) const;
    bool isNull(int column) const;

private:
    sqlite3_stmt* statement_ = nullptr;
};

class Database {
public:
    explicit Database(const std::string& path);
    ~Database();

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    void initialize();
    void execute(const std::string& sql);
    Statement prepare(const std::string& sql);
    long long lastInsertId() const;
    sqlite3* raw() const { return database_; }

private:
    sqlite3* database_ = nullptr;
};

class Transaction {
public:
    explicit Transaction(Database& database);
    ~Transaction();

    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

    void commit();
    void rollback();

private:
    Database& database_;
    bool active_ = false;
};

}  // namespace ledger
