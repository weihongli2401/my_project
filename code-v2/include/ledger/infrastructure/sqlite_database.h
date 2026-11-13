#pragma once

#include <memory>
#include <string>

#include <sqlite3.h>

#include "ledger/core/result.h"

namespace ledger::infrastructure {

// SQLite 连接。框架阶段只负责打开、建表和执行 SQL；
// 具体 Repository 的查询将在后续垂直切片中实现。
class SqliteDatabase {
public:
    static core::Result<std::shared_ptr<SqliteDatabase>> open(
        const std::string& path);

    ~SqliteDatabase();

    SqliteDatabase(const SqliteDatabase&) = delete;
    SqliteDatabase& operator=(const SqliteDatabase&) = delete;

    sqlite3* raw() const { return database_; }
    core::Status execute(const std::string& sql);
    long long lastInsertId() const;

private:
    explicit SqliteDatabase(sqlite3* database);

    core::Status initializeSchema();

    sqlite3* database_ = nullptr;
};

}  // namespace ledger::infrastructure
