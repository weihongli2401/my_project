#include "ledger/presentation/console_app.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <string>
#include <utility>

#include "ledger/core/timestamp.h"
#include "ledger/domain/validation.h"

namespace ledger::presentation {

namespace {

class InputClosed : public std::runtime_error {
public:
    InputClosed() : std::runtime_error("console input closed") {}
};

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

std::string join(const std::vector<std::string>& values,
                 const std::string& separator) {
    std::string result;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i > 0) {
            result += separator;
        }
        result += values[i];
    }
    return result;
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

std::vector<domain::RecordId> parseIds(const std::string& text) {
    std::vector<domain::RecordId> ids;
    std::string current;
    for (char ch : text) {
        if (std::isdigit(static_cast<unsigned char>(ch)) != 0) {
            current.push_back(ch);
        } else if (!current.empty()) {
            ids.push_back(std::stoll(current));
            current.clear();
        }
    }
    if (!current.empty()) {
        ids.push_back(std::stoll(current));
    }
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    return ids;
}

}  // namespace

ConsoleApp::ConsoleApp(ConsoleIO& io,
                       application::ApplicationServices& services,
                       std::string version,
                       std::string databasePath,
                       bool databaseReady)
    : io_(io),
      services_(services),
      version_(std::move(version)),
      databasePath_(std::move(databasePath)),
      databaseReady_(databaseReady) {}

int ConsoleApp::run() {
    while (true) {
        try {
            if (!current_.has_value()) {
                if (!loginScreen()) {
                    return 0;
                }
                continue;
            }
            switch (current_->role) {
                case domain::Role::Employee:
                    employeeMenu();
                    break;
                case domain::Role::Boss:
                    bossMenu();
                    break;
                case domain::Role::Finance:
                    financeMenu();
                    break;
            }
        } catch (const InputClosed&) {
            return 0;
        } catch (const std::exception& error) {
            io_.writeLine("[错误] 系统异常：" + std::string(error.what()));
            try {
                pause();
            } catch (const InputClosed&) {
                return 0;
            }
            current_.reset();
        }
    }
}

const domain::User& ConsoleApp::currentUser() const {
    if (!current_.has_value()) {
        throw std::logic_error("ConsoleApp currentUser called without login");
    }
    return *current_;
}

void ConsoleApp::printBanner() const {
    io_.writeLine("============================================================");
    io_.writeLine("             多人共享记账系统 v2");
    io_.writeLine("============================================================");
}

bool ConsoleApp::loginScreen() {
    printBanner();
    io_.writeLine("版本：" + version_);
    io_.writeLine("数据库：" + databasePath_ +
                  (databaseReady_ ? "（已就绪）" : "（未就绪）"));
    io_.writeLine("");
    io_.writeLine("输入 0 退出系统，输入 1 注册新用户。");
    const std::string username = prompt("用户名：");
    if (username.empty() || username == "0") {
        return false;
    }
    if (username == "1") {
        registerScreen();
        return true;
    }
    const std::string password = io_.readPassword("密码：");
    application::LoginRequest request;
    request.username = username;
    request.password = password;
    auto result = services_.auth().login(request);
    if (!result) {
        printError(result.error());
        pause();
        return true;
    }
    current_ = result.value().user;
    io_.writeLine("[成功] 登录成功：" + current_->fullName + "（" +
                  domain::roleLabel(current_->role) + "）");
    pause();
    return true;
}

void ConsoleApp::registerScreen() {
    while (true) {
        io_.writeLine("");
        io_.writeLine("注册新用户（用户名、密码、权限；输入 0 返回）");
        const std::string username = prompt("用户名：");
        if (username.empty() || username == "0") {
            return;
        }
        const std::string password = io_.readPassword("密码：");
        const domain::Role role = promptRole();
        application::RegisterUserRequest request;
        request.username = username;
        request.password = password;
        request.role = role;
        auto result = services_.auth().registerUser(request);
        if (!result) {
            printError(result.error());
            io_.writeLine("可以修改输入后重试；输入用户名 0 返回登录页。");
            pause();
            continue;
        }
        io_.writeLine("[成功] 注册成功：" + result.value().username + "（" +
                      domain::roleLabel(result.value().role) + "）");
        io_.writeLine("请返回登录页使用新账户登录。");
        pause();
        return;
    }
}

void ConsoleApp::logout() {
    if (current_.has_value()) {
        auto status = services_.auth().logout(*current_);
        if (!status) {
            printError(status.error());
        }
        current_.reset();
    }
    io_.writeLine("[提示] 已退出登录。");
    pause();
}

