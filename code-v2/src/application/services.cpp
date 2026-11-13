#include "ledger/application/services.h"

#include <utility>

namespace ledger::application {

namespace {

template <typename T>
core::Result<T> notImplemented(const std::string& useCase) {
    return core::fail<T>(core::ErrorCode::NotImplemented,
                         useCase + " 尚未实现；框架阶段只提供接口和骨架。");
}

inline core::Status notImplementedStatus(const std::string& useCase) {
    return core::fail(core::ErrorCode::NotImplemented,
                      useCase + " 尚未实现；框架阶段只提供接口和骨架。");
}

}  // namespace

AuditService::AuditService(Clock& clock) : clock_(clock) {}

core::Status AuditService::record(UnitOfWork& unitOfWork,
                                  const std::optional<domain::User>& actor,
                                  std::string action,
                                  std::string objectType,
                                  std::string objectId,
                                  std::string result,
                                  std::string detail,
                                  std::string beforeJson,
                                  std::string afterJson,
                                  std::string actorName,
                                  std::string actorRole) {
    domain::OperationLog log;
    if (actor.has_value()) {
        log.actorId = actor->id;
        log.actorName = actor->fullName;
        log.actorRole = domain::roleToCode(actor->role);
    } else {
        log.actorName = actorName.empty() ? "未知用户" : actorName;
        log.actorRole = actorRole.empty() ? "未知" : actorRole;
    }
    log.action = std::move(action);
    log.objectType = std::move(objectType);
    log.objectId = std::move(objectId);
    log.result = std::move(result);
    log.detail = std::move(detail);
    log.beforeJson = std::move(beforeJson);
    log.afterJson = std::move(afterJson);
    log.createdAt = clock_.now();
    return unitOfWork.logs().append(log);
}

AuthService::AuthService(UnitOfWorkFactory& unitOfWorkFactory,
                         PasswordHasher& passwordHasher,
                         Clock& clock,
                         AuditService& audit)
    : unitOfWorkFactory_(unitOfWorkFactory),
      passwordHasher_(passwordHasher),
      clock_(clock),
      audit_(audit) {}

core::Result<LoginResult> AuthService::login(const LoginRequest& request) {
    (void)request;
    return notImplemented<LoginResult>("登录用例");
}

core::Result<domain::User> AuthService::registerUser(
    const RegisterUserRequest& request) {
    (void)request;
    return notImplemented<domain::User>("注册用户用例");
}

core::Status AuthService::logout(const domain::User& actor) {
    auto unitOfWork = unitOfWorkFactory_.create();
    if (!unitOfWork) {
        return core::Status::failure(unitOfWork.error());
    }
    auto begin = unitOfWork.value()->begin();
    if (!begin) {
        return begin;
    }
    auto audit = audit_.record(*unitOfWork.value(), actor, "登出", "会话",
                               std::to_string(actor.id), "成功", "退出登录");
    if (!audit) {
        unitOfWork.value()->rollback();
        return audit;
    }
    return unitOfWork.value()->commit();
}

AdminService::AdminService(UnitOfWorkFactory& unitOfWorkFactory,
                           PasswordHasher& passwordHasher,
                           Clock& clock,
                           AuditService& audit)
    : unitOfWorkFactory_(unitOfWorkFactory),
      passwordHasher_(passwordHasher),
      clock_(clock),
      audit_(audit) {}

core::Result<std::vector<domain::User>> AdminService::listUsers(
    const domain::User& actor) {
    (void)actor;
    return notImplemented<std::vector<domain::User>>("查询账户用例");
}

core::Result<domain::User> AdminService::createUser(
    const domain::User& actor,
    const CreateUserRequest& request) {
    (void)actor;
    (void)request;
    return notImplemented<domain::User>("创建账户用例");
}

core::Status AdminService::updateUser(const domain::User& actor,
                                      const UpdateUserRequest& request) {
    (void)actor;
    (void)request;
    return notImplementedStatus("修改账户用例");
}

core::Result<std::vector<domain::Project>> AdminService::listProjects(
    const domain::User& actor,
    bool includeInactive) {
    (void)actor;
    (void)includeInactive;
    return notImplemented<std::vector<domain::Project>>("查询项目用例");
}

core::Result<domain::Project> AdminService::createProject(
    const domain::User& actor,
    const CreateProjectRequest& request) {
    (void)actor;
    (void)request;
    return notImplemented<domain::Project>("创建项目用例");
}

core::Status AdminService::updateProject(const domain::User& actor,
                                         const UpdateProjectRequest& request) {
    (void)actor;
    (void)request;
    return notImplementedStatus("修改项目用例");
}

BudgetExecutionService::BudgetExecutionService(Clock& clock) : clock_(clock) {}

core::Status BudgetExecutionService::recalculate(UnitOfWork& unitOfWork,
                                                 domain::BudgetId budgetId) {
    (void)unitOfWork;
    (void)budgetId;
    (void)clock_;
    return notImplementedStatus("预算执行重算");
}

RecordService::RecordService(UnitOfWorkFactory& unitOfWorkFactory,
                             Clock& clock,
                             AuditService& audit,
                             BudgetExecutionService& execution)
    : unitOfWorkFactory_(unitOfWorkFactory),
      clock_(clock),
      audit_(audit),
      execution_(execution) {}

core::Result<RecordSummary> RecordService::createRecord(
    const domain::User& actor,
    const CreateRecordRequest& request) {
    (void)actor;
    (void)request;
    return notImplemented<RecordSummary>("新增收支记录用例");
}

core::Result<RecordSummary> RecordService::updateRecord(
    const domain::User& actor,
    const UpdateRecordRequest& request) {
    (void)actor;
    (void)request;
    return notImplemented<RecordSummary>("修改收支记录用例");
}

core::Result<std::vector<RecordSummary>> RecordService::queryRecords(
    const domain::User& actor,
    const domain::RecordFilter& filter) {
    (void)actor;
    (void)filter;
    return notImplemented<std::vector<RecordSummary>>("查询收支记录用例");
}

core::Result<core::Money> RecordService::employeeBalance(
    const domain::User& actor,
    domain::UserId employeeId) {
    (void)actor;
    (void)employeeId;
    return notImplemented<core::Money>("查询员工余额用例");
}

BudgetService::BudgetService(UnitOfWorkFactory& unitOfWorkFactory,
                             Clock& clock,
                             AuditService& audit,
                             BudgetExecutionService& execution)
    : unitOfWorkFactory_(unitOfWorkFactory),
      clock_(clock),
      audit_(audit),
      execution_(execution) {}

core::Result<BudgetSummary> BudgetService::submitBudget(
    const domain::User& actor,
    const SubmitBudgetRequest& request) {
    (void)actor;
    (void)request;
    return notImplemented<BudgetSummary>("提交预算用例");
}

core::Result<BudgetSummary> BudgetService::reviewBudget(
    const domain::User& actor,
    const ReviewBudgetRequest& request) {
    (void)actor;
    (void)request;
    return notImplemented<BudgetSummary>("审批预算用例");
}

core::Result<std::vector<BudgetSummary>> BudgetService::queryBudgets(
    const domain::User& actor,
    const domain::BudgetFilter& filter) {
    (void)actor;
    (void)filter;
    return notImplemented<std::vector<BudgetSummary>>("查询预算用例");
}

core::Result<std::vector<BudgetSummary>> BudgetService::pendingPriority(
    const domain::User& actor) {
    (void)actor;
    return notImplemented<std::vector<BudgetSummary>>("待审批预算优先级用例");
}

ReportService::ReportService(UnitOfWorkFactory& unitOfWorkFactory,
                             Clock& clock,
                             AuditService& audit)
    : unitOfWorkFactory_(unitOfWorkFactory), clock_(clock), audit_(audit) {}

core::Result<ReportSummary> ReportService::createReport(
    const domain::User& actor,
    const CreateReportRequest& request) {
    (void)actor;
    (void)request;
    return notImplemented<ReportSummary>("提交异常报告用例");
}

core::Result<std::vector<ReportSummary>> ReportService::queryReports(
    const domain::User& actor) {
    (void)actor;
    return notImplemented<std::vector<ReportSummary>>("查询异常报告用例");
}

AnalyticsService::AnalyticsService(UnitOfWorkFactory& unitOfWorkFactory,
                                   Clock& clock,
                                   AuditService& audit)
    : unitOfWorkFactory_(unitOfWorkFactory), clock_(clock), audit_(audit) {}

core::Result<StatsSummary> AnalyticsService::stats(
    const domain::User& actor,
    const StatsRequest& request) {
    (void)actor;
    (void)request;
    return notImplemented<StatsSummary>("统计分析用例");
}

core::Result<core::Money> AnalyticsService::companyBalance(
    const domain::User& actor) {
    (void)actor;
    return notImplemented<core::Money>("公司余额用例");
}

core::Result<core::Money> AnalyticsService::employeeBalance(
    const domain::User& actor,
    domain::UserId employeeId) {
    (void)actor;
    (void)employeeId;
    return notImplemented<core::Money>("员工余额用例");
}

LogService::LogService(UnitOfWorkFactory& unitOfWorkFactory,
                       Clock& clock,
                       AuditService& audit)
    : unitOfWorkFactory_(unitOfWorkFactory), clock_(clock), audit_(audit) {}

core::Result<std::vector<domain::OperationLog>> LogService::queryLogs(
    const domain::User& actor,
    const domain::LogFilter& filter) {
    (void)actor;
    (void)filter;
    return notImplemented<std::vector<domain::OperationLog>>("查询操作日志用例");
}

core::Result<std::vector<std::string>> LogService::listActions(
    const domain::User& actor) {
    (void)actor;
    return notImplemented<std::vector<std::string>>("查询日志操作类型用例");
}

ApplicationServices::ApplicationServices(UnitOfWorkFactory& unitOfWorkFactory,
                                         PasswordHasher& passwordHasher,
                                         Clock& clock)
    : audit_(clock),
      budgetExecution_(clock),
      auth_(unitOfWorkFactory, passwordHasher, clock, audit_),
      admin_(unitOfWorkFactory, passwordHasher, clock, audit_),
      records_(unitOfWorkFactory, clock, audit_, budgetExecution_),
      budgets_(unitOfWorkFactory, clock, audit_, budgetExecution_),
      reports_(unitOfWorkFactory, clock, audit_),
      analytics_(unitOfWorkFactory, clock, audit_),
      logs_(unitOfWorkFactory, clock, audit_) {}

}  // namespace ledger::application
