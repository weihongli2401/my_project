#include "ledger/infrastructure/sqlite_unit_of_work.h"

#include <string>
#include <utility>

namespace ledger::infrastructure {

namespace {

template <typename T>
core::Result<T> todo(const std::string& name) {
    return core::fail<T>(core::ErrorCode::NotImplemented,
                         name + " 的 SQLite 实现将在对应垂直切片中完成。");
}

core::Status todoStatus(const std::string& name) {
    return core::fail(core::ErrorCode::NotImplemented,
                      name + " 的 SQLite 实现将在对应垂直切片中完成。");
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
    (void)username;
    (void)database_;
    return todo<std::optional<domain::UserCredential>>("UserRepository::findCredentialByUsername");
}

core::Result<std::optional<domain::User>> SqliteUserRepository::findById(
    domain::UserId id) {
    (void)id;
    (void)database_;
    return todo<std::optional<domain::User>>("UserRepository::findById");
}

core::Result<std::vector<domain::User>> SqliteUserRepository::list() {
    (void)database_;
    return todo<std::vector<domain::User>>("UserRepository::list");
}

core::Result<domain::User> SqliteUserRepository::create(
    const domain::User& user,
    const domain::PasswordHash& password) {
    (void)user;
    (void)password;
    (void)database_;
    return todo<domain::User>("UserRepository::create");
}

core::Status SqliteUserRepository::update(const domain::User& user) {
    (void)user;
    (void)database_;
    return todoStatus("UserRepository::update");
}

core::Status SqliteUserRepository::updatePassword(
    domain::UserId id,
    const domain::PasswordHash& password) {
    (void)id;
    (void)password;
    (void)database_;
    return todoStatus("UserRepository::updatePassword");
}

SqliteProjectRepository::SqliteProjectRepository(sqlite3* database)
    : database_(database) {}

core::Result<std::optional<domain::Project>> SqliteProjectRepository::findById(
    domain::ProjectId id) {
    (void)id;
    (void)database_;
    return todo<std::optional<domain::Project>>("ProjectRepository::findById");
}

core::Result<std::vector<domain::Project>> SqliteProjectRepository::list(
    bool includeInactive) {
    (void)includeInactive;
    (void)database_;
    return todo<std::vector<domain::Project>>("ProjectRepository::list");
}

core::Result<domain::Project> SqliteProjectRepository::create(
    const domain::Project& project) {
    (void)project;
    (void)database_;
    return todo<domain::Project>("ProjectRepository::create");
}

core::Status SqliteProjectRepository::update(const domain::Project& project) {
    (void)project;
    (void)database_;
    return todoStatus("ProjectRepository::update");
}

SqliteRecordRepository::SqliteRecordRepository(sqlite3* database)
    : database_(database) {}

core::Result<std::optional<domain::Record>> SqliteRecordRepository::findById(
    domain::RecordId id) {
    (void)id;
    (void)database_;
    return todo<std::optional<domain::Record>>("RecordRepository::findById");
}

core::Result<std::vector<domain::Record>> SqliteRecordRepository::list(
    const domain::RecordFilter& filter) {
    (void)filter;
    (void)database_;
    return todo<std::vector<domain::Record>>("RecordRepository::list");
}

core::Result<domain::Record> SqliteRecordRepository::create(
    const domain::Record& record) {
    (void)record;
    (void)database_;
    return todo<domain::Record>("RecordRepository::create");
}

core::Status SqliteRecordRepository::update(const domain::Record& record) {
    (void)record;
    (void)database_;
    return todoStatus("RecordRepository::update");
}

core::Result<core::Money> SqliteRecordRepository::sumByOwner(
    domain::UserId ownerId) {
    (void)ownerId;
    (void)database_;
    return todo<core::Money>("RecordRepository::sumByOwner");
}

SqliteBudgetRepository::SqliteBudgetRepository(sqlite3* database)
    : database_(database) {}

core::Result<std::optional<domain::Budget>> SqliteBudgetRepository::findById(
    domain::BudgetId id) {
    (void)id;
    (void)database_;
    return todo<std::optional<domain::Budget>>("BudgetRepository::findById");
}

core::Result<std::vector<domain::Budget>> SqliteBudgetRepository::list(
    const domain::BudgetFilter& filter) {
    (void)filter;
    (void)database_;
    return todo<std::vector<domain::Budget>>("BudgetRepository::list");
}

core::Result<domain::Budget> SqliteBudgetRepository::create(
    const domain::Budget& budget) {
    (void)budget;
    (void)database_;
    return todo<domain::Budget>("BudgetRepository::create");
}

core::Status SqliteBudgetRepository::update(const domain::Budget& budget) {
    (void)budget;
    (void)database_;
    return todoStatus("BudgetRepository::update");
}

core::Result<core::Money> SqliteBudgetRepository::sumExecuted(
    domain::BudgetId budgetId) {
    (void)budgetId;
    (void)database_;
    return todo<core::Money>("BudgetRepository::sumExecuted");
}

SqliteApprovalRepository::SqliteApprovalRepository(sqlite3* database)
    : database_(database) {}

core::Result<std::optional<domain::Approval>>
SqliteApprovalRepository::findByBudgetId(domain::BudgetId budgetId) {
    (void)budgetId;
    (void)database_;
    return todo<std::optional<domain::Approval>>("ApprovalRepository::findByBudgetId");
}

core::Result<domain::Approval> SqliteApprovalRepository::create(
    const domain::Approval& approval) {
    (void)approval;
    (void)database_;
    return todo<domain::Approval>("ApprovalRepository::create");
}

SqliteReportRepository::SqliteReportRepository(sqlite3* database)
    : database_(database) {}

core::Result<std::optional<domain::AnomalyReport>>
SqliteReportRepository::findById(domain::ReportId id) {
    (void)id;
    (void)database_;
    return todo<std::optional<domain::AnomalyReport>>("ReportRepository::findById");
}

core::Result<std::vector<domain::AnomalyReport>> SqliteReportRepository::list(
    std::optional<domain::UserId> reporterId) {
    (void)reporterId;
    (void)database_;
    return todo<std::vector<domain::AnomalyReport>>("ReportRepository::list");
}

core::Result<domain::AnomalyReport> SqliteReportRepository::create(
    const domain::AnomalyReport& report) {
    (void)report;
    (void)database_;
    return todo<domain::AnomalyReport>("ReportRepository::create");
}

core::Result<bool> SqliteReportRepository::existsDuplicate(
    domain::UserId reporterId,
    const std::vector<domain::RecordId>& recordIds,
    std::string_view description) {
    (void)reporterId;
    (void)recordIds;
    (void)description;
    (void)database_;
    return todo<bool>("ReportRepository::existsDuplicate");
}

SqliteLogRepository::SqliteLogRepository(sqlite3* database) : database_(database) {}

core::Status SqliteLogRepository::append(const domain::OperationLog& log) {
    (void)log;
    (void)database_;
    return todoStatus("LogRepository::append");
}

core::Result<std::vector<domain::OperationLog>> SqliteLogRepository::list(
    const domain::LogFilter& filter) {
    (void)filter;
    (void)database_;
    return todo<std::vector<domain::OperationLog>>("LogRepository::list");
}

core::Result<std::vector<std::string>> SqliteLogRepository::distinctActions() {
    (void)database_;
    return todo<std::vector<std::string>>("LogRepository::distinctActions");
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
        (void)rollback();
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