void ConsoleApp::employeeMenu() {
    while (true) {
        io_.writeLine("");
        io_.writeLine("当前用户：" + currentUser().fullName + "（员工）");
        io_.writeLine("1. 我的账本 / 查询");
        io_.writeLine("2. 新增收支记录");
        io_.writeLine("3. 修改收支记录");
        io_.writeLine("4. 预算申请");
        io_.writeLine("5. 统计分析");
        io_.writeLine("6. 操作日志");
        io_.writeLine("0. 退出登录");
        const int choice = promptInt("请选择：");
        if (choice == 0) {
            logout();
            return;
        }
        switch (choice) {
            case 1:
                queryRecords();
                break;
            case 2:
                addRecord();
                break;
            case 3:
                editRecord();
                break;
            case 4:
                budgetsMenu();
                break;
            case 5:
                statsMenu();
                break;
            case 6:
                logsMenu();
                break;
            default:
                io_.writeLine("没有这个菜单项。");
                pause();
        }
    }
}

void ConsoleApp::bossMenu() {
    while (true) {
        io_.writeLine("");
        io_.writeLine("当前用户：" + currentUser().fullName + "（老板）");
        io_.writeLine("1. 全部账本 / 查询");
        io_.writeLine("2. 待审批预算（按优先级）");
        io_.writeLine("3. 审批预算");
        io_.writeLine("4. 账户管理");
        io_.writeLine("5. 项目管理");
        io_.writeLine("6. 统计分析");
        io_.writeLine("7. 异常报告");
        io_.writeLine("8. 操作日志");
        io_.writeLine("9. 员工余额一览");
        io_.writeLine("0. 退出登录");
        const int choice = promptInt("请选择：");
        if (choice == 0) {
            logout();
            return;
        }
        switch (choice) {
            case 1:
                queryRecords();
                break;
            case 2: {
                auto budgets = services_.budgets().pendingPriority(currentUser());
                if (!budgets) {
                    printError(budgets.error());
                } else {
                    printBudgets(budgets.value(), true);
                }
                pause();
                break;
            }
            case 3:
                reviewBudget();
                break;
            case 4:
                accountsMenu();
                break;
            case 5:
                projectsMenu();
                break;
            case 6:
                statsMenu();
                break;
            case 7:
                reportsMenu();
                break;
            case 8:
                logsMenu();
                break;
            case 9:
                balanceOverview();
                break;
            default:
                io_.writeLine("没有这个菜单项。");
                pause();
        }
    }
}

void ConsoleApp::financeMenu() {
    while (true) {
        io_.writeLine("");
        io_.writeLine("当前用户：" + currentUser().fullName + "（财务）");
        io_.writeLine("1. 全部账本 / 查询");
        io_.writeLine("2. 预算查询");
        io_.writeLine("3. 统计分析");
        io_.writeLine("4. 提交异常报告");
        io_.writeLine("5. 查看异常报告");
        io_.writeLine("6. 操作日志");
        io_.writeLine("7. 员工余额一览");
        io_.writeLine("0. 退出登录");
        const int choice = promptInt("请选择：");
        if (choice == 0) {
            logout();
            return;
        }
        switch (choice) {
            case 1:
                queryRecords();
                break;
            case 2:
                queryBudgets();
                break;
            case 3:
                statsMenu();
                break;
            case 4:
                createReport();
                break;
            case 5:
                reportsMenu();
                break;
            case 6:
                logsMenu();
                break;
            case 7:
                balanceOverview();
                break;
            default:
                io_.writeLine("没有这个菜单项。");
                pause();
        }
    }
}

void ConsoleApp::queryRecords() {
    domain::RecordFilter filter;
    filter.start = promptOptional("开始日期（YYYY-MM-DD，回车不限）：");
    filter.end = promptOptional("结束日期（YYYY-MM-DD，回车不限）：");
    if (currentUser().role != domain::Role::Employee) {
        filter.employeeId = chooseEmployee();
    }
    filter.category = promptOptional("类别（回车不限）：");
    filter.direction = promptDirection();
    const std::string minText = promptOptional("最小金额（绝对值，回车不限）：");
    if (!minText.empty()) {
        auto amount = core::Money::parse(minText, "最小金额");
        if (!amount) {
            printError(amount.error());
            pause();
            return;
        }
        filter.minAmount = amount.value();
    }
    const std::string maxText = promptOptional("最大金额（绝对值，回车不限）：");
    if (!maxText.empty()) {
        auto amount = core::Money::parse(maxText, "最大金额");
        if (!amount) {
            printError(amount.error());
            pause();
            return;
        }
        filter.maxAmount = amount.value();
    }
    filter.budgetStatus = promptBudgetStatus(true);
    filter.projectId = chooseProject();

    auto records = services_.records().queryRecords(currentUser(), filter);
    if (!records) {
        printError(records.error());
        pause();
        return;
    }
    printRecords(records.value(), currentUser().role != domain::Role::Employee);
    if (currentUser().role == domain::Role::Employee) {
        auto balance = services_.analytics().employeeBalance(currentUser(),
                                                             currentUser().id);
        if (balance) {
            io_.writeLine("本人余额：" + balance.value().format());
        }
    } else {
        auto balance = services_.analytics().companyBalance(currentUser());
        if (balance) {
            io_.writeLine("公司账面余额：" + balance.value().format());
        }
    }
    pause();
}

