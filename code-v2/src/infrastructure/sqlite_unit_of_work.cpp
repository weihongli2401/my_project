#include "ledger/infrastructure/sqlite_unit_of_work.h"

#include <algorithm>
#include <cstdlib>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace ledger::infrastructure {

namespace {

class Stmt {
public:
    Stmt(sqlite3* database, const std::string& sql) : database_(database) {
        const int result = sqlite3_prepare_v2(
            database, sql.c_str(), -1, &statement_, nullptr);
        if (result != SQLITE_OK) {
            throw std::runtime_error(sqlite3_errmsg(database));
        }
    }

    ~Stmt() {
        if (statement_ != nullptr) {
            sqlite3_finalize(statement_);
        }
    }

    Stmt(const Stmt&) = delete;
    Stmt& operator=(const Stmt&) = delete;

    void bind(int index, const std::string& value) {
        if (sqlite3_bind_text(statement_, index, value.c_str(), -1,
                              SQLITE_TRANSIENT) != SQLITE_OK) {
            throw std::runtime_error(sqlite3_errmsg(database_));
        }
    }

    void bind(int index, long long value) {
        if (sqlite3_bind_int64(statement_, index, value) != SQLITE_OK) {
            throw std::runtime_error(sqlite3_errmsg(database_));
        }
    }

    void bind(int index, int value) {
        if (sqlite3_bind_int(statement_, index, value) != SQLITE_OK) {
            throw std::runtime_error(sqlite3_errmsg(database_));
        }
    }

    void bindNull(int index) {
        if (sqlite3_bind_null(statement_, index) != SQLITE_OK) {
            throw std::runtime_error(sqlite3_errmsg(database_));
        }
    }

    bool step() {
        const int result = sqlite3_step(statement_);
        if (result == SQLITE_ROW) {
            return true;
        }
        if (result == SQLITE_DONE) {
            return false;
        }
        throw std::runtime_error(sqlite3_errmsg(database_));
    }

    long long i64(int column) const { return sqlite3_column_int64(statement_, column); }
    int integer(int column) const { return sqlite3_column_int(statement_, column); }

    std::string text(int column) const {
        const unsigned char* value = sqlite3_column_text(statement_, column);
        return value == nullptr
                   ? std::string()
                   : std::string(reinterpret_cast<const char*>(value));
    }

