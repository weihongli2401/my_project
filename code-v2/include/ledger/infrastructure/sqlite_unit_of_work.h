#pragma once

#include <memory>

#include <sqlite3.h>

#include "ledger/application/ports.h"
#include "ledger/infrastructure/sqlite_database.h"

namespace ledger::infrastructure {

// 以下 Repository 是框架阶段的占位实现。它们已经满足接口，
// 具体 SQL 在对应垂直切片中替换；这样上层编译和测试不受影响。
class SqliteUserRepository : public application::UserRepository {
public:
    explicit SqliteUserRepository(sqlite3* database);

    core::Result<std::optional<domain::UserCredential>> findCredentialByUsername(
        std::string_view username) override;
    core::Result<std::optional<domain::User>> findById(domain::UserId id) override;
    core::Result<std::vector<domain::User>> list() override;
    core::Result<domain::User> create(const domain::User& user,
                                      const domain::PasswordHash& password) override;
    core::Status update(const domain::User& user) override;
    core::Status updatePassword(domain::UserId id,
                                const domain::PasswordHash& password) override;

private:
    sqlite3* database_;
};

class SqliteProjectRepository : public application::ProjectRepository {
public:
    explicit SqliteProjectRepository(sqlite3* database);

    core::Result<std::optional<domain::Project>> findById(
        domain::ProjectId id) override;
    core::Result<std::vector<domain::Project>> list(bool includeInactive) override;
    core::Result<domain::Project> create(const domain::Project& project) override;
    core::Status update(const domain::Project& project) override;

private:
    sqlite3* database_;
};

class SqliteRecordRepository : public application::RecordRepository {
public:
    explicit SqliteRecordRepository(sqlite3* database);

    core::Result<std::optional<domain::Record>> findById(
        domain::RecordId id) override;
    core::Result<std::vector<domain::Record>> list(
        const domain::RecordFilter& filter) override;
    core::Result<domain::Record> create(const domain::Record& record) override;
    core::Status update(const domain::Record& record) override;
    core::Result<core::Money> sumByOwner(domain::UserId ownerId) override;
    core::Result<core::Money> sumAll() override;

private:
    sqlite3* database_;
};

class SqliteBudgetRepository : public application::BudgetRepository {
public:
    explicit SqliteBudgetRepository(sqlite3* database);

    core::Result<std::optional<domain::Budget>> findById(
        domain::BudgetId id) override;
    core::Result<std::vector<domain::Budget>> list(
        const domain::BudgetFilter& filter) override;
    core::Result<domain::Budget> create(const domain::Budget& budget) override;
    core::Status update(const domain::Budget& budget) override;
    core::Result<core::Money> sumExecuted(domain::BudgetId budgetId) override;

private:
    sqlite3* database_;
};

class SqliteApprovalRepository : public application::ApprovalRepository {
public:
    explicit SqliteApprovalRepository(sqlite3* database);

    core::Result<std::optional<domain::Approval>> findByBudgetId(
        domain::BudgetId budgetId) override;
    core::Result<domain::Approval> create(
        const domain::Approval& approval) override;

private:
    sqlite3* database_;
};

class SqliteReportRepository : public application::ReportRepository {
public:
    explicit SqliteReportRepository(sqlite3* database);

    core::Result<std::optional<domain::AnomalyReport>> findById(
        domain::ReportId id) override;
    core::Result<std::vector<domain::AnomalyReport>> list(
        std::optional<domain::UserId> reporterId) override;
    core::Result<domain::AnomalyReport> create(
        const domain::AnomalyReport& report) override;
    core::Result<bool> existsDuplicate(
        domain::UserId reporterId,
        const std::vector<domain::RecordId>& recordIds,
        std::string_view description) override;

private:
    sqlite3* database_;
};

class SqliteLogRepository : public application::LogRepository {
public:
    explicit SqliteLogRepository(sqlite3* database);

    core::Status append(const domain::OperationLog& log) override;
    core::Result<std::vector<domain::OperationLog>> list(
        const domain::LogFilter& filter) override;
    core::Result<std::vector<std::string>> distinctActions() override;

private:
    sqlite3* database_;
};

class SqliteUnitOfWork : public application::UnitOfWork {
public:
    explicit SqliteUnitOfWork(sqlite3* database);
    ~SqliteUnitOfWork() override;

    core::Status begin() override;
    core::Status commit() override;
    core::Status rollback() override;

    application::UserRepository& users() override { return users_; }
    application::ProjectRepository& projects() override { return projects_; }
    application::RecordRepository& records() override { return records_; }
    application::BudgetRepository& budgets() override { return budgets_; }
    application::ApprovalRepository& approvals() override { return approvals_; }
    application::ReportRepository& reports() override { return reports_; }
    application::LogRepository& logs() override { return logs_; }

private:
    sqlite3* database_;
    bool active_ = false;

    SqliteUserRepository users_;
    SqliteProjectRepository projects_;
    SqliteRecordRepository records_;
    SqliteBudgetRepository budgets_;
    SqliteApprovalRepository approvals_;
    SqliteReportRepository reports_;
    SqliteLogRepository logs_;
};

class SqliteUnitOfWorkFactory : public application::UnitOfWorkFactory {
public:
    explicit SqliteUnitOfWorkFactory(std::shared_ptr<SqliteDatabase> database);

    core::Result<std::unique_ptr<application::UnitOfWork>> create() override;

private:
    std::shared_ptr<SqliteDatabase> database_;
};

}  // namespace ledger::infrastructure