void ConsoleApp::addRecord() {
    auto ownBudgets = services_.budgets().queryBudgets(currentUser(), {});
    if (ownBudgets && !ownBudgets.value().empty()) {
        io_.writeLine("可关联预算：");
        printBudgets(ownBudgets.value(), false);
    }

    application::CreateRecordRequest request;
    request.category = prompt("类别：");
    request.amountText = prompt("金额（正数收入，负数支出）：");
    request.occurredAtText = promptDateTime("发生时间",
                                            core::Timestamp::fromNow().toString());
    request.description = promptOptional("说明（可空）：");
    request.budgetId = promptOptionalId("关联预算编号（回车不关联）：");

    auto result = services_.records().createRecord(currentUser(), request);
    if (!result) {
        printError(result.error());
        pause();
        return;
    }
    io_.writeLine("[成功] 已新增记录 #" + std::to_string(result.value().record.id));
    pause();
}

void ConsoleApp::editRecord() {
    domain::RecordFilter filter;
    filter.limit = 100;
    auto records = services_.records().queryRecords(currentUser(), filter);
    if (!records || records.value().empty()) {
        io_.writeLine("没有可修改的记录。");
        pause();
        return;
    }
    printRecords(records.value(), false);
    const long long recordId = promptInt("要修改的记录编号（0 取消）：");
    if (recordId == 0) {
        return;
    }
    const application::RecordSummary* target = nullptr;
    for (const auto& record : records.value()) {
        if (record.record.id == recordId) {
            target = &record;
            break;
        }
    }
    if (target == nullptr) {
        io_.writeLine("没有这个记录编号。");
        pause();
        return;
    }

    application::UpdateRecordRequest request;
    request.recordId = recordId;
    const std::string category =
        promptOptional("类别（回车保持 " + target->record.category + "）：");
    request.category = category.empty() ? target->record.category : category;
    const std::string amount =
        promptOptional("金额（回车保持 " + target->record.amount.format() + "）：");
    request.amountText =
        amount.empty() ? target->record.amount.format() : amount;
    request.occurredAtText = promptDateTime("发生时间",
                                            target->record.occurredAt.toString());
    const std::string description = promptOptional("说明（回车保持原值）：");
    request.description =
        description.empty() ? target->record.description : description;
    if (target->record.budgetId.has_value()) {
        const std::string budgetText = promptOptional(
            "预算编号（回车保持 #" + std::to_string(*target->record.budgetId) +
            "，0 取消关联）：");
        if (!budgetText.empty()) {
            if (budgetText == "0") {
                request.budgetId = std::nullopt;
            } else {
                try {
                    request.budgetId = std::stoll(budgetText);
                } catch (const std::exception&) {
                    io_.writeLine("[错误] 预算编号格式不正确。");
                    pause();
                    return;
                }
            }
        } else {
            request.budgetId = target->record.budgetId;
        }
    } else {
        request.budgetId = promptOptionalId("关联预算编号（回车不关联）：");
    }

    auto result = services_.records().updateRecord(currentUser(), request);
    if (!result) {
        printError(result.error());
    } else {
        io_.writeLine("[成功] 已修改记录 #" + std::to_string(recordId));
    }
    pause();
}

