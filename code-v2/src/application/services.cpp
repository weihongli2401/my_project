#include "ledger/application/services.h"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "ledger/domain/authorization.h"
#include "ledger/domain/budget_state_machine.h"
#include "ledger/domain/validation.h"

namespace ledger::application {

namespace {

std::string trim(std::string value) {
    const auto isSpace = [](unsigned char ch) { return std::isspace(ch) != 0; };
    while (!value.empty() && isSpace(static_cast<unsigned char>(value.front()))) {
        value.erase(value.begin());
    }
    while (!value.empty() && isSpace(static_cast<unsigned char>(value.back()))) {
        value.pop_back();
    }
    return value;
}

std::string escapeJson(const std::string& value) {
    std::ostringstream stream;
    for (unsigned char ch : value) {
        switch (ch) {
            case '"':
                stream << "\\\"";
                break;
            case '\\':
                stream << "\\\\";
                break;
            case '\n':
                stream << "\\n";
                break;
            case '\r':
                stream << "\\r";
                break;
            case '\t':
                stream << "\\t";
                break;
            default:
                if (ch < 0x20) {
                    stream << "\\u" << std::hex << std::setw(4) << std::setfill('0')
                           << static_cast<int>(ch) << std::dec;
                } else {
                    stream << static_cast<char>(ch);
                }
        }
    }
    return stream.str();
}

std::string auditJson(
    std::initializer_list<std::pair<std::string, std::string>> fields) {
    std::ostringstream stream;
    stream << '{';
    bool first = true;
    for (const auto& field : fields) {
        if (!first) {
            stream << ',';
        }
        first = false;
        stream << '"' << escapeJson(field.first) << "\":\""
               << escapeJson(field.second) << '"';
    }
    stream << '}';
    return stream.str();
}

template <typename T, typename Function>
core::Result<T> inTransaction(UnitOfWorkFactory& factory, Function&& body) {
    auto unitOfWork = factory.create();
    if (!unitOfWork) {
        return core::Result<T>::failure(unitOfWork.error());
    }
    auto begin = unitOfWork.value()->begin();
    if (!begin) {
        return core::Result<T>::failure(begin.error());
    }
    auto result = body(*unitOfWork.value());
    if (!result) {
        (void)unitOfWork.value()->rollback();
        return result;
    }
    auto commit = unitOfWork.value()->commit();
    if (!commit) {
        return core::Result<T>::failure(commit.error());
    }
    return result;
}

core::Status require(const domain::User& actor,
                     domain::Permission permission,
                     std::optional<domain::UserId> ownerId = std::nullopt) {
    return domain::AuthorizationPolicy::require(actor, permission, ownerId);
}

core::Result<core::Timestamp> parseTimestamp(const std::string& value,
                                             const std::string& field) {
    auto timestamp = core::Timestamp::parse(value, field);
    if (!timestamp) {
        return core::Result<core::Timestamp>::failure(timestamp.error());
    }
    return timestamp;
}

core::Result<domain::User> requiredUser(UnitOfWork& unitOfWork,
                                        domain::UserId id,
                                        const std::string& field) {
    auto user = unitOfWork.users().findById(id);
    if (!user) {
        return core::Result<domain::User>::failure(user.error());
    }
    if (!user.value().has_value()) {
        return core::fail<domain::User>(core::ErrorCode::NotFound,
                                        field + "不存在。");
    }
    return core::Result<domain::User>::success(user.value().value());
}

core::Result<domain::Project> requiredProject(UnitOfWork& unitOfWork,
                                              domain::ProjectId id) {
    auto project = unitOfWork.projects().findById(id);
    if (!project) {
        return core::Result<domain::Project>::failure(project.error());
    }
    if (!project.value().has_value()) {
        return core::fail<domain::Project>(core::ErrorCode::NotFound,
                                           "项目不存在。");
    }
    return core::Result<domain::Project>::success(project.value().value());
}

std::string recordJson(const domain::Record& record) {
    return auditJson({
        {"owner_id", std::to_string(record.ownerId)},
        {"category", record.category},
        {"amount_cents", std::to_string(record.amount.cents())},
        {"occurred_at", record.occurredAt.toString()},
        {"description", record.description},
        {"budget_id", record.budgetId ? std::to_string(*record.budgetId) : ""},
    });
}

std::string budgetJson(const domain::Budget& budget) {
    return auditJson({
        {"applicant_id", std::to_string(budget.applicantId)},
        {"project_id", std::to_string(budget.projectId)},
        {"amount_cents", std::to_string(budget.amount.cents())},
        {"executed_cents", std::to_string(budget.executed.cents())},
        {"status", domain::budgetStatusToCode(budget.status)},
        {"purpose", budget.purpose},
    });
}

core::Result<RecordSummary> enrichRecord(UnitOfWork& unitOfWork,
                                         const domain::Record& record) {
    RecordSummary summary;
    summary.record = record;

    auto owner = requiredUser(unitOfWork, record.ownerId, "记录所属员工");
    if (!owner) {
        return core::Result<RecordSummary>::failure(owner.error());
    }
    summary.ownerName = owner.value().fullName;

    if (record.budgetId.has_value()) {
        auto budget = unitOfWork.budgets().findById(*record.budgetId);
        if (!budget) {
            return core::Result<RecordSummary>::failure(budget.error());
        }
        if (budget.value().has_value()) {
            summary.budgetStatus = budget.value()->status;
            auto project = unitOfWork.projects().findById(budget.value()->projectId);
            if (!project) {
                return core::Result<RecordSummary>::failure(project.error());
            }
            if (project.value().has_value()) {
                summary.projectName = project.value()->name;
            }
        }
    }
    return core::Result<RecordSummary>::success(std::move(summary));
}

core::Result<BudgetSummary> enrichBudget(UnitOfWork& unitOfWork,
                                         const domain::Budget& budget) {
    BudgetSummary summary;
    summary.budget = budget;

    auto applicant = requiredUser(unitOfWork, budget.applicantId, "预算申请人");
    if (!applicant) {
        return core::Result<BudgetSummary>::failure(applicant.error());
    }
    summary.applicantName = applicant.value().fullName;
    summary.applicantLevel = applicant.value().accountLevel;

    auto project = requiredProject(unitOfWork, budget.projectId);
    if (!project) {
        return core::Result<BudgetSummary>::failure(project.error());
    }
    summary.projectName = project.value().name;
    summary.projectLevel = project.value().level;

    auto approval = unitOfWork.approvals().findByBudgetId(budget.id);
    if (!approval) {
        return core::Result<BudgetSummary>::failure(approval.error());
    }
    if (approval.value().has_value()) {
        auto approver = unitOfWork.users().findById(approval.value()->approverId);
        if (!approver) {
            return core::Result<BudgetSummary>::failure(approver.error());
        }
        if (approver.value().has_value()) {
            summary.approverName = approver.value()->fullName;
        }
    }
    return core::Result<BudgetSummary>::success(std::move(summary));
}

core::Result<ReportSummary> enrichReport(UnitOfWork& unitOfWork,
                                         const domain::AnomalyReport& report) {
    ReportSummary summary;
    summary.report = report;
    auto reporter = requiredUser(unitOfWork, report.reporterId, "报告人");
    if (!reporter) {
        return core::Result<ReportSummary>::failure(reporter.error());
    }
    summary.reporterName = reporter.value().fullName;
    return core::Result<ReportSummary>::success(std::move(summary));
}

core::Status validateBudgetLink(UnitOfWork& unitOfWork,
                                const domain::User& actor,
                                std::optional<domain::BudgetId> budgetId,
                                const core::Money& amount) {
    if (!budgetId.has_value()) {
        return core::ok();
    }
    if (!amount.isNegative()) {
        return core::fail(core::ErrorCode::Validation,
                          "只有负数金额的支出记录可以关联预算。");
    }
    auto budget = unitOfWork.budgets().findById(*budgetId);
    if (!budget) {
        return core::Status::failure(budget.error());
    }
    if (!budget.value().has_value()) {
        return core::fail(core::ErrorCode::NotFound, "预算申请不存在。");
    }
    if (budget.value()->applicantId != actor.id) {
        return core::fail(core::ErrorCode::PermissionDenied,
                          "只能关联本人的预算申请。");
    }
    if (budget.value()->status != domain::BudgetStatus::Approved &&
        budget.value()->status != domain::BudgetStatus::Partial &&
        budget.value()->status != domain::BudgetStatus::Executed) {
        return core::fail(core::ErrorCode::Validation,
                          "只能关联已批准、部分执行或已执行的预算。");
    }
    return core::ok();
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
        log.actorName = actorName.empty() ? "未知用户" : std::move(actorName);
        log.actorRole = actorRole.empty() ? "未知" : std::move(actorRole);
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
    const std::string username = trim(request.username);
    auto unitOfWork = unitOfWorkFactory_.create();
    if (!unitOfWork) {
        return core::Result<LoginResult>::failure(unitOfWork.error());
    }
    auto begin = unitOfWork.value()->begin();
    if (!begin) {
        return core::Result<LoginResult>::failure(begin.error());
    }

    auto credential = unitOfWork.value()->users().findCredentialByUsername(username);
    if (!credential) {
        (void)unitOfWork.value()->rollback();
        return core::Result<LoginResult>::failure(credential.error());
    }
    if (!credential.value().has_value()) {
        auto audit = audit_.record(*unitOfWork.value(), std::nullopt, "登录", "会话",
                                   "", "失败", "用户名不存在", "", "", username,
                                   "未知");
        auto commit = unitOfWork.value()->commit();
        if (!audit) {
            return core::Result<LoginResult>::failure(audit.error());
        }
        if (!commit) {
            return core::Result<LoginResult>::failure(commit.error());
        }
        return core::fail<LoginResult>(core::ErrorCode::Authentication,
                                       "用户名或密码错误。");
    }

    const domain::UserCredential& value = credential.value().value();
    if (!value.user.active) {
        auto audit = audit_.record(*unitOfWork.value(), value.user, "登录", "会话",
                                   std::to_string(value.user.id), "失败", "账户已停用");
        auto commit = unitOfWork.value()->commit();
        if (!audit) {
            return core::Result<LoginResult>::failure(audit.error());
        }
        if (!commit) {
            return core::Result<LoginResult>::failure(commit.error());
        }
        return core::fail<LoginResult>(core::ErrorCode::Authentication,
                                       "该账户已停用。");
    }
    if (!passwordHasher_.verify(request.password, value.password)) {
        auto audit = audit_.record(*unitOfWork.value(), value.user, "登录", "会话",
                                   std::to_string(value.user.id), "失败", "密码错误");
        auto commit = unitOfWork.value()->commit();
        if (!audit) {
            return core::Result<LoginResult>::failure(audit.error());
        }
        if (!commit) {
            return core::Result<LoginResult>::failure(commit.error());
        }
        return core::fail<LoginResult>(core::ErrorCode::Authentication,
                                       "用户名或密码错误。");
    }

    auto audit = audit_.record(*unitOfWork.value(), value.user, "登录", "会话",
                               std::to_string(value.user.id), "成功",
                               value.user.fullName + " 登录系统");
    if (!audit) {
        (void)unitOfWork.value()->rollback();
        return core::Result<LoginResult>::failure(audit.error());
    }
    auto commit = unitOfWork.value()->commit();
    if (!commit) {
        return core::Result<LoginResult>::failure(commit.error());
    }
    return core::Result<LoginResult>::success(LoginResult{value.user});
}

core::Result<domain::User> AuthService::registerUser(
    const RegisterUserRequest& request) {
    auto username = domain::normalizeUsername(request.username);
    if (!username) {
        return core::Result<domain::User>::failure(username.error());
    }
    auto password = domain::validatePassword(request.password);
    if (!password) {
        return core::Result<domain::User>::failure(password.error());
    }
    if (request.role != domain::Role::Employee) {
        return core::fail<domain::User>(
            core::ErrorCode::PermissionDenied,
            "公开注册只允许创建员工账户；老板和财务账户请由老板创建。");
    }

    return inTransaction<domain::User>(
        unitOfWorkFactory_,
        [&](UnitOfWork& unitOfWork) -> core::Result<domain::User> {
            auto existing = unitOfWork.users().findCredentialByUsername(username.value());
            if (!existing) {
                return core::Result<domain::User>::failure(existing.error());
            }
            if (existing.value().has_value()) {
                return core::fail<domain::User>(core::ErrorCode::Conflict,
                                                "该用户名已经存在。");
            }

            auto hash = passwordHasher_.hash(password.value());
            if (!hash) {
                return core::Result<domain::User>::failure(hash.error());
            }
            domain::User user;
            user.username = username.value();
            user.fullName = username.value();
            user.role = request.role;
            user.accountLevel = domain::defaultAccountLevel(request.role);
            user.active = true;
            user.createdAt = clock_.now();

            auto created = unitOfWork.users().create(user, hash.value());
            if (!created) {
                return core::Result<domain::User>::failure(created.error());
            }
            auto audit = audit_.record(
                unitOfWork, std::nullopt, "注册账户", "用户",
                std::to_string(created.value().id), "成功",
                "注册" + domain::roleLabel(request.role) + "账户 " + username.value(),
                "", auditJson({{"username", username.value()},
                               {"role", domain::roleToCode(request.role)},
                               {"account_level",
                                std::to_string(user.accountLevel)}}),
                username.value(), domain::roleToCode(request.role));
            if (!audit) {
                return core::Result<domain::User>::failure(audit.error());
            }
            return created;
        });
}

core::Status AuthService::logout(const domain::User& actor) {
    return inTransaction<core::Unit>(
        unitOfWorkFactory_,
        [&](UnitOfWork& unitOfWork) -> core::Status {
            return audit_.record(unitOfWork, actor, "登出", "会话",
                                 std::to_string(actor.id), "成功", "退出登录");
        });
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
    auto permission = require(actor, domain::Permission::ManageAccounts);
    if (!permission) {
        return core::Result<std::vector<domain::User>>::failure(permission.error());
    }
    return inTransaction<std::vector<domain::User>>(
        unitOfWorkFactory_,
        [&](UnitOfWork& unitOfWork) -> core::Result<std::vector<domain::User>> {
            auto users = unitOfWork.users().list();
            if (!users) {
                return core::Result<std::vector<domain::User>>::failure(users.error());
            }
            auto audit = audit_.record(unitOfWork, actor, "查询账户", "用户", "",
                                       "成功", "查询到 " +
                                                   std::to_string(users.value().size()) +
                                                   " 个账户");
            if (!audit) {
                return core::Result<std::vector<domain::User>>::failure(audit.error());
            }
            return users;
        });
}

core::Result<std::vector<domain::User>> AdminService::listEmployees(
    const domain::User& actor) {
    auto permission = require(actor, domain::Permission::ViewAllRecords);
    if (!permission) {
        return core::Result<std::vector<domain::User>>::failure(permission.error());
    }
    return inTransaction<std::vector<domain::User>>(
        unitOfWorkFactory_,
        [&](UnitOfWork& unitOfWork) -> core::Result<std::vector<domain::User>> {
            auto users = unitOfWork.users().list();
            if (!users) {
                return core::Result<std::vector<domain::User>>::failure(users.error());
            }
            std::vector<domain::User> employees;
            for (const auto& user : users.value()) {
                if (user.role == domain::Role::Employee) {
                    employees.push_back(user);
                }
            }
            auto audit = audit_.record(unitOfWork, actor, "查询员工列表", "用户",
                                       "", "成功",
                                       "查询到 " +
                                           std::to_string(employees.size()) +
                                           " 名员工");
            if (!audit) {
                return core::Result<std::vector<domain::User>>::failure(
                    audit.error());
            }
            return core::Result<std::vector<domain::User>>::success(
                std::move(employees));
        });
}

core::Result<domain::User> AdminService::createUser(
    const domain::User& actor,
    const CreateUserRequest& request) {
    auto permission = require(actor, domain::Permission::ManageAccounts);
    if (!permission) {
        return core::Result<domain::User>::failure(permission.error());
    }
    auto username = domain::normalizeUsername(request.username);
    if (!username) {
        return core::Result<domain::User>::failure(username.error());
    }
    auto password = domain::validatePassword(request.password);
    if (!password) {
        return core::Result<domain::User>::failure(password.error());
    }
    auto fullName = domain::normalizeText(request.fullName, "姓名", 40);
    if (!fullName) {
        return core::Result<domain::User>::failure(fullName.error());
    }
    auto level = domain::validateAccountLevel(request.accountLevel);
    if (!level) {
        return core::Result<domain::User>::failure(level.error());
    }

    return inTransaction<domain::User>(
        unitOfWorkFactory_,
        [&](UnitOfWork& unitOfWork) -> core::Result<domain::User> {
            auto existing = unitOfWork.users().findCredentialByUsername(username.value());
            if (!existing) {
                return core::Result<domain::User>::failure(existing.error());
            }
            if (existing.value().has_value()) {
                return core::fail<domain::User>(core::ErrorCode::Conflict,
                                                "该用户名已经存在。");
            }
            auto hash = passwordHasher_.hash(password.value());
            if (!hash) {
                return core::Result<domain::User>::failure(hash.error());
            }
            domain::User user;
            user.username = username.value();
            user.fullName = fullName.value();
            user.role = request.role;
            user.accountLevel = level.value();
            user.active = true;
            user.createdAt = clock_.now();
            auto created = unitOfWork.users().create(user, hash.value());
            if (!created) {
                return core::Result<domain::User>::failure(created.error());
            }
            auto audit = audit_.record(
                unitOfWork, actor, "创建账户", "用户",
                std::to_string(created.value().id), "成功",
                "创建" + domain::roleLabel(request.role) + "账户 " + username.value(),
                "", auditJson({{"username", username.value()},
                               {"full_name", fullName.value()},
                               {"role", domain::roleToCode(request.role)},
                               {"account_level", std::to_string(level.value())}}));
            if (!audit) {
                return core::Result<domain::User>::failure(audit.error());
            }
            return created;
        });
}

core::Status AdminService::updateUser(const domain::User& actor,
                                      const UpdateUserRequest& request) {
    auto permission = require(actor, domain::Permission::ManageAccounts);
    if (!permission) {
        return permission;
    }
    auto fullName = domain::normalizeText(request.fullName, "姓名", 40);
    if (!fullName) {
        return core::Status::failure(fullName.error());
    }
    auto level = domain::validateAccountLevel(request.accountLevel);
    if (!level) {
        return core::Status::failure(level.error());
    }
    if (request.userId == actor.id &&
        (request.role != domain::Role::Boss || !request.active)) {
        return core::fail(core::ErrorCode::Validation,
                          "不能取消自己的老板权限或停用自己的账户。");
    }

    return inTransaction<core::Unit>(
        unitOfWorkFactory_,
        [&](UnitOfWork& unitOfWork) -> core::Status {
            auto target = requiredUser(unitOfWork, request.userId, "账户");
            if (!target) {
                return core::Status::failure(target.error());
            }
            domain::User before = target.value();
            before.fullName = fullName.value();
            before.role = request.role;
            before.accountLevel = level.value();
            before.active = request.active;
            auto update = unitOfWork.users().update(before);
            if (!update) {
                return update;
            }
            if (!request.newPassword.empty()) {
                auto password = domain::validatePassword(request.newPassword);
                if (!password) {
                    return core::Status::failure(password.error());
                }
                auto hash = passwordHasher_.hash(password.value());
                if (!hash) {
                    return core::Status::failure(hash.error());
                }
                auto passwordUpdate =
                    unitOfWork.users().updatePassword(request.userId, hash.value());
                if (!passwordUpdate) {
                    return passwordUpdate;
                }
            }
            const auto beforeJson = auditJson(
                {{"full_name", target.value().fullName},
                 {"role", domain::roleToCode(target.value().role)},
                 {"account_level", std::to_string(target.value().accountLevel)},
                 {"active", target.value().active ? "1" : "0"}});
            const auto afterJson = auditJson(
                {{"full_name", before.fullName},
                 {"role", domain::roleToCode(before.role)},
                 {"account_level", std::to_string(before.accountLevel)},
                 {"active", before.active ? "1" : "0"},
                 {"password_changed", request.newPassword.empty() ? "0" : "1"}});
            return audit_.record(unitOfWork, actor, "修改账户", "用户",
                                 std::to_string(request.userId), "成功",
                                 "修改账户 " + target.value().username, beforeJson,
                                 afterJson);
        });
}

core::Result<std::vector<domain::Project>> AdminService::listProjects(
    const domain::User& actor,
    bool includeInactive) {
    if (!actor.active) {
        return core::fail<std::vector<domain::Project>>(
            core::ErrorCode::PermissionDenied, "请先登录。");
    }
    if (includeInactive && !domain::isStaff(actor.role)) {
        return core::fail<std::vector<domain::Project>>(
            core::ErrorCode::PermissionDenied, "只有老板或财务可以查看停用项目。");
    }
    return inTransaction<std::vector<domain::Project>>(
        unitOfWorkFactory_,
        [&](UnitOfWork& unitOfWork) -> core::Result<std::vector<domain::Project>> {
            auto projects = unitOfWork.projects().list(includeInactive);
            if (!projects) {
                return core::Result<std::vector<domain::Project>>::failure(
                    projects.error());
            }
            auto audit = audit_.record(unitOfWork, actor, "查询项目", "项目", "",
                                       "成功", "查询到 " +
                                                   std::to_string(projects.value().size()) +
                                                   " 个项目");
            if (!audit) {
                return core::Result<std::vector<domain::Project>>::failure(
                    audit.error());
            }
            return projects;
        });
}

core::Result<domain::Project> AdminService::createProject(
    const domain::User& actor,
    const CreateProjectRequest& request) {
    auto permission = require(actor, domain::Permission::ManageProjects);
    if (!permission) {
        return core::Result<domain::Project>::failure(permission.error());
    }
    auto code = domain::normalizeProjectCode(request.code);
    if (!code) {
        return core::Result<domain::Project>::failure(code.error());
    }
    auto name = domain::normalizeText(request.name, "项目名称", 60);
    if (!name) {
        return core::Result<domain::Project>::failure(name.error());
    }
    auto level = domain::validateAccountLevel(request.level);
    if (!level) {
        return core::Result<domain::Project>::failure(level.error());
    }
    return inTransaction<domain::Project>(
        unitOfWorkFactory_,
        [&](UnitOfWork& unitOfWork) -> core::Result<domain::Project> {
            auto existing = unitOfWork.projects().list(true);
            if (!existing) {
                return core::Result<domain::Project>::failure(existing.error());
            }
            for (const auto& project : existing.value()) {
                if (project.code == code.value()) {
                    return core::fail<domain::Project>(core::ErrorCode::Conflict,
                                                       "该项目编号已经存在。");
                }
            }
            domain::Project project;
            project.code = code.value();
            project.name = name.value();
            project.level = level.value();
            project.active = true;
            project.createdAt = clock_.now();
            auto created = unitOfWork.projects().create(project);
            if (!created) {
                return core::Result<domain::Project>::failure(created.error());
            }
            auto audit = audit_.record(
                unitOfWork, actor, "创建项目", "项目",
                std::to_string(created.value().id), "成功",
                "创建项目 " + project.code + " " + project.name, "",
                auditJson({{"code", project.code},
                           {"name", project.name},
                           {"level", std::to_string(project.level)}}));
            if (!audit) {
                return core::Result<domain::Project>::failure(audit.error());
            }
            return created;
        });
}

core::Status AdminService::updateProject(const domain::User& actor,
                                         const UpdateProjectRequest& request) {
    auto permission = require(actor, domain::Permission::ManageProjects);
    if (!permission) {
        return permission;
    }
    auto name = domain::normalizeText(request.name, "项目名称", 60);
    if (!name) {
        return core::Status::failure(name.error());
    }
    auto level = domain::validateAccountLevel(request.level);
    if (!level) {
        return core::Status::failure(level.error());
    }
    return inTransaction<core::Unit>(
        unitOfWorkFactory_,
        [&](UnitOfWork& unitOfWork) -> core::Status {
            auto project = requiredProject(unitOfWork, request.projectId);
            if (!project) {
                return core::Status::failure(project.error());
            }
            domain::Project before = project.value();
            before.name = name.value();
            before.level = level.value();
            auto update = unitOfWork.projects().update(before);
            if (!update) {
                return update;
            }
            return audit_.record(
                unitOfWork, actor, "修改项目", "项目",
                std::to_string(request.projectId), "成功",
                "修改项目 " + project.value().code,
                auditJson({{"name", project.value().name},
                           {"level", std::to_string(project.value().level)}}),
                auditJson({{"name", before.name},
                           {"level", std::to_string(before.level)}}));
        });
}

BudgetExecutionService::BudgetExecutionService(Clock& clock) : clock_(clock) {}

core::Status BudgetExecutionService::recalculate(UnitOfWork& unitOfWork,
                                                 domain::BudgetId budgetId) {
    auto budget = unitOfWork.budgets().findById(budgetId);
    if (!budget) {
        return core::Status::failure(budget.error());
    }
    if (!budget.value().has_value()) {
        return core::fail(core::ErrorCode::NotFound, "预算申请不存在。");
    }
    domain::Budget value = budget.value().value();
    if (value.status != domain::BudgetStatus::Approved &&
        value.status != domain::BudgetStatus::Partial &&
        value.status != domain::BudgetStatus::Executed) {
        return core::ok();
    }
    auto executed = unitOfWork.budgets().sumExecuted(budgetId);
    if (!executed) {
        return core::Status::failure(executed.error());
    }
    value.executed = executed.value();
    auto status = domain::BudgetStateMachine::fromExecution(value);
    if (!status) {
        return core::Status::failure(status.error());
    }
    value.status = status.value();
    value.updatedAt = clock_.now();
    return unitOfWork.budgets().update(value);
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
    auto permission = require(actor, domain::Permission::CreateRecord);
    if (!permission) {
        return core::Result<RecordSummary>::failure(permission.error());
    }
    auto category = domain::normalizeCategory(request.category);
    if (!category) {
        return core::Result<RecordSummary>::failure(category.error());
    }
    auto amount = core::Money::parse(request.amountText, "金额");
    if (!amount) {
        return core::Result<RecordSummary>::failure(amount.error());
    }
    auto occurred = parseTimestamp(request.occurredAtText, "发生时间");
    if (!occurred) {
        return core::Result<RecordSummary>::failure(occurred.error());
    }
    auto description =
        domain::normalizeText(request.description, "说明", 200, false);
    if (!description) {
        return core::Result<RecordSummary>::failure(description.error());
    }

    return inTransaction<RecordSummary>(
        unitOfWorkFactory_,
        [&](UnitOfWork& unitOfWork) -> core::Result<RecordSummary> {
            auto link = validateBudgetLink(unitOfWork, actor, request.budgetId,
                                           amount.value());
            if (!link) {
                return core::Result<RecordSummary>::failure(link.error());
            }
            domain::Record record;
            record.ownerId = actor.id;
            record.category = category.value();
            record.amount = amount.value();
            record.occurredAt = occurred.value();
            record.description = description.value();
            record.budgetId = request.budgetId;
            record.createdAt = clock_.now();
            record.updatedAt = record.createdAt;
            auto created = unitOfWork.records().create(record);
            if (!created) {
                return core::Result<RecordSummary>::failure(created.error());
            }
            if (record.budgetId.has_value()) {
                auto recalc = execution_.recalculate(unitOfWork, *record.budgetId);
                if (!recalc) {
                    return core::Result<RecordSummary>::failure(recalc.error());
                }
            }
            auto audit = audit_.record(
                unitOfWork, actor, "新增收支记录", "收支记录",
                std::to_string(created.value().id), "成功",
                "新增" + std::string(record.amount.isNegative() ? "支出" : "收入") +
                    "记录 " + record.amount.format(),
                "", recordJson(created.value()));
            if (!audit) {
                return core::Result<RecordSummary>::failure(audit.error());
            }
            return enrichRecord(unitOfWork, created.value());
        });
}

core::Result<RecordSummary> RecordService::updateRecord(
    const domain::User& actor,
    const UpdateRecordRequest& request) {
    auto permission = require(actor, domain::Permission::UpdateOwnRecord, actor.id);
    if (!permission) {
        return core::Result<RecordSummary>::failure(permission.error());
    }
    auto category = domain::normalizeCategory(request.category);
    if (!category) {
        return core::Result<RecordSummary>::failure(category.error());
    }
    auto amount = core::Money::parse(request.amountText, "金额");
    if (!amount) {
        return core::Result<RecordSummary>::failure(amount.error());
    }
    auto occurred = parseTimestamp(request.occurredAtText, "发生时间");
    if (!occurred) {
        return core::Result<RecordSummary>::failure(occurred.error());
    }
    auto description =
        domain::normalizeText(request.description, "说明", 200, false);
    if (!description) {
        return core::Result<RecordSummary>::failure(description.error());
    }

    return inTransaction<RecordSummary>(
        unitOfWorkFactory_,
        [&](UnitOfWork& unitOfWork) -> core::Result<RecordSummary> {
            auto existing = unitOfWork.records().findById(request.recordId);
            if (!existing) {
                return core::Result<RecordSummary>::failure(existing.error());
            }
            if (!existing.value().has_value()) {
                return core::fail<RecordSummary>(core::ErrorCode::NotFound,
                                                 "收支记录不存在。");
            }
            domain::Record before = existing.value().value();
            if (before.ownerId != actor.id) {
                return core::fail<RecordSummary>(core::ErrorCode::PermissionDenied,
                                                 "只能修改自己的收支记录。");
            }
            auto beforeBudget = before.budgetId;
            auto link = validateBudgetLink(unitOfWork, actor, request.budgetId,
                                           amount.value());
            if (!link) {
                return core::Result<RecordSummary>::failure(link.error());
            }
            before.category = category.value();
            before.amount = amount.value();
            before.occurredAt = occurred.value();
            before.description = description.value();
            before.budgetId = request.budgetId;
            before.updatedAt = clock_.now();
            auto update = unitOfWork.records().update(before);
            if (!update) {
                return core::Result<RecordSummary>::failure(update.error());
            }
            if (beforeBudget.has_value()) {
                auto recalc = execution_.recalculate(unitOfWork, *beforeBudget);
                if (!recalc) {
                    return core::Result<RecordSummary>::failure(recalc.error());
                }
            }
            if (before.budgetId.has_value() &&
                (!beforeBudget.has_value() || *beforeBudget != *before.budgetId)) {
                auto recalc = execution_.recalculate(unitOfWork, *before.budgetId);
                if (!recalc) {
                    return core::Result<RecordSummary>::failure(recalc.error());
                }
            }
            auto audit = audit_.record(
                unitOfWork, actor, "修改收支记录", "收支记录",
                std::to_string(request.recordId), "成功",
                "修改收支记录 " + std::to_string(request.recordId),
                recordJson(existing.value().value()), recordJson(before));
            if (!audit) {
                return core::Result<RecordSummary>::failure(audit.error());
            }
            return enrichRecord(unitOfWork, before);
        });
}

core::Result<std::vector<RecordSummary>> RecordService::queryRecords(
    const domain::User& actor,
    const domain::RecordFilter& filter) {
    domain::RecordFilter effective = filter;
    auto range = core::parseTimeRange(filter.start, filter.end);
    if (!range) {
        return core::Result<std::vector<RecordSummary>>::failure(range.error());
    }
    effective.start = range.value().start;
    effective.end = range.value().end;
    if (actor.role == domain::Role::Employee) {
        auto permission = require(actor, domain::Permission::ViewOwnRecords, actor.id);
        if (!permission) {
            return core::Result<std::vector<RecordSummary>>::failure(
                permission.error());
        }
        effective.employeeId = actor.id;
    } else {
        auto permission = require(actor, domain::Permission::ViewAllRecords);
        if (!permission) {
            return core::Result<std::vector<RecordSummary>>::failure(
                permission.error());
        }
    }

    return inTransaction<std::vector<RecordSummary>>(
        unitOfWorkFactory_,
        [&](UnitOfWork& unitOfWork) -> core::Result<std::vector<RecordSummary>> {
            auto records = unitOfWork.records().list(effective);
            if (!records) {
                return core::Result<std::vector<RecordSummary>>::failure(
                    records.error());
            }
            std::vector<RecordSummary> summaries;
            for (const auto& record : records.value()) {
                auto summary = enrichRecord(unitOfWork, record);
                if (!summary) {
                    return core::Result<std::vector<RecordSummary>>::failure(
                        summary.error());
                }
                summaries.push_back(std::move(summary.value()));
            }
            auto audit = audit_.record(unitOfWork, actor, "查询收支记录",
                                       "收支记录", "", "成功",
                                       "查询到 " +
                                           std::to_string(summaries.size()) + " 条记录");
            if (!audit) {
                return core::Result<std::vector<RecordSummary>>::failure(
                    audit.error());
            }
            return core::Result<std::vector<RecordSummary>>::success(
                std::move(summaries));
        });
}

core::Result<core::Money> RecordService::employeeBalance(
    const domain::User& actor,
    domain::UserId employeeId) {
    if (actor.role == domain::Role::Employee && actor.id != employeeId) {
        return core::fail<core::Money>(core::ErrorCode::PermissionDenied,
                                       "员工只能查看自己的余额。");
    }
    auto permission = require(actor, actor.role == domain::Role::Employee
                                         ? domain::Permission::ViewOwnRecords
                                         : domain::Permission::ViewAllRecords,
                              employeeId);
    if (!permission) {
        return core::Result<core::Money>::failure(permission.error());
    }
    return inTransaction<core::Money>(
        unitOfWorkFactory_,
        [&](UnitOfWork& unitOfWork) -> core::Result<core::Money> {
            auto balance = unitOfWork.records().sumByOwner(employeeId);
            if (!balance) {
                return core::Result<core::Money>::failure(balance.error());
            }
            auto audit = audit_.record(unitOfWork, actor, "查看余额", "账本",
                                       std::to_string(employeeId), "成功",
                                       "余额 " + balance.value().format());
            if (!audit) {
                return core::Result<core::Money>::failure(audit.error());
            }
            return balance;
        });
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
    auto permission = require(actor, domain::Permission::SubmitBudget);
    if (!permission) {
        return core::Result<BudgetSummary>::failure(permission.error());
    }
    auto amount = core::Money::parse(request.amountText, "申请金额");
    if (!amount) {
        return core::Result<BudgetSummary>::failure(amount.error());
    }
    if (!amount.value().isPositive()) {
        return core::fail<BudgetSummary>(core::ErrorCode::Validation,
                                         "预算申请金额必须大于 0。");
    }
    auto purpose = domain::normalizeText(request.purpose, "用途说明", 200);
    if (!purpose) {
        return core::Result<BudgetSummary>::failure(purpose.error());
    }

    return inTransaction<BudgetSummary>(
        unitOfWorkFactory_,
        [&](UnitOfWork& unitOfWork) -> core::Result<BudgetSummary> {
            auto project = requiredProject(unitOfWork, request.projectId);
            if (!project) {
                return core::Result<BudgetSummary>::failure(project.error());
            }
            if (!project.value().active) {
                return core::fail<BudgetSummary>(core::ErrorCode::Validation,
                                                 "项目已停用。");
            }
            domain::Budget budget;
            budget.applicantId = actor.id;
            budget.projectId = request.projectId;
            budget.amount = amount.value();
            budget.executed = core::Money::fromCents(0);
            budget.purpose = purpose.value();
            budget.status = domain::BudgetStatus::Pending;
            budget.submittedAt = clock_.now();
            budget.createdAt = budget.submittedAt;
            budget.updatedAt = budget.submittedAt;
            auto created = unitOfWork.budgets().create(budget);
            if (!created) {
                return core::Result<BudgetSummary>::failure(created.error());
            }
            auto audit = audit_.record(
                unitOfWork, actor, "提交预算", "预算申请",
                std::to_string(created.value().id), "成功",
                "提交预算申请 " + amount.value().format(), "",
                budgetJson(created.value()));
            if (!audit) {
                return core::Result<BudgetSummary>::failure(audit.error());
            }
            return enrichBudget(unitOfWork, created.value());
        });
}

core::Result<BudgetSummary> BudgetService::reviewBudget(
    const domain::User& actor,
    const ReviewBudgetRequest& request) {
    auto permission = require(actor, domain::Permission::ReviewBudget);
    if (!permission) {
        return core::Result<BudgetSummary>::failure(permission.error());
    }
    const std::string reason = trim(request.reason);
    if (request.decision == domain::ApprovalDecision::Rejected && reason.empty()) {
        return core::fail<BudgetSummary>(core::ErrorCode::Validation,
                                         "拒绝理由不能为空。");
    }

    return inTransaction<BudgetSummary>(
        unitOfWorkFactory_,
        [&](UnitOfWork& unitOfWork) -> core::Result<BudgetSummary> {
            auto budget = unitOfWork.budgets().findById(request.budgetId);
            if (!budget) {
                return core::Result<BudgetSummary>::failure(budget.error());
            }
            if (!budget.value().has_value()) {
                return core::fail<BudgetSummary>(core::ErrorCode::NotFound,
                                                 "预算申请不存在。");
            }
            domain::Budget value = budget.value().value();
            if (value.status != domain::BudgetStatus::Pending) {
                return core::fail<BudgetSummary>(
                    core::ErrorCode::Conflict,
                    "该预算已经不处于待审批状态，不能重复审批。");
            }
            auto status = request.decision == domain::ApprovalDecision::Approved
                              ? domain::BudgetStateMachine::approve(value.status)
                              : domain::BudgetStateMachine::reject(value.status);
            if (!status) {
                return core::Result<BudgetSummary>::failure(status.error());
            }
            value.status = status.value();
            value.updatedAt = clock_.now();
            auto update = unitOfWork.budgets().update(value);
            if (!update) {
                return core::Result<BudgetSummary>::failure(update.error());
            }
            domain::Approval approval;
            approval.budgetId = value.id;
            approval.approverId = actor.id;
            approval.decision = request.decision;
            approval.reason = reason;
            approval.decidedAt = clock_.now();
            auto createdApproval = unitOfWork.approvals().create(approval);
            if (!createdApproval) {
                return core::Result<BudgetSummary>::failure(
                    createdApproval.error());
            }
            auto audit = audit_.record(
                unitOfWork, actor,
                request.decision == domain::ApprovalDecision::Approved ? "批准预算"
                                                                       : "拒绝预算",
                "预算申请", std::to_string(value.id), "成功",
                std::string(request.decision == domain::ApprovalDecision::Approved
                                ? "批准预算申请 "
                                : "拒绝预算申请 ") +
                    std::to_string(value.id),
                budgetJson(budget.value().value()), budgetJson(value));
            if (!audit) {
                return core::Result<BudgetSummary>::failure(audit.error());
            }
            return enrichBudget(unitOfWork, value);
        });
}

core::Result<std::vector<BudgetSummary>> BudgetService::queryBudgets(
    const domain::User& actor,
    const domain::BudgetFilter& filter) {
    domain::BudgetFilter effective = filter;
    auto range = core::parseTimeRange(filter.start, filter.end);
    if (!range) {
        return core::Result<std::vector<BudgetSummary>>::failure(range.error());
    }
    effective.start = range.value().start;
    effective.end = range.value().end;
    if (actor.role == domain::Role::Employee) {
        auto permission = require(actor, domain::Permission::ViewOwnBudgets, actor.id);
        if (!permission) {
            return core::Result<std::vector<BudgetSummary>>::failure(
                permission.error());
        }
        effective.applicantId = actor.id;
    } else {
        auto permission = require(actor, domain::Permission::ViewAllBudgets);
        if (!permission) {
            return core::Result<std::vector<BudgetSummary>>::failure(
                permission.error());
        }
    }

    return inTransaction<std::vector<BudgetSummary>>(
        unitOfWorkFactory_,
        [&](UnitOfWork& unitOfWork) -> core::Result<std::vector<BudgetSummary>> {
            auto budgets = unitOfWork.budgets().list(effective);
            if (!budgets) {
                return core::Result<std::vector<BudgetSummary>>::failure(
                    budgets.error());
            }
            std::vector<BudgetSummary> summaries;
            for (const auto& budget : budgets.value()) {
                auto summary = enrichBudget(unitOfWork, budget);
                if (!summary) {
                    return core::Result<std::vector<BudgetSummary>>::failure(
                        summary.error());
                }
                summaries.push_back(std::move(summary.value()));
            }
            auto audit = audit_.record(unitOfWork, actor, "查询预算", "预算申请", "",
                                       "成功", "查询到 " +
                                                   std::to_string(summaries.size()) +
                                                   " 条预算");
            if (!audit) {
                return core::Result<std::vector<BudgetSummary>>::failure(
                    audit.error());
            }
            return core::Result<std::vector<BudgetSummary>>::success(
                std::move(summaries));
        });
}

core::Result<std::vector<BudgetSummary>> BudgetService::pendingPriority(
    const domain::User& actor) {
    auto permission = require(actor, domain::Permission::ReviewBudget);
    if (!permission) {
        return core::Result<std::vector<BudgetSummary>>::failure(permission.error());
    }
    domain::BudgetFilter filter;
    filter.status = domain::BudgetStatus::Pending;
    filter.limit = 5000;

    auto result = inTransaction<std::vector<BudgetSummary>>(
        unitOfWorkFactory_,
        [&](UnitOfWork& unitOfWork) -> core::Result<std::vector<BudgetSummary>> {
            auto budgets = unitOfWork.budgets().list(filter);
            if (!budgets) {
                return core::Result<std::vector<BudgetSummary>>::failure(
                    budgets.error());
            }
            std::vector<BudgetSummary> summaries;
            for (const auto& budget : budgets.value()) {
                auto summary = enrichBudget(unitOfWork, budget);
                if (!summary) {
                    return core::Result<std::vector<BudgetSummary>>::failure(
                        summary.error());
                }
                summaries.push_back(std::move(summary.value()));
            }
            std::sort(summaries.begin(), summaries.end(),
                      [](const BudgetSummary& left, const BudgetSummary& right) {
                          const int leftScore =
                              left.applicantLevel + left.projectLevel;
                          const int rightScore =
                              right.applicantLevel + right.projectLevel;
                          if (leftScore != rightScore) {
                              return leftScore > rightScore;
                          }
                          if (left.applicantLevel != right.applicantLevel) {
                              return left.applicantLevel > right.applicantLevel;
                          }
                          if (left.projectLevel != right.projectLevel) {
                              return left.projectLevel > right.projectLevel;
                          }
                          if (left.budget.submittedAt != right.budget.submittedAt) {
                              return left.budget.submittedAt <
                                     right.budget.submittedAt;
                          }
                          return left.budget.id < right.budget.id;
                      });
            auto audit = audit_.record(unitOfWork, actor, "查看待审批预算",
                                       "预算申请", "", "成功",
                                       "按优先级查看 " +
                                           std::to_string(summaries.size()) +
                                           " 条待审批预算");
            if (!audit) {
                return core::Result<std::vector<BudgetSummary>>::failure(
                    audit.error());
            }
            return core::Result<std::vector<BudgetSummary>>::success(
                std::move(summaries));
        });
    return result;
}

ReportService::ReportService(UnitOfWorkFactory& unitOfWorkFactory,
                             Clock& clock,
                             AuditService& audit)
    : unitOfWorkFactory_(unitOfWorkFactory), clock_(clock), audit_(audit) {}

core::Result<ReportSummary> ReportService::createReport(
    const domain::User& actor,
    const CreateReportRequest& request) {
    auto permission = require(actor, domain::Permission::CreateAnomalyReport);
    if (!permission) {
        return core::Result<ReportSummary>::failure(permission.error());
    }
    auto description =
        domain::normalizeText(request.description, "异常描述", 500);
    if (!description) {
        return core::Result<ReportSummary>::failure(description.error());
    }
    if (request.recordIds.empty()) {
        return core::fail<ReportSummary>(core::ErrorCode::Validation,
                                         "请至少关联一条记录。");
    }
    std::vector<domain::RecordId> ids = request.recordIds;
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());