    bool isNull(int column) const {
        return sqlite3_column_type(statement_, column) == SQLITE_NULL;
    }

private:
    sqlite3* database_ = nullptr;
    sqlite3_stmt* statement_ = nullptr;
};

core::Timestamp parseTimestamp(const std::string& text) {
    auto timestamp = core::Timestamp::parse(text, "数据库时间");
    if (!timestamp) {
        throw std::runtime_error(timestamp.error().message);
    }
    return timestamp.value();
}

domain::User mapUser(Stmt& statement) {
    domain::User user;
    user.id = statement.i64(0);
    user.username = statement.text(1);
    user.fullName = statement.text(2);
    user.role = domain::roleFromCode(statement.text(3));
    user.accountLevel = statement.integer(4);
    user.active = statement.integer(5) != 0;
    user.createdAt = parseTimestamp(statement.text(6));
    return user;
}

domain::Project mapProject(Stmt& statement) {
    domain::Project project;
    project.id = statement.i64(0);
    project.code = statement.text(1);
    project.name = statement.text(2);
    project.level = statement.integer(3);
    project.active = statement.integer(4) != 0;
    project.createdAt = parseTimestamp(statement.text(5));
    return project;
}

domain::Record mapRecord(Stmt& statement) {
    domain::Record record;
    record.id = statement.i64(0);
    record.ownerId = statement.i64(1);
    record.category = statement.text(2);
    record.amount = core::Money::fromCents(statement.i64(3));
    record.occurredAt = parseTimestamp(statement.text(4));
    record.description = statement.text(5);
    if (!statement.isNull(6)) {
        record.budgetId = statement.i64(6);
    }
    record.createdAt = parseTimestamp(statement.text(7));
    record.updatedAt = parseTimestamp(statement.text(8));
    return record;
}

domain::Budget mapBudget(Stmt& statement) {
    domain::Budget budget;
    budget.id = statement.i64(0);
    budget.applicantId = statement.i64(1);
    budget.projectId = statement.i64(2);
    budget.amount = core::Money::fromCents(statement.i64(3));
    budget.executed = core::Money::fromCents(statement.i64(4));
    budget.purpose = statement.text(5);
    budget.status = domain::budgetStatusFromCode(statement.text(6));
    budget.submittedAt = parseTimestamp(statement.text(7));
    budget.createdAt = parseTimestamp(statement.text(8));
    budget.updatedAt = parseTimestamp(statement.text(9));
    return budget;
}

domain::Approval mapApproval(Stmt& statement) {
    domain::Approval approval;
    approval.id = statement.i64(0);
    approval.budgetId = statement.i64(1);
    approval.approverId = statement.i64(2);
    approval.decision = domain::approvalDecisionFromCode(statement.text(3));
    approval.reason = statement.text(4);
    approval.decidedAt = parseTimestamp(statement.text(5));
    return approval;
}

std::vector<domain::RecordId> parseRecordIds(const std::string& text) {
    std::vector<domain::RecordId> ids;
    std::string current;
    for (char ch : text) {
        if (ch == ',') {
            if (!current.empty()) {
                ids.push_back(std::stoll(current));
                current.clear();
            }
        } else {
            current.push_back(ch);
        }
    }
    if (!current.empty()) {
        ids.push_back(std::stoll(current));
    }
    return ids;
}

domain::AnomalyReport mapReport(Stmt& statement) {
    domain::AnomalyReport report;
    report.id = statement.i64(0);
    report.reporterId = statement.i64(1);
    report.recordIds = parseRecordIds(statement.text(2));
    report.description = statement.text(3);
    report.createdAt = parseTimestamp(statement.text(4));
    return report;
}

domain::OperationLog mapLog(Stmt& statement) {
    domain::OperationLog log;
    log.id = statement.i64(0);
    if (!statement.isNull(1)) {
        log.actorId = statement.i64(1);
    }
    log.actorName = statement.text(2);
    log.actorRole = statement.text(3);
    log.action = statement.text(4);
    log.objectType = statement.text(5);
    log.objectId = statement.text(6);
    log.result = statement.text(7);
    log.detail = statement.text(8);
    log.beforeJson = statement.text(9);
    log.afterJson = statement.text(10);
    log.createdAt = parseTimestamp(statement.text(11));
    return log;
}

std::string joinIds(const std::vector<domain::RecordId>& ids) {
    std::string result;
    for (std::size_t i = 0; i < ids.size(); ++i) {
        if (i > 0) {
            result.push_back(',');
        }
        result += std::to_string(ids[i]);
    }
    return result;
}

template <typename T>
core::Result<T> databaseFailure(const std::string& context,
                                const std::exception& error) {
    return core::fail<T>(core::ErrorCode::Database,
                         context + "：" + error.what());
}

core::Status databaseStatusFailure(const std::string& context,
                                   const std::exception& error) {
    return core::fail(core::ErrorCode::Database,
                      context + "：" + error.what());
}

bool isUniqueViolation(const std::string& message) {
    return message.find("UNIQUE") != std::string::npos;
}

core::Status exec(sqlite3* database, const char* sql, const std::string& operation) {
    char* error = nullptr;
    const int result = sqlite3_exec(database, sql, nullptr, nullptr, &error);
    if (result != SQLITE_OK) {
        const std::string message =
            error == nullptr ? sqlite3_errmsg(database) : error;
        if (error != nullptr) {
            sqlite3_free(error);
        }
        return core::fail(core::ErrorCode::Database,
                          operation + "失败：" + message);
    }
    return core::ok();
}

}  // namespace

SqliteUserRepository::SqliteUserRepository(sqlite3* database) : database_(database) {}

core::Result<std::optional<domain::UserCredential>>
SqliteUserRepository::findCredentialByUsername(std::string_view username) {
    try {
        Stmt statement(
            database_,
            "SELECT id, username, full_name, role, account_level, active, created_at, "
            "password_hash, password_salt FROM users WHERE username = ? COLLATE NOCASE");
        statement.bind(1, std::string(username));
        if (!statement.step()) {
            return core::Result<std::optional<domain::UserCredential>>::success(
                std::nullopt);
        }
        domain::UserCredential credential;
        credential.user = mapUser(statement);
        credential.password.hash = statement.text(7);
        credential.password.salt = statement.text(8);
        return core::Result<std::optional<domain::UserCredential>>::success(
            std::move(credential));
    } catch (const std::exception& error) {
        return databaseFailure<std::optional<domain::UserCredential>>(
            "查询登录凭证", error);
    }
}

core::Result<std::optional<domain::User>> SqliteUserRepository::findById(
    domain::UserId id) {
    try {
        Stmt statement(
            database_,
            "SELECT id, username, full_name, role, account_level, active, created_at "
            "FROM users WHERE id = ?");
        statement.bind(1, id);
        if (!statement.step()) {
            return core::Result<std::optional<domain::User>>::success(std::nullopt);
        }
        return core::Result<std::optional<domain::User>>::success(
            mapUser(statement));
    } catch (const std::exception& error) {
        return databaseFailure<std::optional<domain::User>>("查询账户", error);
    }
}