void ConsoleApp::budgetsMenu() {
    while (true) {
        io_.writeLine("");
        io_.writeLine("当前用户：" + currentUser().fullName + "（" +
                      domain::roleLabel(currentUser().role) + "）");
        if (currentUser().role == domain::Role::Employee) {
            io_.writeLine("1. 我的预算申请");
            io_.writeLine("2. 提交预算申请");
        } else if (currentUser().role == domain::Role::Boss) {
            io_.writeLine("1. 待审批预算（按优先级）");
            io_.writeLine("2. 全部预算");
            io_.writeLine("3. 审批预算");
        } else {
            io_.writeLine("1. 查询全部预算");
        }
        io_.writeLine("0. 返回");
        const int choice = promptInt("请选择：");
        if (choice == 0) {
            return;
        }
        if (currentUser().role == domain::Role::Employee && choice == 1) {
            auto result = services_.budgets().queryBudgets(currentUser(), {});
            if (!result) {
                printError(result.error());
            } else {
                printBudgets(result.value(), false);
            }
            pause();
        } else if (currentUser().role == domain::Role::Employee && choice == 2) {
            submitBudget();
        } else if (currentUser().role == domain::Role::Boss && choice == 1) {
            auto result = services_.budgets().pendingPriority(currentUser());
            if (!result) {
                printError(result.error());
            } else {
                printBudgets(result.value(), true);
            }
            pause();
        } else if (currentUser().role == domain::Role::Boss && choice == 2) {
            queryBudgets();
        } else if (currentUser().role == domain::Role::Boss && choice == 3) {
            reviewBudget();
        } else if (currentUser().role == domain::Role::Finance && choice == 1) {
            queryBudgets();
        } else {
            io_.writeLine("没有这个菜单项。");
            pause();
        }
    }
}

void ConsoleApp::queryBudgets() {
    domain::BudgetFilter filter;
    filter.status = promptBudgetStatus(true);
    if (currentUser().role != domain::Role::Employee) {
        filter.applicantId = chooseEmployee();
    }
    filter.projectId = chooseProject();
    filter.start = promptOptional("提交开始日期（回车不限）：");
    filter.end = promptOptional("提交结束日期（回车不限）：");
    auto result = services_.budgets().queryBudgets(currentUser(), filter);
    if (!result) {
        printError(result.error());
        pause();
        return;
    }
    printBudgets(result.value(), currentUser().role != domain::Role::Employee);
    pause();
}

void ConsoleApp::submitBudget() {
    const auto projects = services_.admin().listProjects(currentUser());
    if (!projects) {
        printError(projects.error());
        pause();
        return;
    }
    printProjects(projects.value());
    const long long projectId = promptInt("选择项目编号（0 取消）：");
    if (projectId == 0) {
        return;
    }
    application::SubmitBudgetRequest request;
    request.projectId = projectId;
    request.amountText = prompt("申请额度：");
    request.purpose = prompt("用途说明：");
    auto result = services_.budgets().submitBudget(currentUser(), request);
    if (!result) {
        printError(result.error());
    } else {
        io_.writeLine("[成功] 已提交预算 #" +
                      std::to_string(result.value().budget.id) + "，状态：" +
                      domain::budgetStatusLabel(result.value().budget.status));
    }
    pause();
}

void ConsoleApp::reviewBudget() {
    auto pending = services_.budgets().pendingPriority(currentUser());
    if (!pending || pending.value().empty()) {
        io_.writeLine("当前没有待审批预算。");
        pause();
        return;
    }
    printBudgets(pending.value(), true);
    const long long budgetId = promptInt("选择预算编号（0 取消）：");
    if (budgetId == 0) {
        return;
    }
    application::ReviewBudgetRequest request;
    request.budgetId = budgetId;
    io_.writeLine("1. 批准  2. 拒绝");
    const int decision = promptInt("请选择：");
    if (decision != 1 && decision != 2) {
        return;
    }
    request.decision = decision == 1 ? domain::ApprovalDecision::Approved
                                     : domain::ApprovalDecision::Rejected;
    request.reason = promptOptional(decision == 1 ? "审批意见（可空）："
                                                  : "拒绝理由（必填）：");
    auto result = services_.budgets().reviewBudget(currentUser(), request);
    if (!result) {
        printError(result.error());
    } else {
        io_.writeLine("[成功] 已" +
                      std::string(decision == 1 ? "批准" : "拒绝") + "预算 #" +
                      std::to_string(budgetId));
    }
    pause();
}

void ConsoleApp::accountsMenu() {
    while (true) {
        io_.writeLine("");
        io_.writeLine("1. 查看账户");
        io_.writeLine("2. 创建账户");
        io_.writeLine("3. 修改账户权限/密码");
        io_.writeLine("0. 返回");
        const int choice = promptInt("请选择：");
        if (choice == 0) {
            return;
        }
        if (choice == 1) {
            auto result = services_.admin().listUsers(currentUser());
            if (!result) {
                printError(result.error());
            } else {
                printUsers(result.value());
            }
            pause();
        } else if (choice == 2) {
            application::CreateUserRequest request;
            request.username = prompt("用户名：");
            request.password = io_.readPassword("密码：");
            request.fullName = prompt("姓名：");
            request.role = promptRole();
            request.accountLevel = promptInt("账户级别（1-3）：");
            auto result = services_.admin().createUser(currentUser(), request);
            if (!result) {
                printError(result.error());
            } else {
                io_.writeLine("[成功] 已创建账户 " + result.value().username);
            }
            pause();
        } else if (choice == 3) {
            editAccount();
        } else {
            io_.writeLine("没有这个菜单项。");
            pause();
        }
    }
}

