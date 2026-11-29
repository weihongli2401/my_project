#include "ledger/infrastructure/sqlite_database.h"

#include <filesystem>
#include <string>

#ifdef _WIN32
#include <windows.h>
#endif

namespace ledger::infrastructure {

namespace {

const char* kSchema = R"SQL(
CREATE TABLE IF NOT EXISTS schema_meta (
    key TEXT PRIMARY KEY,
    value TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS users (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    username TEXT NOT NULL UNIQUE COLLATE NOCASE,
    password_hash TEXT NOT NULL,
    password_salt TEXT NOT NULL,
    full_name TEXT NOT NULL,
    role TEXT NOT NULL CHECK (role IN ('employee', 'boss', 'finance')),
    account_level INTEGER NOT NULL CHECK (account_level BETWEEN 1 AND 3),
    active INTEGER NOT NULL DEFAULT 1 CHECK (active IN (0, 1)),
    created_at TEXT NOT NULL,
    created_by INTEGER REFERENCES users(id)
);

CREATE TABLE IF NOT EXISTS projects (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    code TEXT NOT NULL UNIQUE COLLATE NOCASE,
    name TEXT NOT NULL,
    level INTEGER NOT NULL CHECK (level BETWEEN 1 AND 3),
    active INTEGER NOT NULL DEFAULT 1 CHECK (active IN (0, 1)),
    created_at TEXT NOT NULL,
    created_by INTEGER REFERENCES users(id)
);

CREATE TABLE IF NOT EXISTS budgets (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    applicant_id INTEGER NOT NULL REFERENCES users(id),
    project_id INTEGER NOT NULL REFERENCES projects(id),
    amount_cents INTEGER NOT NULL CHECK (amount_cents > 0),
    executed_cents INTEGER NOT NULL DEFAULT 0 CHECK (executed_cents >= 0),
    purpose TEXT NOT NULL,
    status TEXT NOT NULL CHECK (
        status IN ('pending', 'approved', 'rejected', 'partial', 'executed')
    ),
    submitted_at TEXT NOT NULL,
    created_at TEXT NOT NULL,
    updated_at TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS records (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    owner_id INTEGER NOT NULL REFERENCES users(id),
    category TEXT NOT NULL,
    amount_cents INTEGER NOT NULL,
    occurred_at TEXT NOT NULL,
    description TEXT NOT NULL DEFAULT '',
    budget_id INTEGER REFERENCES budgets(id),
    created_at TEXT NOT NULL,
    updated_at TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS approvals (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    budget_id INTEGER NOT NULL UNIQUE REFERENCES budgets(id),
    approver_id INTEGER NOT NULL REFERENCES users(id),
    decision TEXT NOT NULL CHECK (decision IN ('approved', 'rejected')),
    reason TEXT NOT NULL DEFAULT '',
    decided_at TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS anomaly_reports (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    reporter_id INTEGER NOT NULL REFERENCES users(id),
    record_ids TEXT NOT NULL,
    description TEXT NOT NULL,
    created_at TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS operation_logs (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    actor_id INTEGER REFERENCES users(id),
    actor_name TEXT NOT NULL,
    actor_role TEXT NOT NULL,
    action TEXT NOT NULL,
    object_type TEXT NOT NULL,
    object_id TEXT NOT NULL DEFAULT '',
    result TEXT NOT NULL,
    detail TEXT NOT NULL DEFAULT '',
    before_json TEXT NOT NULL DEFAULT '',
    after_json TEXT NOT NULL DEFAULT '',
    created_at TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS idempotency_keys (
    key TEXT PRIMARY KEY,
    actor_id INTEGER REFERENCES users(id),
    action TEXT NOT NULL,
    created_at TEXT NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_records_owner_time
    ON records(owner_id, occurred_at);
CREATE INDEX IF NOT EXISTS idx_records_budget
    ON records(budget_id);
CREATE INDEX IF NOT EXISTS idx_budgets_applicant_status
    ON budgets(applicant_id, status);
CREATE INDEX IF NOT EXISTS idx_budgets_project
    ON budgets(project_id);
CREATE INDEX IF NOT EXISTS idx_logs_time
    ON operation_logs(created_at);
CREATE INDEX IF NOT EXISTS idx_logs_actor
    ON operation_logs(actor_id);
CREATE INDEX IF NOT EXISTS idx_reports_reporter
    ON anomaly_reports(reporter_id);

INSERT OR IGNORE INTO schema_meta (key, value) VALUES ('schema_version', '1');
)SQL";

std::string sqliteError(sqlite3* database) {
    return database == nullptr ? "unknown sqlite error" : sqlite3_errmsg(database);
}

#ifdef _WIN32
std::wstring utf8ToWide(const std::string& value) {
    if (value.empty()) {
        return {};
    }
    const int length = MultiByteToWideChar(
        CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0);
    if (length <= 0) {
        return {};
    }
    std::wstring wide(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()),
                        wide.data(), length);
    return wide;
}
#endif

}  // namespace

SqliteDatabase::SqliteDatabase(sqlite3* database) : database_(database) {}

SqliteDatabase::~SqliteDatabase() {
    if (database_ != nullptr) {
        sqlite3_close(database_);
    }
}

core::Result<std::shared_ptr<SqliteDatabase>> SqliteDatabase::open(
    const std::string& path) {
    try {
#ifdef _WIN32
        const std::filesystem::path filePath(utf8ToWide(path));
#else
        const std::filesystem::path filePath(path);
#endif
        if (filePath.has_parent_path()) {
            std::error_code error;
            std::filesystem::create_directories(filePath.parent_path(), error);
        }
    } catch (const std::filesystem::filesystem_error& error) {
        return core::fail<std::shared_ptr<SqliteDatabase>>(
            core::ErrorCode::Database,
            std::string("创建数据目录失败：") + error.what());
    }

    sqlite3* raw = nullptr;
#ifdef _WIN32
    // SQLite 的 open_v2 对 UTF-8 绝对路径的支持依赖构建选项；
    // 使用 open16 直接传 UTF-16 路径，保证中文路径可用。
    const std::wstring widePath = utf8ToWide(path);
    const int result = sqlite3_open16(widePath.c_str(), &raw);
#else
    const int result = sqlite3_open_v2(
        path.c_str(), &raw,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX,
        nullptr);
#endif
    if (result != SQLITE_OK) {
        const std::string message = sqliteError(raw);
        if (raw != nullptr) {
            sqlite3_close(raw);
        }
        return core::fail<std::shared_ptr<SqliteDatabase>>(
            core::ErrorCode::Database, "数据库打开失败：" + message);
    }

    auto database = std::shared_ptr<SqliteDatabase>(new SqliteDatabase(raw));
    sqlite3_busy_timeout(raw, 5000);
    auto foreignKeys = database->execute("PRAGMA foreign_keys = ON");
    if (!foreignKeys) {
        return core::Result<std::shared_ptr<SqliteDatabase>>::failure(
            foreignKeys.error());
    }
    auto schema = database->initializeSchema();
    if (!schema) {
        return core::Result<std::shared_ptr<SqliteDatabase>>::failure(
            schema.error());
    }
    return core::Result<std::shared_ptr<SqliteDatabase>>::success(database);
}

core::Status SqliteDatabase::execute(const std::string& sql) {
    char* error = nullptr;
    const int result = sqlite3_exec(database_, sql.c_str(), nullptr, nullptr, &error);
    if (result != SQLITE_OK) {
        const std::string message = error == nullptr ? sqliteError(database_) : error;
        if (error != nullptr) {
            sqlite3_free(error);
        }
        return core::fail(core::ErrorCode::Database, "SQL 执行失败：" + message);
    }
    return core::ok();
}

long long SqliteDatabase::lastInsertId() const {
    return sqlite3_last_insert_rowid(database_);
}

core::Status SqliteDatabase::initializeSchema() {
    return execute(kSchema);
}

}  // namespace ledger::infrastructure