core::Result<std::vector<domain::User>> SqliteUserRepository::list() {
    try {
        Stmt statement(
            database_,
            "SELECT id, username, full_name, role, account_level, active, created_at "
            "FROM users ORDER BY role, account_level DESC, id");
        std::vector<domain::User> users;
        while (statement.step()) {
            users.push_back(mapUser(statement));
        }
        return core::Result<std::vector<domain::User>>::success(std::move(users));
    } catch (const std::exception& error) {
        return databaseFailure<std::vector<domain::User>>("查询账户列表", error);
    }
}

core::Result<domain::User> SqliteUserRepository::create(
    const domain::User& user,
    const domain::PasswordHash& password) {
    try {
        Stmt statement(
            database_,
            "INSERT INTO users (username, password_hash, password_salt, full_name, "
            "role, account_level, active, created_at, created_by) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?, NULL)");
        statement.bind(1, user.username);
        statement.bind(2, password.hash);
        statement.bind(3, password.salt);
        statement.bind(4, user.fullName);
        statement.bind(5, domain::roleToCode(user.role));
        statement.bind(6, user.accountLevel);
        statement.bind(7, user.active ? 1 : 0);
        statement.bind(8, user.createdAt.toString());
        statement.step();
        domain::User created = user;
        created.id = sqlite3_last_insert_rowid(database_);
        return core::Result<domain::User>::success(std::move(created));
    } catch (const std::exception& error) {
        if (isUniqueViolation(error.what())) {
            return core::fail<domain::User>(core::ErrorCode::Conflict,
                                            "该用户名已经存在。");
        }
        return databaseFailure<domain::User>("创建账户", error);
    }
}

core::Status SqliteUserRepository::update(const domain::User& user) {
    try {
        Stmt statement(
            database_,
            "UPDATE users SET full_name = ?, role = ?, account_level = ?, active = ? "
            "WHERE id = ?");
        statement.bind(1, user.fullName);
        statement.bind(2, domain::roleToCode(user.role));
        statement.bind(3, user.accountLevel);
        statement.bind(4, user.active ? 1 : 0);
        statement.bind(5, user.id);
        statement.step();
        return core::ok();
    } catch (const std::exception& error) {
        return databaseStatusFailure("更新账户", error);
    }
}

core::Status SqliteUserRepository::updatePassword(
    domain::UserId id,
    const domain::PasswordHash& password) {
    try {
        Stmt statement(
            database_,
            "UPDATE users SET password_hash = ?, password_salt = ? WHERE id = ?");
        statement.bind(1, password.hash);
        statement.bind(2, password.salt);
        statement.bind(3, id);
        statement.step();
        return core::ok();
    } catch (const std::exception& error) {
        return databaseStatusFailure("更新密码", error);
    }
}

SqliteProjectRepository::SqliteProjectRepository(sqlite3* database)
    : database_(database) {}

core::Result<std::optional<domain::Project>> SqliteProjectRepository::findById(
    domain::ProjectId id) {
    try {
        Stmt statement(
            database_,
            "SELECT id, code, name, level, active, created_at FROM projects WHERE id = ?");
        statement.bind(1, id);
        if (!statement.step()) {
            return core::Result<std::optional<domain::Project>>::success(std::nullopt);
        }
        return core::Result<std::optional<domain::Project>>::success(
            mapProject(statement));
    } catch (const std::exception& error) {
        return databaseFailure<std::optional<domain::Project>>("查询项目", error);
    }
}

core::Result<std::vector<domain::Project>> SqliteProjectRepository::list(
    bool includeInactive) {
    try {
        const std::string sql =
            "SELECT id, code, name, level, active, created_at FROM projects" +
            std::string(includeInactive ? "" : " WHERE active = 1") +
            " ORDER BY level DESC, code";
        Stmt statement(database_, sql);
        std::vector<domain::Project> projects;
        while (statement.step()) {
            projects.push_back(mapProject(statement));
        }
        return core::Result<std::vector<domain::Project>>::success(
            std::move(projects));
    } catch (const std::exception& error) {
        return databaseFailure<std::vector<domain::Project>>("查询项目列表", error);
    }
}

core::Result<domain::Project> SqliteProjectRepository::create(
    const domain::Project& project) {
    try {
        Stmt statement(
            database_,
            "INSERT INTO projects (code, name, level, active, created_at, created_by) "
            "VALUES (?, ?, ?, ?, ?, NULL)");
        statement.bind(1, project.code);
        statement.bind(2, project.name);
        statement.bind(3, project.level);
        statement.bind(4, project.active ? 1 : 0);
        statement.bind(5, project.createdAt.toString());
        statement.step();
        domain::Project created = project;
        created.id = sqlite3_last_insert_rowid(database_);
        return core::Result<domain::Project>::success(std::move(created));
    } catch (const std::exception& error) {
        if (isUniqueViolation(error.what())) {
            return core::fail<domain::Project>(core::ErrorCode::Conflict,
                                               "该项目编号已经存在。");
        }
        return databaseFailure<domain::Project>("创建项目", error);
    }
}