void ConsoleApp::editAccount() {
    auto users = services_.admin().listUsers(currentUser());
    if (!users) {
        printError(users.error());
        pause();
        return;
    }
    printUsers(users.value());
    const long long userId = promptInt("要修改的账户编号（0 取消）：");
    if (userId == 0) {
        return;
    }
    const domain::User* target = nullptr;
    for (const auto& user : users.value()) {
        if (user.id == userId) {
            target = &user;
            break;
        }
    }
    if (target == nullptr) {
        io_.writeLine("没有这个账户编号。");
        pause();
        return;
    }
    application::UpdateUserRequest request;
    request.userId = userId;
    const std::string name =
        promptOptional("姓名（回车保持 " + target->fullName + "）：");
    request.fullName = name.empty() ? target->fullName : name;
    io_.writeLine("新权限：1 员工  2 老板  3 财务  0 保持");
    const int roleChoice = promptInt("新权限：");
    request.role = target->role;
    if (roleChoice == 1) {
        request.role = domain::Role::Employee;
    } else if (roleChoice == 2) {
        request.role = domain::Role::Boss;
    } else if (roleChoice == 3) {
        request.role = domain::Role::Finance;
    }
    const std::string levelText = promptOptional(
        "新级别（1-3，回车保持 " + std::to_string(target->accountLevel) + "）：");
    if (levelText.empty()) {
        request.accountLevel = target->accountLevel;
    } else {
        try {
            request.accountLevel = std::stoi(levelText);
        } catch (const std::exception&) {
            io_.writeLine("[错误] 账户级别格式不正确。");
            pause();
            return;
        }
    }
    const std::string activeText =
        promptOptional("状态（1 启用 / 0 停用，回车保持）：");
    request.active = target->active;
    if (!activeText.empty()) {
        request.active = activeText != "0";
    }
    request.newPassword = io_.readPassword("新密码（回车保持当前密码）：");
    auto result = services_.admin().updateUser(currentUser(), request);
    if (!result) {
        printError(result.error());
    } else {
        io_.writeLine("[成功] 已修改账户 " + target->username);
    }
    pause();
}

void ConsoleApp::projectsMenu() {
    while (true) {
        io_.writeLine("");
        io_.writeLine("1. 查看项目");
        io_.writeLine("2. 创建项目");
        io_.writeLine("3. 修改项目");
        io_.writeLine("0. 返回");
        const int choice = promptInt("请选择：");
        if (choice == 0) {
            return;
        }
        if (choice == 1) {
            auto result = services_.admin().listProjects(currentUser(), true);
            if (!result) {
                printError(result.error());
            } else {
                printProjects(result.value());
            }
            pause();
        } else if (choice == 2) {
            application::CreateProjectRequest request;
            request.code = prompt("项目编号（如 PRJ-004）：");
            request.name = prompt("项目名称：");
            request.level = promptInt("项目级别（1-3）：");
            auto result = services_.admin().createProject(currentUser(), request);
            if (!result) {
                printError(result.error());
            } else {
                io_.writeLine("[成功] 已创建项目 " + result.value().code + " " +
                              result.value().name);
            }
            pause();
        } else if (choice == 3) {
            auto projects = services_.admin().listProjects(currentUser(), true);
            if (!projects) {
                printError(projects.error());
                pause();
                continue;
            }
            printProjects(projects.value());
            const long long projectId = promptInt("项目编号（0 取消）：");
            if (projectId == 0) {
                continue;
            }
            const domain::Project* target = nullptr;
            for (const auto& project : projects.value()) {
                if (project.id == projectId) {
                    target = &project;
                    break;
                }
            }
            if (target == nullptr) {
                io_.writeLine("没有这个项目编号。");
                pause();
                continue;
            }
            application::UpdateProjectRequest request;
            request.projectId = projectId;
            const std::string name =
                promptOptional("新名称（回车保持 " + target->name + "）：");
            request.name = name.empty() ? target->name : name;
            const std::string levelText = promptOptional(
                "新级别（回车保持 " + std::to_string(target->level) + "）：");
            if (levelText.empty()) {
                request.level = target->level;
            } else {
                try {
                    request.level = std::stoi(levelText);
                } catch (const std::exception&) {
                    io_.writeLine("[错误] 项目级别格式不正确。");
                    pause();
                    continue;
                }
            }
            auto result = services_.admin().updateProject(currentUser(), request);
            if (!result) {
                printError(result.error());
            } else {
                io_.writeLine("[成功] 已修改项目 " + target->code);
            }
            pause();
        } else {
            io_.writeLine("没有这个菜单项。");
            pause();
        }
    }
}

