#pragma once

#include <optional>
#include <string>
#include <vector>

#include "audit.h"
#include "database.h"
#include "models.h"

namespace ledger {

// ---------------------------------------------------------------------------
// 权限辅助
// ---------------------------------------------------------------------------
void requireEmployee(const User& actor);
void requireBoss(const User& actor);
void requireFinance(const User& actor);
void requireStaff(const User& actor);
void requireEmployeeOrStaff(const User& actor);

// ---------------------------------------------------------------------------
// 登录
// ---------------------------------------------------------------------------
class AuthService {
public:
    AuthService(Database& database, AuditLogger& audit);
    User login(const std::string& username, const std::string& password);
    User registerUser(const std::string& username,
                      const std::string& password,
                      Role role,
                      const std::string& requestKey = "");
    void logout(const User& actor);

private:
    Database& database_;
    AuditLogger& audit_;
};

// ---------------------------------------------------------------------------
// 账户和项目
// ---------------------------------------------------------------------------
class AdminService {
public:
    AdminService(Database& database, AuditLogger& audit);

    User createUser(const User& actor,
                    const std::string& username,
                    const std::string& password,
                    const std::string& fullName,
                    Role role,
                    int accountLevel,
                    const std::string& requestKey = "");

    std::vector<User> listUsers(const User& actor);
    std::vector<User> listEmployees(const User& actor);
    User findUserByUsername(const std::string& username);
    User updateUser(const User& actor,
                    long long userId,
                    const std::string& fullName,
                    Role role,
                    int accountLevel,
                    bool active,
                    const std::string& newPassword = "",
                    const std::string& requestKey = "");

    Project createProject(const User& actor,
                          const std::string& code,
                          const std::string& name,
                          int level,
                          const std::string& requestKey = "");
    Project updateProject(const User& actor,
                          long long projectId,
                          const std::string& name,
                          int level,
                          const std::string& requestKey = "");
    std::vector<Project> listProjects(const User& actor, bool includeInactive = false);
    Project getProject(const User& actor, long long projectId);

private:
    Database& database_;
    AuditLogger& audit_;
};

// ---------------------------------------------------------------------------
// 预算
// ---------------------------------------------------------------------------
class BudgetService {
public:
    BudgetService(Database& database, AuditLogger& audit);

    Budget submit(const User& actor,
                  long long projectId,
                  const std::string& amount,
                  const std::string& purpose,
                  const std::string& requestKey = "");

    std::vector<Budget> list(const User& actor, const BudgetFilter& filter = {});
    Budget get(const User& actor, long long budgetId);
    std::vector<Budget> pendingPriority(const User& actor);

    Budget approve(const User& actor,
                   long long budgetId,
                   const std::string& comment,
                   const std::string& requestKey = "");
    Budget reject(const User& actor,
                  long long budgetId,
                  const std::string& reason,
                  const std::string& requestKey = "");

    void recalculateExecution(long long budgetId);

private:
    Database& database_;
    AuditLogger& audit_;
};

// ---------------------------------------------------------------------------
// 收支记录
// ---------------------------------------------------------------------------
class RecordService {
public:
    RecordService(Database& database, AuditLogger& audit, BudgetService& budgets);

    Record create(const User& actor,
                  const std::string& category,
                  const std::string& amount,
                  const std::string& occurredAt,
                  const std::string& description,
                  std::optional<long long> budgetId,
                  const std::string& requestKey = "");

    Record update(const User& actor,
                  long long recordId,
                  const std::string& category,
                  const std::string& amount,
                  const std::string& occurredAt,
                  const std::string& description,
                  std::optional<long long> budgetId,
                  const std::string& requestKey = "");

    std::vector<Record> list(const User& actor, const RecordFilter& filter = {});
    Record get(const User& actor, long long recordId);
    long long employeeBalance(const User& actor, long long employeeId);

private:
    Database& database_;
    AuditLogger& audit_;
    BudgetService& budgets_;
};

// ---------------------------------------------------------------------------
// 异常报告
// ---------------------------------------------------------------------------
class ReportService {
public:
    ReportService(Database& database, AuditLogger& audit);

    AnomalyReport create(const User& actor,
                         const std::vector<long long>& recordIds,
                         const std::string& description,
                         const std::string& requestKey = "");
    std::vector<AnomalyReport> list(const User& actor);
    AnomalyReport get(const User& actor, long long reportId);

private:
    Database& database_;
    AuditLogger& audit_;
};

// ---------------------------------------------------------------------------
// 查询与统计
// ---------------------------------------------------------------------------
class AnalyticsService {
public:
    AnalyticsService(Database& database,
                     AuditLogger& audit,
                     RecordService& records,
                     BudgetService& budgets);

    std::vector<Record> queryRecords(const User& actor, const RecordFilter& filter);
    std::vector<Budget> queryBudgets(const User& actor, const BudgetFilter& filter);

    StatsResult stats(const User& actor,
                      const std::string& start,
                      const std::string& end,
                      std::optional<long long> employeeId,
                      std::optional<long long> projectId,
                      const std::string& category,
                      const std::string& groupBy);

    long long companyBalance(const User& actor);
    long long employeeBalance(const User& actor, long long employeeId);

private:
    Database& database_;
    AuditLogger& audit_;
    RecordService& records_;
    BudgetService& budgets_;
};

// ---------------------------------------------------------------------------
// 日志
// ---------------------------------------------------------------------------
class LogService {
public:
    LogService(Database& database, AuditLogger& audit);

    std::vector<OperationLog> list(const User& actor, const LogFilter& filter = {});
    std::vector<std::string> actions(const User& actor);

private:
    Database& database_;
    AuditLogger& audit_;
};

// ---------------------------------------------------------------------------
// 应用容器
// ---------------------------------------------------------------------------
class Application {
public:
    explicit Application(const std::string& databasePath, bool demo = false);

    Database& db() { return db_; }
    AuthService& auth() { return auth_; }
    AdminService& admin() { return admin_; }
    BudgetService& budgets() { return budgets_; }
    RecordService& records() { return records_; }
    ReportService& reports() { return reports_; }
    AnalyticsService& analytics() { return analytics_; }
    LogService& logs() { return logs_; }
    AuditLogger& audit() { return audit_; }

private:
    Database db_;
    AuditLogger audit_;
    AuthService auth_;
    AdminService admin_;
    BudgetService budgets_;
    RecordService records_;
    ReportService reports_;
    AnalyticsService analytics_;
    LogService logs_;
};

// 首次运行时创建默认账户和项目；demo 为 true 时追加演示数据。
void seedDefaults(Application& app, bool demo);

// 内部使用：消费一次请求键，重复键会抛出 DuplicateRequest。
void consumeRequestKey(Database& database,
                       const std::string& key,
                       long long actorId,
                       const std::string& action);

}  // namespace ledger