core::Status SqliteProjectRepository::update(const domain::Project& project) {
    try {
        Stmt statement(
            database_,
            "UPDATE projects SET name = ?, level = ?, active = ? WHERE id = ?");
        statement.bind(1, project.name);
        statement.bind(2, project.level);
        statement.bind(3, project.active ? 1 : 0);
        statement.bind(4, project.id);
        statement.step();
        return core::ok();
    } catch (const std::exception& error) {
        return databaseStatusFailure("更新项目", error);
    }
}

SqliteRecordRepository::SqliteRecordRepository(sqlite3* database)
    : database_(database) {}

core::Result<std::optional<domain::Record>> SqliteRecordRepository::findById(
    domain::RecordId id) {
    try {
        Stmt statement(
            database_,
            "SELECT id, owner_id, category, amount_cents, occurred_at, description, "
            "budget_id, created_at, updated_at FROM records WHERE id = ?");
        statement.bind(1, id);
        if (!statement.step()) {
            return core::Result<std::optional<domain::Record>>::success(std::nullopt);
        }
        return core::Result<std::optional<domain::Record>>::success(
            mapRecord(statement));
    } catch (const std::exception& error) {
        return databaseFailure<std::optional<domain::Record>>("查询记录", error);
    }
}

core::Result<std::vector<domain::Record>> SqliteRecordRepository::list(
    const domain::RecordFilter& filter) {
    try {
        std::string sql =
            "SELECT r.id, r.owner_id, r.category, r.amount_cents, r.occurred_at, "
            "r.description, r.budget_id, r.created_at, r.updated_at "
            "FROM records r LEFT JOIN budgets b ON b.id = r.budget_id";
        std::vector<std::string> conditions;
        if (filter.employeeId.has_value()) {
            conditions.push_back("r.owner_id = ?");
        }
        if (!filter.category.empty()) {
            conditions.push_back("r.category = ?");
        }
        if (filter.direction.has_value()) {
            conditions.push_back(*filter.direction == domain::RecordDirection::Income
                                     ? "r.amount_cents > 0"
                                     : "r.amount_cents < 0");
        }
        if (filter.minAmount.has_value()) {
            conditions.push_back("ABS(r.amount_cents) >= ?");
        }
        if (filter.maxAmount.has_value()) {
            conditions.push_back("ABS(r.amount_cents) <= ?");
        }
        if (filter.budgetStatus.has_value()) {
            conditions.push_back("b.status = ?");
        }
        if (filter.projectId.has_value()) {
            conditions.push_back("b.project_id = ?");
        }
        if (!filter.start.empty()) {
            conditions.push_back("r.occurred_at >= ?");
        }
        if (!filter.end.empty()) {
            conditions.push_back("r.occurred_at <= ?");
        }
        if (!conditions.empty()) {
            sql += " WHERE ";
            for (std::size_t i = 0; i < conditions.size(); ++i) {
                if (i > 0) {
                    sql += " AND ";
                }
                sql += conditions[i];
            }
        }
        sql += " ORDER BY r.occurred_at DESC, r.id DESC LIMIT ?";

        Stmt statement(database_, sql);
        int index = 1;
        if (filter.employeeId.has_value()) {
            statement.bind(index++, *filter.employeeId);
        }
        if (!filter.category.empty()) {
            statement.bind(index++, filter.category);
        }
        if (filter.minAmount.has_value()) {
            statement.bind(index++, std::llabs(filter.minAmount->cents()));
        }
        if (filter.maxAmount.has_value()) {
            statement.bind(index++, std::llabs(filter.maxAmount->cents()));
        }
        if (filter.budgetStatus.has_value()) {
            statement.bind(index++, domain::budgetStatusToCode(*filter.budgetStatus));
        }
        if (filter.projectId.has_value()) {
            statement.bind(index++, *filter.projectId);
        }
        if (!filter.start.empty()) {
            statement.bind(index++, filter.start);
        }
        if (!filter.end.empty()) {
            statement.bind(index++, filter.end);
        }
        statement.bind(index, std::max(1, std::min(filter.limit, 5000)));

        std::vector<domain::Record> records;
        while (statement.step()) {
            records.push_back(mapRecord(statement));
        }
        return core::Result<std::vector<domain::Record>>::success(std::move(records));
    } catch (const std::exception& error) {
        return databaseFailure<std::vector<domain::Record>>("查询记录列表", error);
    }
}

