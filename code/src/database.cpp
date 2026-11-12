#include "database.h"

#include <filesystem>
#include <utility>

namespace ledger {

namespace {

const char* kSchema = R"SQL(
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
    decided_at TEXT,
    decided_by INTEGER REFERENCES users(id),
    rejection_reason TEXT,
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
)SQL";

void throwSqlite(sqlite3* database, const std::string& context) {
    const char* message = database != nullptr ? sqlite3_errmsg(database) : "unknown error";
    throw AppError(context + "：" + message);
}

}  // namespace

Statement::Statement(sqlite3* database, const std::string& sql) {
    const int result = sqlite3_prepare_v2(database, sql.c_str(), -1, &statement_, nullptr);
    if (result != SQLITE_OK) {
        throwSqlite(database, "SQL 准备失败");
    }
}

Statement::~Statement() {
    if (statement_ != nullptr) {
        sqlite3_finalize(statement_);
    }
}

Statement::Statement(Statement&& other) noexcept : statement_(other.statement_) {
    other.statement_ = nullptr;
}

Statement& Statement::operator=(Statement&& other) noexcept {
    if (this != &other) {
        if (statement_ != nullptr) {
            sqlite3_finalize(statement_);
        }
        statement_ = other.statement_;
        other.statement_ = nullptr;
    }
    return *this;
}

void Statement::bind(int index, const std::string& value) {
    const int result =
        sqlite3_bind_text(statement_, index, value.c_str(), -1, SQLITE_TRANSIENT);
    if (result != SQLITE_OK) {
        throw AppError("SQL 参数绑定失败。");
    }
}

void Statement::bind(int index, long long value) {
    if (sqlite3_bind_int64(statement_, index, value) != SQLITE_OK) {
        throw AppError("SQL 参数绑定失败。");
    }
}

void Statement::bind(int index, int value) {
    if (sqlite3_bind_int(statement_, index, value) != SQLITE_OK) {
        throw AppError("SQL 参数绑定失败。");
    }
}

void Statement::bindNull(int index) {
    if (sqlite3_bind_null(statement_, index) != SQLITE_OK) {
        throw AppError("SQL 参数绑定失败。");
    }
}

bool Statement::step() {
    const int result = sqlite3_step(statement_);
    if (result == SQLITE_ROW) {
        return true;
    }
    if (result == SQLITE_DONE) {
        return false;
    }
    throw AppError(std::string("SQL 执行失败：") + sqlite3_errmsg(sqlite3_db_handle(statement_)));
}

long long Statement::getInt64(int column) const {
    return sqlite3_column_int64(statement_, column);
}

int Statement::getInt(int column) const {
    return sqlite3_column_int(statement_, column);
}

std::string Statement::getText(int column) const {
    const unsigned char* text = sqlite3_column_text(statement_, column);
    return text == nullptr ? std::string() : std::string(reinterpret_cast<const char*>(text));
}

bool Statement::isNull(int column) const {
    return sqlite3_column_type(statement_, column) == SQLITE_NULL;
}

Database::Database(const std::string& path) {
    const std::filesystem::path databasePath(path);
    if (databasePath.has_parent_path()) {
        std::error_code error;
        std::filesystem::create_directories(databasePath.parent_path(), error);
    }
    const int result = sqlite3_open_v2(
        path.c_str(),
        &database_,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX,
        nullptr);
    if (result != SQLITE_OK) {
        throwSqlite(database_, "数据库打开失败");
    }
    sqlite3_busy_timeout(database_, 5000);
    execute("PRAGMA foreign_keys = ON");
    execute("PRAGMA journal_mode = WAL");
}

Database::~Database() {
    if (database_ != nullptr) {
        sqlite3_close(database_);
    }
}

void Database::initialize() {
    char* error = nullptr;
    const int result = sqlite3_exec(database_, kSchema, nullptr, nullptr, &error);
    if (result != SQLITE_OK) {
        const std::string message = error != nullptr ? error : "unknown error";
        sqlite3_free(error);
        throw AppError("数据库初始化失败：" + message);
    }
}

void Database::execute(const std::string& sql) {
    char* error = nullptr;
    const int result = sqlite3_exec(database_, sql.c_str(), nullptr, nullptr, &error);
    if (result != SQLITE_OK) {
        const std::string message = error != nullptr ? error : "unknown error";
        sqlite3_free(error);
        throw AppError("SQL 执行失败：" + message);
    }
}

Statement Database::prepare(const std::string& sql) {
    return Statement(database_, sql);
}

long long Database::lastInsertId() const {
    return sqlite3_last_insert_rowid(database_);
}

Transaction::Transaction(Database& database) : database_(database) {
    database_.execute("BEGIN IMMEDIATE");
    active_ = true;
}

Transaction::~Transaction() {
    if (active_) {
        try {
            database_.execute("ROLLBACK");
        } catch (...) {
        }
    }
}

void Transaction::commit() {
    if (active_) {
        database_.execute("COMMIT");
        active_ = false;
    }
}

void Transaction::rollback() {
    if (active_) {
        database_.execute("ROLLBACK");
        active_ = false;
    }
}

}  // namespace ledger
