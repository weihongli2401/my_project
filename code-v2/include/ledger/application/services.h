#pragma once

#include <optional>
#include <string>
#include <vector>

#include "ledger/application/dto.h"
#include "ledger/application/ports.h"

namespace ledger::application {

// 统一写操作日志。调用方必须传入当前 UnitOfWork，保证业务数据和日志同事务。
class AuditService {
public:
    explicit AuditService(Clock& clock);

    core::Status record(UnitOfWork& unitOfWork,
                        const std::optional<domain::User>& actor,
                        std::string action,
                        std::string objectType,
                        std::string objectId,
                        std::string result,
                        std::string detail,
                        std::string beforeJson = {},
                        std::string afterJson = {},
                        std::string actorName = {},
                        std::string actorRole = {});

private:
    Clock& clock_;
};

class AuthService {
public:
    AuthService(UnitOfWorkFactory& unitOfWorkFactory,
                PasswordHasher& passwordHasher,
                Clock& clock,
                AuditService& audit);

    core::Result<LoginResult> login(const LoginRequest& request);
    core::Result<domain::User> registerUser(const RegisterUserRequest& request);
    core::Status logout(const domain::User& actor);

private:
    UnitOfWorkFactory& unitOfWorkFactory_;
    PasswordHasher& passwordHasher_;
    Clock& clock_;
    AuditService& audit_;
};

class AdminService {
public:
    AdminService(UnitOfWorkFactory& unitOfWorkFactory,
                 PasswordHasher& passwordHasher,
                 Clock& clock,
                 AuditService& audit);

    core::Result<std::vector<domain::User>> listUsers(const domain::User& actor);
    core::Result<std::vector<domain::User>> listEmployees(
        const domain::User& actor);
    core::Result<domain::User> createUser(const domain::User& actor,
                                          const CreateUserRequest& request);
    core::Status updateUser(const domain::User& actor,
                            const UpdateUserRequest& request);

    core::Result<std::vector<domain::Project>> listProjects(
        const domain::User& actor,
        bool includeInactive = false);
    core::Result<domain::Project> createProject(const domain::User& actor,
                                                const CreateProjectRequest& request);
    core::Status updateProject(const domain::User& actor,
                               const UpdateProjectRequest& request);

private:
    UnitOfWorkFactory& unitOfWorkFactory_;
    PasswordHasher& passwordHasher_;
    Clock& clock_;
    AuditService& audit_;
};

// 根据关联支出重算预算执行额和状态。RecordService 和 BudgetService 共用。
class BudgetExecutionService {
public:
    explicit BudgetExecutionService(Clock& clock);

    core::Status recalculate(UnitOfWork& unitOfWork, domain::BudgetId budgetId);

private:
    Clock& clock_;
};

class RecordService {
public:
    RecordService(UnitOfWorkFactory& unitOfWorkFactory,
                  Clock& clock,
                  AuditService& audit,
                  BudgetExecutionService& execution);

    core::Result<RecordSummary> createRecord(const domain::User& actor,
                                             const CreateRecordRequest& request);
    core::Result<RecordSummary> updateRecord(const domain::User& actor,
                                             const UpdateRecordRequest& request);
    core::Result<std::vector<RecordSummary>> queryRecords(
        const domain::User& actor,
        const domain::RecordFilter& filter);
    core::Result<core::Money> employeeBalance(const domain::User& actor,
                                              domain::UserId employeeId);

private:
    UnitOfWorkFactory& unitOfWorkFactory_;
    Clock& clock_;
    AuditService& audit_;
    BudgetExecutionService& execution_;
};

class BudgetService {
public:
    BudgetService(UnitOfWorkFactory& unitOfWorkFactory,
                  Clock& clock,
                  AuditService& audit,
                  BudgetExecutionService& execution);

    core::Result<BudgetSummary> submitBudget(const domain::User& actor,
                                             const SubmitBudgetRequest& request);
    core::Result<BudgetSummary> reviewBudget(const domain::User& actor,
                                             const ReviewBudgetRequest& request);
    core::Result<std::vector<BudgetSummary>> queryBudgets(
        const domain::User& actor,
        const domain::BudgetFilter& filter);
    core::Result<std::vector<BudgetSummary>> pendingPriority(
        const domain::User& actor);

private:
    UnitOfWorkFactory& unitOfWorkFactory_;
    Clock& clock_;
    AuditService& audit_;
    BudgetExecutionService& execution_;
};

class ReportService {
public:
    ReportService(UnitOfWorkFactory& unitOfWorkFactory,
                  Clock& clock,
                  AuditService& audit);

    core::Result<ReportSummary> createReport(const domain::User& actor,
                                             const CreateReportRequest& request);
    core::Result<std::vector<ReportSummary>> queryReports(const domain::User& actor);

private:
    UnitOfWorkFactory& unitOfWorkFactory_;
    Clock& clock_;
    AuditService& audit_;
};

class AnalyticsService {
public:
    AnalyticsService(UnitOfWorkFactory& unitOfWorkFactory,
                     Clock& clock,
                     AuditService& audit);

    core::Result<StatsSummary> stats(const domain::User& actor,
                                     const StatsRequest& request);
    core::Result<core::Money> companyBalance(const domain::User& actor);
    core::Result<core::Money> employeeBalance(const domain::User& actor,
                                              domain::UserId employeeId);

private:
    UnitOfWorkFactory& unitOfWorkFactory_;
    Clock& clock_;
    AuditService& audit_;
};

class LogService {
public:
    LogService(UnitOfWorkFactory& unitOfWorkFactory,
               Clock& clock,
               AuditService& audit);

    core::Result<std::vector<domain::OperationLog>> queryLogs(
        const domain::User& actor,
        const domain::LogFilter& filter);
    core::Result<std::vector<std::string>> listActions(const domain::User& actor);

private:
    UnitOfWorkFactory& unitOfWorkFactory_;
    Clock& clock_;
    AuditService& audit_;
};

// 组合根：只负责装配，不包含业务逻辑。
class ApplicationServices {
public:
    ApplicationServices(UnitOfWorkFactory& unitOfWorkFactory,
                        PasswordHasher& passwordHasher,
                        Clock& clock);

    AuthService& auth() { return auth_; }
    AdminService& admin() { return admin_; }
    RecordService& records() { return records_; }
    BudgetService& budgets() { return budgets_; }
    ReportService& reports() { return reports_; }
    AnalyticsService& analytics() { return analytics_; }
    LogService& logs() { return logs_; }

private:
    AuditService audit_;
    BudgetExecutionService budgetExecution_;
    AuthService auth_;
    AdminService admin_;
    RecordService records_;
    BudgetService budgets_;
    ReportService reports_;
    AnalyticsService analytics_;
    LogService logs_;
};

}  // namespace ledger::application