core::Result<domain::Record> SqliteRecordRepository::create(
    const domain::Record& record) {
    try {
        Stmt statement(
            database_,
            "INSERT INTO records (owner_id, category, amount_cents, occurred_at, "
            "description, budget_id, created_at, updated_at) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?)");
        statement.bind(1, record.ownerId);
        statement.bind(2, record.category);
        statement.bind(3, record.amount.cents());
        statement.bind(4, record.occurredAt.toString());
        statement.bind(5, record.description);
        if (record.budgetId.has_value()) {
            statement.bind(6, *record.budgetId);
        } else {
            statement.bindNull(6);
        }
        statement.bind(7, record.createdAt.toString());
        statement.bind(8, record.updatedAt.toString());
        statement.step();
        domain::Record created = record;
        created.id = sqlite3_last_insert_rowid(database_);
        return core::Result<domain::Record>::success(std::move(created));
    } catch (const std::exception& error) {
        return databaseFailure<domain::Record>("创建记录", error);
    }
}

core::Status SqliteRecordRepository::update(const domain::Record& record) {
    try {
        Stmt statement(
            database_,
            "UPDATE records SET category = ?, amount_cents = ?, occurred_at = ?, "
            "description = ?, budget_id = ?, updated_at = ? WHERE id = ?");
        statement.bind(1, record.category);
        statement.bind(2, record.amount.cents());
        statement.bind(3, record.occurredAt.toString());
        statement.bind(4, record.description);
        if (record.budgetId.has_value()) {
            statement.bind(5, *record.budgetId);
        } else {
            statement.bindNull(5);
        }
        statement.bind(6, record.updatedAt.toString());
        statement.bind(7, record.id);
        statement.step();
        return core::ok();
    } catch (const std::exception& error) {
        return databaseStatusFailure("更新记录", error);
    }
}

core::Result<core::Money> SqliteRecordRepository::sumByOwner(
    domain::UserId ownerId) {
    try {
        Stmt statement(
            database_,
            "SELECT COALESCE(SUM(amount_cents), 0) FROM records WHERE owner_id = ?");
        statement.bind(1, ownerId);
        statement.step();
        return core::Result<core::Money>::success(
            core::Money::fromCents(statement.i64(0)));
    } catch (const std::exception& error) {
        return databaseFailure<core::Money>("汇总员工余额", error);
    }
}

core::Result<core::Money> SqliteRecordRepository::sumAll() {
    try {
        Stmt statement(
            database_,
            "SELECT COALESCE(SUM(amount_cents), 0) FROM records");
        statement.step();
        return core::Result<core::Money>::success(
            core::Money::fromCents(statement.i64(0)));
    } catch (const std::exception& error) {
        return databaseFailure<core::Money>("汇总公司余额", error);
    }
}

SqliteBudgetRepository::SqliteBudgetRepository(sqlite3* database)
    : database_(database) {}

core::Result<std::optional<domain::Budget>> SqliteBudgetRepository::findById(
    domain::BudgetId id) {
    try {
        Stmt statement(
            database_,
            "SELECT id, applicant_id, project_id, amount_cents, executed_cents, "
            "purpose, status, submitted_at, created_at, updated_at "
            "FROM budgets WHERE id = ?");
        statement.bind(1, id);
        if (!statement.step()) {
            return core::Result<std::optional<domain::Budget>>::success(std::nullopt);
        }
        return core::Result<std::optional<domain::Budget>>::success(
            mapBudget(statement));
    } catch (const std::exception& error) {
        return databaseFailure<std::optional<domain::Budget>>("查询预算", error);
    }
}