void ConsoleApp::statsMenu() {
    application::StatsRequest request;
    request.start = promptOptional("开始日期（回车不限）：");
    request.end = promptOptional("结束日期（回车不限）：");
    io_.writeLine("统计维度：1 员工  2 项目  3 类别");
    const int group = promptInt("统计维度：");
    request.groupBy = group == 2 ? "project" : (group == 3 ? "category" : "employee");
    if (currentUser().role != domain::Role::Employee) {
        request.employeeId = chooseEmployee();
    }
    request.projectId = chooseProject();
    request.category = promptOptional("类别（回车不限）：");
    auto result = services_.analytics().stats(currentUser(), request);
    if (!result) {
        printError(result.error());
    } else {
        printStats(result.value());
    }
    pause();
}

void ConsoleApp::reportsMenu() {
    auto result = services_.reports().queryReports(currentUser());
    if (!result) {
        printError(result.error());
    } else {
        printReports(result.value());
    }
    if (currentUser().role == domain::Role::Finance) {
        const std::string answer = promptOptional("输入 1 提交新的异常报告，回车返回：");
        if (answer == "1") {
            createReport();
            return;
        }
    }
    pause();
}

void ConsoleApp::createReport() {
    auto records = services_.records().queryRecords(currentUser(), {});
    if (!records) {
        printError(records.error());
        pause();
        return;
    }
    printRecords(records.value(), true);
    const std::string idsText = prompt("关联记录编号（逗号分隔）：");
    std::vector<domain::RecordId> ids;
    try {
        ids = parseIds(idsText);
    } catch (const std::exception&) {
        io_.writeLine("[错误] 记录编号格式不正确。");
        pause();
        return;
    }
    application::CreateReportRequest request;
    request.recordIds = ids;
    request.description = prompt("异常描述：");
    auto result = services_.reports().createReport(currentUser(), request);
    if (!result) {
        printError(result.error());
    } else {
        io_.writeLine("[成功] 已提交异常报告 #" +
                      std::to_string(result.value().report.id));
    }
    pause();
}

void ConsoleApp::logsMenu() {
    domain::LogFilter filter;
    filter.start = promptOptional("开始日期（回车不限）：");
    filter.end = promptOptional("结束日期（回车不限）：");
    filter.action = promptOptional("操作名称（回车不限）：");
    filter.result = promptOptional("结果（成功/失败/拒绝，回车不限）：");
    auto result = services_.logs().queryLogs(currentUser(), filter);
    if (!result) {
        printError(result.error());
    } else {
        printLogs(result.value());
    }
    pause();
}

void ConsoleApp::balanceOverview() {
    auto employees = services_.admin().listEmployees(currentUser());
    if (!employees) {
        printError(employees.error());
        pause();
        return;
    }
    std::vector<std::vector<std::string>> rows;
    for (const auto& employee : employees.value()) {
        auto balance = services_.analytics().employeeBalance(currentUser(),
                                                             employee.id);
        rows.push_back({std::to_string(employee.id), employee.fullName,
                        employee.username, std::to_string(employee.accountLevel),
                        balance ? balance.value().format() : "-"});
    }
    printTable({"ID", "姓名", "用户名", "级别", "余额"}, rows);
    auto company = services_.analytics().companyBalance(currentUser());
    if (company) {
        io_.writeLine("公司账面余额：" + company.value().format());
    }
    pause();
}

std::string ConsoleApp::prompt(const std::string& label) {
    const std::string text = trim(io_.readLine(label));
    if (io_.eof()) {
        throw InputClosed();
    }
    return text;
}

std::string ConsoleApp::promptOptional(const std::string& label) {
    return prompt(label);
}

int ConsoleApp::promptInt(const std::string& label) {
    while (true) {
        const std::string text = prompt(label);
        try {
            return std::stoi(text);
        } catch (const std::exception&) {
            io_.writeLine("[错误] 请输入整数。");
        }
    }
}