    return inTransaction<ReportSummary>(
        unitOfWorkFactory_,
        [&](UnitOfWork& unitOfWork) -> core::Result<ReportSummary> {
            for (auto id : ids) {
                auto record = unitOfWork.records().findById(id);
                if (!record) {
                    return core::Result<ReportSummary>::failure(record.error());
                }
                if (!record.value().has_value()) {
                    return core::fail<ReportSummary>(core::ErrorCode::NotFound,
                                                     "关联的记录不存在：" +
                                                         std::to_string(id));
                }
            }
            auto duplicate = unitOfWork.reports().existsDuplicate(
                actor.id, ids, description.value());
            if (!duplicate) {
                return core::Result<ReportSummary>::failure(duplicate.error());
            }
            if (duplicate.value()) {
                return core::fail<ReportSummary>(core::ErrorCode::DuplicateRequest,
                                                 "相同的异常报告已经提交过。");
            }
            domain::AnomalyReport report;
            report.reporterId = actor.id;
            report.recordIds = ids;
            report.description = description.value();
            report.createdAt = clock_.now();
            auto created = unitOfWork.reports().create(report);
            if (!created) {
                return core::Result<ReportSummary>::failure(created.error());
            }
            auto audit = audit_.record(
                unitOfWork, actor, "提交异常报告", "异常报告",
                std::to_string(created.value().id), "成功", description.value());
            if (!audit) {
                return core::Result<ReportSummary>::failure(audit.error());
            }
            return enrichReport(unitOfWork, created.value());
        });
}

core::Result<std::vector<ReportSummary>> ReportService::queryReports(
    const domain::User& actor) {
    std::optional<domain::UserId> reporterId;
    if (actor.role == domain::Role::Boss) {
        auto permission = require(actor, domain::Permission::ViewAllAnomalyReports);
        if (!permission) {
            return core::Result<std::vector<ReportSummary>>::failure(
                permission.error());
        }
    } else if (actor.role == domain::Role::Finance) {
        auto permission = require(actor, domain::Permission::ViewOwnAnomalyReports);
        if (!permission) {
            return core::Result<std::vector<ReportSummary>>::failure(
                permission.error());
        }
        reporterId = actor.id;
    } else {
        return core::fail<std::vector<ReportSummary>>(
            core::ErrorCode::PermissionDenied, "员工不能查看异常报告。");
    }

    return inTransaction<std::vector<ReportSummary>>(
        unitOfWorkFactory_,
        [&](UnitOfWork& unitOfWork) -> core::Result<std::vector<ReportSummary>> {
            auto reports = unitOfWork.reports().list(reporterId);
            if (!reports) {
                return core::Result<std::vector<ReportSummary>>::failure(
                    reports.error());
            }
            std::vector<ReportSummary> summaries;
            for (const auto& report : reports.value()) {
                auto summary = enrichReport(unitOfWork, report);
                if (!summary) {
                    return core::Result<std::vector<ReportSummary>>::failure(
                        summary.error());
                }
                summaries.push_back(std::move(summary.value()));
            }
            auto audit = audit_.record(unitOfWork, actor, "查询异常报告",
                                       "异常报告", "", "成功",
                                       "查询到 " +
                                           std::to_string(summaries.size()) +
                                           " 条异常报告");
            if (!audit) {
                return core::Result<std::vector<ReportSummary>>::failure(
                    audit.error());
            }
            return core::Result<std::vector<ReportSummary>>::success(
                std::move(summaries));
        });
}

AnalyticsService::AnalyticsService(UnitOfWorkFactory& unitOfWorkFactory,
                                   Clock& clock,
                                   AuditService& audit)
    : unitOfWorkFactory_(unitOfWorkFactory), clock_(clock), audit_(audit) {}

core::Result<StatsSummary> AnalyticsService::stats(
    const domain::User& actor,
    const StatsRequest& request) {
    if (actor.role == domain::Role::Employee) {
        auto permission = require(actor, domain::Permission::ViewOwnStats);
        if (!permission) {
            return core::Result<StatsSummary>::failure(permission.error());
        }
    } else {
        auto permission = require(actor, domain::Permission::ViewAllStats);
        if (!permission) {
            return core::Result<StatsSummary>::failure(permission.error());
        }
    }
    if (request.groupBy != "employee" && request.groupBy != "project" &&
        request.groupBy != "category") {
        return core::fail<StatsSummary>(core::ErrorCode::Validation,
                                        "统计维度只能是 employee、project 或 category。");
    }
    auto range = core::parseTimeRange(request.start, request.end);
    if (!range) {
        return core::Result<StatsSummary>::failure(range.error());
    }

    domain::RecordFilter filter;
    filter.start = range.value().start;
    filter.end = range.value().end;
    filter.employeeId = actor.role == domain::Role::Employee
                            ? std::optional<domain::UserId>(actor.id)
                            : request.employeeId;
    filter.projectId = request.projectId;
    filter.category = request.category;
    filter.limit = 5000;

    return inTransaction<StatsSummary>(
        unitOfWorkFactory_,
        [&](UnitOfWork& unitOfWork) -> core::Result<StatsSummary> {
            auto records = unitOfWork.records().list(filter);
            if (!records) {
                return core::Result<StatsSummary>::failure(records.error());
            }
            std::map<std::string, StatsRow> groups;
            StatsSummary summary;
            std::map<domain::UserId, std::string> userNames;
            std::map<domain::BudgetId, std::string> projectNames;
            for (const auto& record : records.value()) {
                std::string key;
                if (request.groupBy == "employee") {
                    auto found = userNames.find(record.ownerId);
                    if (found == userNames.end()) {
                        auto user = unitOfWork.users().findById(record.ownerId);
                        if (!user) {
                            return core::Result<StatsSummary>::failure(user.error());
                        }
                        const std::string name =
                            user.value().has_value() ? user.value()->fullName
                                                     : "未知员工";
                        userNames[record.ownerId] = name;
                        key = name;
                    } else {
                        key = found->second;
                    }
                } else if (request.groupBy == "project") {
                    if (!record.budgetId.has_value()) {
                        key = "未关联项目";
                    } else {
                        auto found = projectNames.find(*record.budgetId);
                        if (found == projectNames.end()) {
                            auto budget =
                                unitOfWork.budgets().findById(*record.budgetId);
                            if (!budget) {
                                return core::Result<StatsSummary>::failure(
                                    budget.error());
                            }
                            std::string name = "未关联项目";
                            if (budget.value().has_value()) {
                                auto project = unitOfWork.projects().findById(
                                    budget.value()->projectId);
                                if (!project) {
                                    return core::Result<StatsSummary>::failure(
                                        project.error());
                                }
                                if (project.value().has_value()) {
                                    name = project.value()->name;
                                }
                            }
                            projectNames[*record.budgetId] = name;
                            key = name;
                        } else {
                            key = found->second;
                        }
                    }
                } else {
                    key = record.category;
                }

                StatsRow& row = groups[key];
                row.key = key;
                ++row.count;
                ++summary.count;
                if (record.amount.isPositive()) {
                    row.income = row.income + record.amount;
                    summary.income = summary.income + record.amount;
                } else if (record.amount.isNegative()) {
                    const core::Money expense = -record.amount;
                    row.expense = row.expense + expense;
                    summary.expense = summary.expense + expense;
                }
                row.net = row.net + record.amount;
                summary.net = summary.net + record.amount;
            }
            for (auto& entry : groups) {
                summary.rows.push_back(entry.second);
            }
            std::sort(summary.rows.begin(), summary.rows.end(),
                      [](const StatsRow& left, const StatsRow& right) {
                          return left.key < right.key;
                      });
            auto audit = audit_.record(unitOfWork, actor, "查看统计", "统计", "",
                                       "成功", "按" + request.groupBy + "统计，共 " +
                                                   std::to_string(summary.count) +
                                                   " 条记录");
            if (!audit) {
                return core::Result<StatsSummary>::failure(audit.error());
            }
            return core::Result<StatsSummary>::success(std::move(summary));
        });
}

core::Result<core::Money> AnalyticsService::companyBalance(
    const domain::User& actor) {
    auto permission = require(actor, domain::Permission::ViewCompanyBalance);
    if (!permission) {
        return core::Result<core::Money>::failure(permission.error());
    }
    return inTransaction<core::Money>(
        unitOfWorkFactory_,
        [&](UnitOfWork& unitOfWork) -> core::Result<core::Money> {
            auto totalResult = unitOfWork.records().sumAll();
            if (!totalResult) {
                return core::Result<core::Money>::failure(totalResult.error());
            }
            auto audit = audit_.record(unitOfWork, actor, "查看公司余额", "账本", "",
                                       "成功",
                                       "公司余额 " + totalResult.value().format());
            if (!audit) {
                return core::Result<core::Money>::failure(audit.error());
            }
            return totalResult;
        });
}

core::Result<core::Money> AnalyticsService::employeeBalance(
    const domain::User& actor,
    domain::UserId employeeId) {
    if (actor.role == domain::Role::Employee && actor.id != employeeId) {
        return core::fail<core::Money>(core::ErrorCode::PermissionDenied,
                                       "员工只能查看自己的余额。");
    }
    auto permission = require(actor, actor.role == domain::Role::Employee
                                         ? domain::Permission::ViewOwnRecords
                                         : domain::Permission::ViewAllRecords,
                              employeeId);
    if (!permission) {
        return core::Result<core::Money>::failure(permission.error());
    }
    return inTransaction<core::Money>(
        unitOfWorkFactory_,
        [&](UnitOfWork& unitOfWork) -> core::Result<core::Money> {
            auto balance = unitOfWork.records().sumByOwner(employeeId);
            if (!balance) {
                return core::Result<core::Money>::failure(balance.error());
            }
            auto audit = audit_.record(unitOfWork, actor, "查看员工余额", "账本",
                                       std::to_string(employeeId), "成功",
                                       "余额 " + balance.value().format());
            if (!audit) {
                return core::Result<core::Money>::failure(audit.error());
            }
            return balance;
        });
}

LogService::LogService(UnitOfWorkFactory& unitOfWorkFactory,
                       Clock& clock,
                       AuditService& audit)
    : unitOfWorkFactory_(unitOfWorkFactory), clock_(clock), audit_(audit) {}

core::Result<std::vector<domain::OperationLog>> LogService::queryLogs(
    const domain::User& actor,
    const domain::LogFilter& filter) {
    domain::LogFilter effective = filter;
    auto range = core::parseTimeRange(filter.start, filter.end);
    if (!range) {
        return core::Result<std::vector<domain::OperationLog>>::failure(
            range.error());
    }
    effective.start = range.value().start;
    effective.end = range.value().end;
    if (actor.role == domain::Role::Employee) {
        auto permission = require(actor, domain::Permission::ViewOwnLogs);
        if (!permission) {
            return core::Result<std::vector<domain::OperationLog>>::failure(
                permission.error());
        }
        effective.actorId = actor.id;
    } else {
        auto permission = require(actor, domain::Permission::ViewAllLogs);
        if (!permission) {
            return core::Result<std::vector<domain::OperationLog>>::failure(
                permission.error());
        }
    }

    return inTransaction<std::vector<domain::OperationLog>>(
        unitOfWorkFactory_,
        [&](UnitOfWork& unitOfWork) -> core::Result<std::vector<domain::OperationLog>> {
            auto logs = unitOfWork.logs().list(effective);
            if (!logs) {
                return core::Result<std::vector<domain::OperationLog>>::failure(
                    logs.error());
            }
            auto audit = audit_.record(unitOfWork, actor, "查询操作日志",
                                       "操作日志", "", "成功",
                                       "查询到 " +
                                           std::to_string(logs.value().size()) +
                                           " 条日志");
            if (!audit) {
                return core::Result<std::vector<domain::OperationLog>>::failure(
                    audit.error());
            }
            return logs;
        });
}

core::Result<std::vector<std::string>> LogService::listActions(
    const domain::User& actor) {
    auto permission = require(actor, domain::Permission::ViewAllLogs);
    if (!permission) {
        return core::Result<std::vector<std::string>>::failure(permission.error());
    }
    return inTransaction<std::vector<std::string>>(
        unitOfWorkFactory_,
        [&](UnitOfWork& unitOfWork) -> core::Result<std::vector<std::string>> {
            auto actions = unitOfWork.logs().distinctActions();
            if (!actions) {
                return core::Result<std::vector<std::string>>::failure(
                    actions.error());
            }
            auto audit = audit_.record(unitOfWork, actor, "查询日志操作类型",
                                       "操作日志", "", "成功",
                                       "查询到 " +
                                           std::to_string(actions.value().size()) +
                                           " 种操作");
            if (!audit) {
                return core::Result<std::vector<std::string>>::failure(
                    audit.error());
            }
            return actions;
        });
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