core::Result<std::vector<domain::Budget>> SqliteBudgetRepository::list(
    const domain::BudgetFilter& filter) {
    try {
        std::string sql =
            "SELECT id, applicant_id, project_id, amount_cents, executed_cents, "
            "purpose, status, submitted_at, created_at, updated_at FROM budgets";
        std::vector<std::string> conditions;
        if (filter.status.has_value()) {
            conditions.push_back("status = ?");
        }
        if (filter.applicantId.has_value()) {
            conditions.push_back("applicant_id = ?");
        }
        if (filter.projectId.has_value()) {
            conditions.push_back("project_id = ?");
        }
        if (!filter.start.empty()) {
            conditions.push_back("submitted_at >= ?");
        }
        if (!filter.end.empty()) {
            conditions.push_back("submitted_at <= ?");
        }
        if (filter.minAmount.has_value()) {
            conditions.push_back("amount_cents >= ?");
        }
        if (filter.maxAmount.has_value()) {
            conditions.push_back("amount_cents <= ?");
        }
        if (!conditions.empty()) {
            sql += " WHERE ";
            for (std::size_t i = 0; i < conditions.size(); ++i) {
                if (i > 0) {
                    sql += " AND ";
                }
                sql += conditions[i];
            }
        }
        sql += " ORDER BY submitted_at DESC, id DESC LIMIT ?";

        Stmt statement(database_, sql);
        int index = 1;
        if (filter.status.has_value()) {
            statement.bind(index++, domain::budgetStatusToCode(*filter.status));
        }
        if (filter.applicantId.has_value()) {
            statement.bind(index++, *filter.applicantId);
        }
        if (filter.projectId.has_value()) {
            statement.bind(index++, *filter.projectId);
        }
        if (!filter.start.empty()) {
            statement.bind(index++, filter.start);
        }
        if (!filter.end.empty()) {
            statement.bind(index++, filter.end);
        }
        if (filter.minAmount.has_value()) {
            statement.bind(index++, filter.minAmount->cents());
        }
        if (filter.maxAmount.has_value()) {
            statement.bind(index++, filter.maxAmount->cents());
        }
        statement.bind(index, std::max(1, std::min(filter.limit, 5000)));

        std::vector<domain::Budget> budgets;
        while (statement.step()) {
            budgets.push_back(mapBudget(statement));
        }
        return core::Result<std::vector<domain::Budget>>::success(
            std::move(budgets));
    } catch (const std::exception& error) {
        return databaseFailure<std::vector<domain::Budget>>("查询预算列表", error);
    }
}

core::Result<domain::Budget> SqliteBudgetRepository::create(
    const domain::Budget& budget) {
    try {
        Stmt statement(
            database_,
            "INSERT INTO budgets (applicant_id, project_id, amount_cents, "
            "executed_cents, purpose, status, submitted_at, created_at, updated_at) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)");
        statement.bind(1, budget.applicantId);
        statement.bind(2, budget.projectId);
        statement.bind(3, budget.amount.cents());
        statement.bind(4, budget.executed.cents());
        statement.bind(5, budget.purpose);
        statement.bind(6, domain::budgetStatusToCode(budget.status));
        statement.bind(7, budget.submittedAt.toString());
        statement.bind(8, budget.createdAt.toString());
        statement.bind(9, budget.updatedAt.toString());
        statement.step();
        domain::Budget created = budget;
        created.id = sqlite3_last_insert_rowid(database_);
        return core::Result<domain::Budget>::success(std::move(created));
    } catch (const std::exception& error) {
        return databaseFailure<domain::Budget>("创建预算", error);
    }
}

core::Status SqliteBudgetRepository::update(const domain::Budget& budget) {
    try {
        Stmt statement(
            database_,
            "UPDATE budgets SET executed_cents = ?, status = ?, updated_at = ? "
            "WHERE id = ?");
        statement.bind(1, budget.executed.cents());
        statement.bind(2, domain::budgetStatusToCode(budget.status));
        statement.bind(3, budget.updatedAt.toString());
        statement.bind(4, budget.id);
        statement.step();
        return core::ok();
    } catch (const std::exception& error) {
        return databaseStatusFailure("更新预算", error);
    }
}

core::Result<core::Money> SqliteBudgetRepository::sumExecuted(
    domain::BudgetId budgetId) {
    try {
        Stmt statement(
            database_,
            "SELECT COALESCE(SUM(-amount_cents), 0) FROM records "
            "WHERE budget_id = ? AND amount_cents < 0");
        statement.bind(1, budgetId);
        statement.step();
        return core::Result<core::Money>::success(
            core::Money::fromCents(statement.i64(0)));
    } catch (const std::exception& error) {
        return databaseFailure<core::Money>("汇总预算执行额", error);
    }
}

SqliteApprovalRepository::SqliteApprovalRepository(sqlite3* database)
    : database_(database) {}

core::Result<std::optional<domain::Approval>>
SqliteApprovalRepository::findByBudgetId(domain::BudgetId budgetId) {
    try {
        Stmt statement(
            database_,
            "SELECT id, budget_id, approver_id, decision, reason, decided_at "
            "FROM approvals WHERE budget_id = ?");
        statement.bind(1, budgetId);
        if (!statement.step()) {
            return core::Result<std::optional<domain::Approval>>::success(
                std::nullopt);
        }
        return core::Result<std::optional<domain::Approval>>::success(
            mapApproval(statement));
    } catch (const std::exception& error) {
        return databaseFailure<std::optional<domain::Approval>>("查询审批", error);
    }
}