std::optional<long long> ConsoleApp::promptOptionalId(const std::string& label) {
    const std::string text = promptOptional(label);
    if (text.empty() || text == "0") {
        return std::nullopt;
    }
    try {
        return std::stoll(text);
    } catch (const std::exception&) {
        io_.writeLine("[错误] 编号格式不正确。");
        return std::nullopt;
    }
}

domain::Role ConsoleApp::promptRole() {
    while (true) {
        io_.writeLine("权限：1 员工  2 老板  3 财务");
        const int choice = promptInt("权限：");
        if (choice == 1) {
            return domain::Role::Employee;
        }
        if (choice == 2) {
            return domain::Role::Boss;
        }
        if (choice == 3) {
            return domain::Role::Finance;
        }
        io_.writeLine("[错误] 请输入 1、2 或 3。");
    }
}

std::optional<domain::BudgetStatus> ConsoleApp::promptBudgetStatus(bool allowAll) {
    io_.writeLine("预算状态：0 全部  1 待审批  2 已批准  3 已拒绝  4 部分执行  5 已执行");
    while (true) {
        const int choice = promptInt("状态：");
        if (allowAll && choice == 0) {
            return std::nullopt;
        }
        switch (choice) {
            case 1:
                return domain::BudgetStatus::Pending;
            case 2:
                return domain::BudgetStatus::Approved;
            case 3:
                return domain::BudgetStatus::Rejected;
            case 4:
                return domain::BudgetStatus::Partial;
            case 5:
                return domain::BudgetStatus::Executed;
            default:
                io_.writeLine("[错误] 请输入 0 至 5。");
        }
    }
}

std::optional<domain::RecordDirection> ConsoleApp::promptDirection() {
    const int choice = promptInt("方向：0 全部  1 收入  2 支出：");
    if (choice == 1) {
        return domain::RecordDirection::Income;
    }
    if (choice == 2) {
        return domain::RecordDirection::Expense;
    }
    return std::nullopt;
}

std::optional<domain::UserId> ConsoleApp::chooseEmployee() {
    auto employees = services_.admin().listEmployees(currentUser());
    if (!employees) {
        printError(employees.error());
        return std::nullopt;
    }
    if (employees.value().empty()) {
        return std::nullopt;
    }
    std::vector<std::vector<std::string>> rows;
    for (const auto& employee : employees.value()) {
        rows.push_back({std::to_string(employee.id), employee.fullName,
                        employee.username, std::to_string(employee.accountLevel)});
    }
    printTable({"ID", "姓名", "用户名", "级别"}, rows);
    const int choice = promptInt("员工编号（0 全部）：");
    if (choice == 0) {
        return std::nullopt;
    }
    for (const auto& employee : employees.value()) {
        if (employee.id == choice) {
            return employee.id;
        }
    }
    io_.writeLine("[错误] 没有这个员工编号。");
    return std::nullopt;
}

std::optional<domain::ProjectId> ConsoleApp::chooseProject() {
    auto projects = services_.admin().listProjects(currentUser());
    if (!projects) {
        printError(projects.error());
        return std::nullopt;
    }
    if (projects.value().empty()) {
        return std::nullopt;
    }
    printProjects(projects.value());
    const int choice = promptInt("项目编号（0 全部/不选）：");
    if (choice == 0) {
        return std::nullopt;
    }
    for (const auto& project : projects.value()) {
        if (project.id == choice) {
            return project.id;
        }
    }
    io_.writeLine("[错误] 没有这个项目编号。");
    return std::nullopt;
}

std::string ConsoleApp::promptDateTime(const std::string& label,
                                       const std::string& defaultValue) {
    while (true) {
        const std::string text = promptOptional(label + " [" + defaultValue + "]：");
        if (text.empty()) {
            return defaultValue;
        }
        auto timestamp = core::Timestamp::parse(text, label);
        if (timestamp) {
            return timestamp.value().toString();
        }
        printError(timestamp.error());
    }
}

void ConsoleApp::printTable(const std::vector<std::string>& headers,
                            const std::vector<std::vector<std::string>>& rows) const {
    io_.writeLine(join(headers, " | "));
    io_.writeLine("------------------------------------------------------------");
    if (rows.empty()) {
        io_.writeLine("（无记录）");
        return;
    }
    for (const auto& row : rows) {
        io_.writeLine(join(row, " | "));
    }
}

