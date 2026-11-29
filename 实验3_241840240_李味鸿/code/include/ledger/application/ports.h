#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ledger/core/result.h"
#include "ledger/core/timestamp.h"
#include "ledger/domain/entities.h"
#include "ledger/domain/filters.h"

namespace ledger::application {

// ---------------------------------------------------------------------------
// Repository 端口
// ---------------------------------------------------------------------------

class UserRepository {
public:
    virtual ~UserRepository() = default;

    virtual core::Result<std::optional<domain::UserCredential>>
    findCredentialByUsername(std::string_view username) = 0;

    virtual core::Result<std::optional<domain::User>> findById(
        domain::UserId id) = 0;

    virtual core::Result<std::vector<domain::User>> list() = 0;

    virtual core::Result<domain::User> create(
        const domain::User& user,
        const domain::PasswordHash& password) = 0;

    virtual core::Status update(const domain::User& user) = 0;

    virtual core::Status updatePassword(
        domain::UserId id,
        const domain::PasswordHash& password) = 0;
};

class ProjectRepository {
public:
    virtual ~ProjectRepository() = default;

    virtual core::Result<std::optional<domain::Project>> findById(
        domain::ProjectId id) = 0;

    virtual core::Result<std::vector<domain::Project>> list(bool includeInactive) = 0;

    virtual core::Result<domain::Project> create(const domain::Project& project) = 0;

    virtual core::Status update(const domain::Project& project) = 0;
};

class RecordRepository {
public:
    virtual ~RecordRepository() = default;

    virtual core::Result<std::optional<domain::Record>> findById(
        domain::RecordId id) = 0;

    virtual core::Result<std::vector<domain::Record>> list(
        const domain::RecordFilter& filter) = 0;

    virtual core::Result<domain::Record> create(const domain::Record& record) = 0;

    virtual core::Status update(const domain::Record& record) = 0;

    virtual core::Result<core::Money> sumByOwner(domain::UserId ownerId) = 0;

    virtual core::Result<core::Money> sumAll() = 0;
};

class BudgetRepository {
public:
    virtual ~BudgetRepository() = default;

    virtual core::Result<std::optional<domain::Budget>> findById(
        domain::BudgetId id) = 0;

    virtual core::Result<std::vector<domain::Budget>> list(
        const domain::BudgetFilter& filter) = 0;

    virtual core::Result<domain::Budget> create(const domain::Budget& budget) = 0;

    virtual core::Status update(const domain::Budget& budget) = 0;

    virtual core::Result<core::Money> sumExecuted(
        domain::BudgetId budgetId) = 0;
};

class ApprovalRepository {
public:
    virtual ~ApprovalRepository() = default;

    virtual core::Result<std::optional<domain::Approval>> findByBudgetId(
        domain::BudgetId budgetId) = 0;

    virtual core::Result<domain::Approval> create(
        const domain::Approval& approval) = 0;
};

class ReportRepository {
public:
    virtual ~ReportRepository() = default;

    virtual core::Result<std::optional<domain::AnomalyReport>> findById(
        domain::ReportId id) = 0;

    virtual core::Result<std::vector<domain::AnomalyReport>> list(
        std::optional<domain::UserId> reporterId) = 0;

    virtual core::Result<domain::AnomalyReport> create(
        const domain::AnomalyReport& report) = 0;

    virtual core::Result<bool> existsDuplicate(
        domain::UserId reporterId,
        const std::vector<domain::RecordId>& recordIds,
        std::string_view description) = 0;
};

class LogRepository {
public:
    virtual ~LogRepository() = default;

    virtual core::Status append(const domain::OperationLog& log) = 0;

    virtual core::Result<std::vector<domain::OperationLog>> list(
        const domain::LogFilter& filter) = 0;

    virtual core::Result<std::vector<std::string>> distinctActions() = 0;
};

// ---------------------------------------------------------------------------
// 事务与工作单元
// ---------------------------------------------------------------------------

class UnitOfWork {
public:
    virtual ~UnitOfWork() = default;

    virtual core::Status begin() = 0;
    virtual core::Status commit() = 0;
    virtual core::Status rollback() = 0;

    virtual UserRepository& users() = 0;
    virtual ProjectRepository& projects() = 0;
    virtual RecordRepository& records() = 0;
    virtual BudgetRepository& budgets() = 0;
    virtual ApprovalRepository& approvals() = 0;
    virtual ReportRepository& reports() = 0;
    virtual LogRepository& logs() = 0;
};

class UnitOfWorkFactory {
public:
    virtual ~UnitOfWorkFactory() = default;

    virtual core::Result<std::unique_ptr<UnitOfWork>> create() = 0;
};

// ---------------------------------------------------------------------------
// 基础设施端口
// ---------------------------------------------------------------------------

class PasswordHasher {
public:
    virtual ~PasswordHasher() = default;

    virtual core::Result<domain::PasswordHash> hash(
        std::string_view password) const = 0;

    virtual bool verify(std::string_view password,
                        const domain::PasswordHash& hash) const = 0;
};

class Clock {
public:
    virtual ~Clock() = default;

    virtual core::Timestamp now() const = 0;
};

}  // namespace ledger::application