core::Result<domain::Approval> SqliteApprovalRepository::create(
    const domain::Approval& approval) {
    try {
        Stmt statement(
            database_,
            "INSERT INTO approvals (budget_id, approver_id, decision, reason, "
            "decided_at) VALUES (?, ?, ?, ?, ?)");
        statement.bind(1, approval.budgetId);
        statement.bind(2, approval.approverId);
        statement.bind(3, domain::approvalDecisionToCode(approval.decision));
        statement.bind(4, approval.reason);
        statement.bind(5, approval.decidedAt.toString());
        statement.step();
        domain::Approval created = approval;
        created.id = sqlite3_last_insert_rowid(database_);
        return core::Result<domain::Approval>::success(std::move(created));
    } catch (const std::exception& error) {
        if (isUniqueViolation(error.what())) {
            return core::fail<domain::Approval>(core::ErrorCode::Conflict,
                                                "该预算已经审批。");
        }
        return databaseFailure<domain::Approval>("创建审批", error);
    }
}

SqliteReportRepository::SqliteReportRepository(sqlite3* database)
    : database_(database) {}

core::Result<std::optional<domain::AnomalyReport>>
SqliteReportRepository::findById(domain::ReportId id) {
    try {
        Stmt statement(
            database_,
            "SELECT id, reporter_id, record_ids, description, created_at "
            "FROM anomaly_reports WHERE id = ?");
        statement.bind(1, id);
        if (!statement.step()) {
            return core::Result<std::optional<domain::AnomalyReport>>::success(
                std::nullopt);
        }
        return core::Result<std::optional<domain::AnomalyReport>>::success(
            mapReport(statement));
    } catch (const std::exception& error) {
        return databaseFailure<std::optional<domain::AnomalyReport>>("查询异常报告",
                                                                     error);
    }
}

core::Result<std::vector<domain::AnomalyReport>> SqliteReportRepository::list(
    std::optional<domain::UserId> reporterId) {
    try {
        std::string sql =
            "SELECT id, reporter_id, record_ids, description, created_at "
            "FROM anomaly_reports";
        if (reporterId.has_value()) {
            sql += " WHERE reporter_id = ?";
        }
        sql += " ORDER BY created_at DESC, id DESC";
        Stmt statement(database_, sql);
        if (reporterId.has_value()) {
            statement.bind(1, *reporterId);
        }
        std::vector<domain::AnomalyReport> reports;
        while (statement.step()) {
            reports.push_back(mapReport(statement));
        }
        return core::Result<std::vector<domain::AnomalyReport>>::success(
            std::move(reports));
    } catch (const std::exception& error) {
        return databaseFailure<std::vector<domain::AnomalyReport>>(
            "查询异常报告列表", error);
    }
}

core::Result<domain::AnomalyReport> SqliteReportRepository::create(
    const domain::AnomalyReport& report) {
    try {
        Stmt statement(
            database_,
            "INSERT INTO anomaly_reports (reporter_id, record_ids, description, "
            "created_at) VALUES (?, ?, ?, ?)");
        statement.bind(1, report.reporterId);
        statement.bind(2, joinIds(report.recordIds));
        statement.bind(3, report.description);
        statement.bind(4, report.createdAt.toString());
        statement.step();
        domain::AnomalyReport created = report;
        created.id = sqlite3_last_insert_rowid(database_);
        return core::Result<domain::AnomalyReport>::success(std::move(created));
    } catch (const std::exception& error) {
        return databaseFailure<domain::AnomalyReport>("创建异常报告", error);
    }
}

core::Result<bool> SqliteReportRepository::existsDuplicate(
    domain::UserId reporterId,
    const std::vector<domain::RecordId>& recordIds,
    std::string_view description) {
    try {
        Stmt statement(
            database_,
            "SELECT 1 FROM anomaly_reports WHERE reporter_id = ? AND record_ids = ? "
            "AND description = ? LIMIT 1");
        statement.bind(1, reporterId);
        statement.bind(2, joinIds(recordIds));
        statement.bind(3, std::string(description));
        return core::Result<bool>::success(statement.step());
    } catch (const std::exception& error) {
        return databaseFailure<bool>("检查重复异常报告", error);
    }
}

SqliteLogRepository::SqliteLogRepository(sqlite3* database) : database_(database) {}