void ConsoleApp::printRecords(
    const std::vector<application::RecordSummary>& records,
    bool showOwner) const {
    std::vector<std::string> headers = {"ID", "时间", "类别", "金额", "说明", "预算"};
    if (showOwner) {
        headers.insert(headers.begin() + 2, "员工");
    }
    std::vector<std::vector<std::string>> rows;
    for (const auto& summary : records) {
        std::vector<std::string> row = {
            std::to_string(summary.record.id),
            summary.record.occurredAt.toString(),
        };
        if (showOwner) {
            row.push_back(summary.ownerName);
        }
        row.push_back(summary.record.category);
        row.push_back(summary.record.amount.format());
        row.push_back(summary.record.description);
        row.push_back(summary.record.budgetId.has_value()
                          ? "#" + std::to_string(*summary.record.budgetId)
                          : "-");
        rows.push_back(std::move(row));
    }
    printTable(headers, rows);
}

void ConsoleApp::printBudgets(
    const std::vector<application::BudgetSummary>& budgets,
    bool showApplicant) const {
    std::vector<std::string> headers = {"ID", "项目", "额度", "已执行", "状态", "提交时间"};
    if (showApplicant) {
        headers.insert(headers.begin() + 1, "申请人");
        headers.push_back("审批人");
    }
    std::vector<std::vector<std::string>> rows;
    for (const auto& summary : budgets) {
        std::vector<std::string> row = {
            std::to_string(summary.budget.id),
            summary.projectName,
            summary.budget.amount.format(),
            summary.budget.executed.format(),
            domain::budgetStatusLabel(summary.budget.status),
            summary.budget.submittedAt.toString(),
        };
        if (showApplicant) {
            row.insert(row.begin() + 1, summary.applicantName);
            row.push_back(summary.approverName.empty() ? "-" : summary.approverName);
        }
        rows.push_back(std::move(row));
    }
    printTable(headers, rows);
}

void ConsoleApp::printUsers(const std::vector<domain::User>& users) const {
    std::vector<std::vector<std::string>> rows;
    for (const auto& user : users) {
        rows.push_back({std::to_string(user.id), user.username, user.fullName,
                        domain::roleLabel(user.role),
                        std::to_string(user.accountLevel),
                        user.active ? "启用" : "停用"});
    }
    printTable({"ID", "用户名", "姓名", "角色", "级别", "状态"}, rows);
}

void ConsoleApp::printProjects(const std::vector<domain::Project>& projects) const {
    std::vector<std::vector<std::string>> rows;
    for (const auto& project : projects) {
        rows.push_back({std::to_string(project.id), project.code, project.name,
                        std::to_string(project.level),
                        project.active ? "启用" : "停用"});
    }
    printTable({"ID", "编号", "名称", "级别", "状态"}, rows);
}

void ConsoleApp::printReports(
    const std::vector<application::ReportSummary>& reports) const {
    std::vector<std::vector<std::string>> rows;
    for (const auto& summary : reports) {
        rows.push_back({std::to_string(summary.report.id), summary.reporterName,
                        joinIds(summary.report.recordIds),
                        summary.report.description,
                        summary.report.createdAt.toString()});
    }
    printTable({"ID", "报告人", "关联记录", "描述", "时间"}, rows);
}

void ConsoleApp::printLogs(const std::vector<domain::OperationLog>& logs) const {
    std::vector<std::vector<std::string>> rows;
    for (const auto& log : logs) {
        std::string role = log.actorRole;
        if (role == "employee" || role == "boss" || role == "finance") {
            role = domain::roleLabel(domain::roleFromCode(role));
        }
        rows.push_back({std::to_string(log.id), log.createdAt.toString(),
                        log.actorName, role, log.action, log.objectType,
                        log.result, log.detail});
    }
    printTable({"ID", "时间", "操作者", "角色", "操作", "对象", "结果", "详情"}, rows);
}

void ConsoleApp::printStats(const application::StatsSummary& stats) const {
    io_.writeLine("记录数：" + std::to_string(stats.count) +
                  "  收入：" + stats.income.format() +
                  "  支出：" + stats.expense.format() +
                  "  净额：" + stats.net.format());
    std::vector<std::vector<std::string>> rows;
    for (const auto& row : stats.rows) {
        rows.push_back({row.key, std::to_string(row.count), row.income.format(),
                        row.expense.format(), row.net.format()});
    }
    printTable({"分组", "记录数", "收入", "支出", "净额"}, rows);
}

void ConsoleApp::printError(const core::Error& error) const {
    io_.writeLine("[错误] " + error.message);
}

void ConsoleApp::printStatus(const core::Status& status) const {
    if (!status) {
        printError(status.error());
    }
}

void ConsoleApp::pause() const {
    io_.readLine("按回车继续...");
    if (io_.eof()) {
        throw InputClosed();
    }
}

}  // namespace ledger::presentation