core::Status SqliteLogRepository::append(const domain::OperationLog& log) {
    try {
        Stmt statement(
            database_,
            "INSERT INTO operation_logs (actor_id, actor_name, actor_role, action, "
            "object_type, object_id, result, detail, before_json, after_json, "
            "created_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
        if (log.actorId.has_value()) {
            statement.bind(1, *log.actorId);
        } else {
            statement.bindNull(1);
        }
        statement.bind(2, log.actorName);
        statement.bind(3, log.actorRole);
        statement.bind(4, log.action);
        statement.bind(5, log.objectType);
        statement.bind(6, log.objectId);
        statement.bind(7, log.result);
        statement.bind(8, log.detail);
        statement.bind(9, log.beforeJson);
        statement.bind(10, log.afterJson);
        statement.bind(11, log.createdAt.toString());
        statement.step();
        return core::ok();
    } catch (const std::exception& error) {
        return databaseStatusFailure("写入操作日志", error);
    }
}

core::Result<std::vector<domain::OperationLog>> SqliteLogRepository::list(
    const domain::LogFilter& filter) {
    try {
        std::string sql =
            "SELECT id, actor_id, actor_name, actor_role, action, object_type, "
            "object_id, result, detail, before_json, after_json, created_at "
            "FROM operation_logs";
        std::vector<std::string> conditions;
        if (filter.actorId.has_value()) {
            conditions.push_back("actor_id = ?");
        }
        if (!filter.action.empty()) {
            conditions.push_back("action = ?");
        }
        if (!filter.objectType.empty()) {
            conditions.push_back("object_type = ?");
        }
        if (!filter.result.empty()) {
            conditions.push_back("result = ?");
        }
        if (!filter.start.empty()) {
            conditions.push_back("created_at >= ?");
        }
        if (!filter.end.empty()) {
            conditions.push_back("created_at <= ?");
        }
        if (!conditions.empty()) {
            sql += " WHERE ";
            for (std::size_t i = 0; i < conditions.size(); ++i) {
                if (i > 0) {
                    sql += " AND ";
                }
                sql += conditions[i];
            }
        }
        sql += " ORDER BY created_at DESC, id DESC LIMIT ?";

        Stmt statement(database_, sql);
        int index = 1;
        if (filter.actorId.has_value()) {
            statement.bind(index++, *filter.actorId);
        }
        if (!filter.action.empty()) {
            statement.bind(index++, filter.action);
        }
        if (!filter.objectType.empty()) {
            statement.bind(index++, filter.objectType);
        }
        if (!filter.result.empty()) {
            statement.bind(index++, filter.result);
        }
        if (!filter.start.empty()) {
            statement.bind(index++, filter.start);
        }
        if (!filter.end.empty()) {
            statement.bind(index++, filter.end);
        }
        statement.bind(index, std::max(1, std::min(filter.limit, 5000)));

        std::vector<domain::OperationLog> logs;
        while (statement.step()) {
            logs.push_back(mapLog(statement));
        }
        return core::Result<std::vector<domain::OperationLog>>::success(
            std::move(logs));
    } catch (const std::exception& error) {
        return databaseFailure<std::vector<domain::OperationLog>>("查询操作日志",
                                                                  error);
    }
}

core::Result<std::vector<std::string>> SqliteLogRepository::distinctActions() {
    try {
        Stmt statement(
            database_,
            "SELECT DISTINCT action FROM operation_logs ORDER BY action");
        std::vector<std::string> actions;
        while (statement.step()) {
            actions.push_back(statement.text(0));
        }
        return core::Result<std::vector<std::string>>::success(std::move(actions));
    } catch (const std::exception& error) {
        return databaseFailure<std::vector<std::string>>("查询操作类型", error);
    }
}

SqliteUnitOfWork::SqliteUnitOfWork(sqlite3* database)
    : database_(database),
      users_(database),
      projects_(database),
      records_(database),
      budgets_(database),
      approvals_(database),
      reports_(database),
      logs_(database) {}

SqliteUnitOfWork::~SqliteUnitOfWork() {
    if (active_) {
        (void)SqliteUnitOfWork::rollback();
    }
}

core::Status SqliteUnitOfWork::begin() {
    if (active_) {
        return core::fail(core::ErrorCode::Conflict, "事务已经开启。");
    }
    auto status = exec(database_, "BEGIN IMMEDIATE", "开启事务");
    if (status) {
        active_ = true;
    }
    return status;
}

core::Status SqliteUnitOfWork::commit() {
    if (!active_) {
        return core::fail(core::ErrorCode::Conflict, "事务尚未开启。");
    }
    auto status = exec(database_, "COMMIT", "提交事务");
    if (status) {
        active_ = false;
    }
    return status;
}

core::Status SqliteUnitOfWork::rollback() {
    if (!active_) {
        return core::ok();
    }
    auto status = exec(database_, "ROLLBACK", "回滚事务");
    if (status) {
        active_ = false;
    }
    return status;
}

SqliteUnitOfWorkFactory::SqliteUnitOfWorkFactory(
    std::shared_ptr<SqliteDatabase> database)
    : database_(std::move(database)) {}

core::Result<std::unique_ptr<application::UnitOfWork>>
SqliteUnitOfWorkFactory::create() {
    return core::Result<std::unique_ptr<application::UnitOfWork>>::success(
        std::make_unique<SqliteUnitOfWork>(database_->raw()));
}

}  // namespace ledger::infrastructure
