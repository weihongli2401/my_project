#include "console_ui.h"

#include <algorithm>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>

#ifdef _WIN32
#include <conio.h>
#include <io.h>
#include <stdio.h>
#endif

#include "common.h"
#include "console_output.h"

namespace ledger {

namespace {

class InputClosed : public AppError {
public:
    InputClosed() : AppError("输入已结束。") {}
};

const std::vector<std::string> kCategories = {
    "工资", "报销", "差旅", "办公", "餐饮", "采购", "服务", "其他"};

std::string shortText(const std::string& text, std::size_t width = 32) {
    return truncateDisplay(text, width);
}

std::string budgetLinkText(const Record& record) {
    if (!record.budgetId.has_value()) {
        return "-";
    }
    std::string text = "#" + std::to_string(*record.budgetId);
    if (record.budgetStatus.has_value()) {
        text += " " + budgetStatusLabel(*record.budgetStatus);
    }
    return text;
}

}  // namespace

ConsoleUI::ConsoleUI(Application& application) : app_(application) {}

int ConsoleUI::run() {
    while (true) {
        if (!current_.has_value()) {
            try {
                if (!loginScreen()) {
                    return 0;
                }
            } catch (const InputClosed&) {
                return 0;
            }
            continue;
        }

        try {
            switch (current_->role) {
                case Role::Employee:
                    employeeMenu();
                    break;
                case Role::Boss:
                    bossMenu();
                    break;
                case Role::Finance:
                    financeMenu();
                    break;
            }
        } catch (const InputClosed&) {
            if (current_.has_value()) {
                try {
                    app_.auth().logout(*current_);
                } catch (const AppError&) {
                }
                current_.reset();
            }
            return 0;
        } catch (const AppError& error) {
            if (current_.has_value()) {
                try {
                    app_.audit().log(*current_, "操作失败", "业务操作", "", "拒绝",
                                     error.what());
                } catch (const AppError&) {
                }
            }
            printError(error.what());
            pause();
        } catch (const std::exception& error) {
            printError(std::string("系统异常：") + error.what());
            pause();
        }

        if (!current_.has_value()) {
            continue;
        }
    }
}

bool ConsoleUI::loginScreen() {
    clearScreen();
    printBanner();
    console::out << "输入 0 退出系统，输入 1 注册新用户。\n\n";
    const std::string username = prompt("用户名：");
    if (username == "0") {
        return false;
    }
    if (username == "1") {
        registerScreen();
        return true;
    }
    const std::string password = promptPassword();
    try {
        current_ = app_.auth().login(username, password);
        printSuccess("登录成功，" + current_->fullName + "（" + roleLabel(current_->role) + "）");
        pause();
        return true;
    } catch (const AppError& error) {
        printError(error.what());
        pause();
        return true;
    }
}

void ConsoleUI::registerScreen() {
    while (true) {
        clearScreen();
        printBanner();
        console::out << "注册新用户（只需要用户名、密码和权限；输入 0 返回）\n\n";
        const std::string username = prompt("用户名（字母开头）：");
        if (username == "0") {
            return;
        }
        const std::string password = promptPassword();

        Role role = Role::Employee;
        while (true) {
            console::out << "权限：1 员工  2 老板  3 财务\n";
            const int choice = promptInt("权限：");
            if (choice == 1) {
                role = Role::Employee;
                break;
            }
            if (choice == 2) {
                role = Role::Boss;
                break;
            }
            if (choice == 3) {
                role = Role::Finance;
                break;
            }
            printError("请输入 1、2 或 3。");
        }

        try {
            const User user = app_.auth().registerUser(
                username, password, role, makeRequestKey());
            printSuccess("注册成功：" + user.username + "（" + roleLabel(user.role) +
                         "），请返回登录。");
            pause();
            return;
        } catch (const ConflictError& error) {
            printError(error.what());
            printInfo("如果这是刚才创建成功的账户，请直接登录；如需修改权限，"
                      "请让老板在“账户管理”中修改。");
            pause();
        } catch (const AppError& error) {
            printError(error.what());
            printInfo("可以修改输入后重试；输入用户名 0 返回登录页。");
            pause();
        }
    }
}

void ConsoleUI::logout() {
    if (current_.has_value()) {
        try {
            app_.auth().logout(*current_);
        } catch (const AppError&) {
        }
        current_.reset();
    }
    printInfo("已退出登录。");
    pause();
}

const User& ConsoleUI::currentUser() const {
    if (!current_.has_value()) {
        throw AppError("请先登录。");
    }
    return *current_;
}

void ConsoleUI::printBanner() const {
    console::out << "============================================================\n";
    console::out << "                 多人共享记账系统\n";
    console::out << "          员工记账 / 预算审批 / 财务复核\n";
    console::out << "============================================================\n";
}

void ConsoleUI::printUserHeader() const {
    const User& user = currentUser();
    long long balance = 0;
    std::string balanceLabel;
    try {
        if (user.role == Role::Employee) {
            balance = app_.records().employeeBalance(user, user.id);
            balanceLabel = "我的余额";
        } else {
            balance = app_.analytics().companyBalance(user);
            balanceLabel = "公司账面余额";
        }
    } catch (const AppError&) {
    }
    console::out << "------------------------------------------------------------\n";
    console::out << "当前用户：" << user.fullName << "（" << roleLabel(user.role)
              << "，级别 " << user.accountLevel << "）\n";
    console::out << balanceLabel << "：" << formatMoneyYuan(balance) << "\n";
    console::out << "------------------------------------------------------------\n";
}

void ConsoleUI::employeeMenu() {
    while (true) {
        clearScreen();
        printUserHeader();
        console::out << "1. 我的账本 / 查询\n";
        console::out << "2. 新增收支记录\n";
        console::out << "3. 修改收支记录\n";
        console::out << "4. 预算申请\n";
        console::out << "5. 统计分析\n";
        console::out << "6. 操作日志\n";
        console::out << "0. 退出登录\n";
        const int choice = promptInt("请选择：");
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
            case 0:
                logout();
                return;
            default:
                printError("没有这个菜单项。");
                pause();
        }
    }
}

void ConsoleUI::bossMenu() {
    while (true) {
        clearScreen();
        printUserHeader();
        console::out << "1. 全部账本 / 查询\n";
        console::out << "2. 待审批预算（按优先级）\n";
        console::out << "3. 审批预算\n";
        console::out << "4. 账户管理\n";
        console::out << "5. 项目管理\n";
        console::out << "6. 统计分析\n";
        console::out << "7. 异常报告\n";
        console::out << "8. 操作日志\n";
        console::out << "9. 员工余额一览\n";
        console::out << "0. 退出登录\n";
        const int choice = promptInt("请选择：");
        switch (choice) {
            case 1:
                queryRecords();
                break;
            case 2: {
                const auto budgets = app_.budgets().pendingPriority(currentUser());
                printBudgets(budgets, "boss");
                pause();
                break;
            }
            case 3:
                approveBudget();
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
            case 0:
                logout();
                return;
            default:
                printError("没有这个菜单项。");
                pause();
        }
    }
}

void ConsoleUI::financeMenu() {
    while (true) {
        clearScreen();
        printUserHeader();
        console::out << "1. 全部账本 / 查询\n";
        console::out << "2. 预算查询\n";
        console::out << "3. 统计分析\n";
        console::out << "4. 提交异常报告\n";
        console::out << "5. 查看异常报告\n";
        console::out << "6. 操作日志\n";
        console::out << "7. 员工余额一览\n";
        console::out << "0. 退出登录\n";
        const int choice = promptInt("请选择：");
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
            case 0:
                logout();
                return;
            default:
                printError("没有这个菜单项。");
                pause();
        }
    }
}

void ConsoleUI::queryRecords() {
    const User& actor = currentUser();
    RecordFilter filter;

    const std::string start = promptOptional("开始日期（YYYY-MM-DD，回车不限）：");
    const std::string end = promptOptional("结束日期（YYYY-MM-DD，回车不限）：");
    const auto range = normalizeDateRange(start, end);
    filter.start = range.first;
    filter.end = range.second;

    if (actor.role != Role::Employee) {
        filter.employeeId = chooseEmployee();
    }

    const std::string category = promptOptional("类别（回车不限）：");
    filter.category = category;

    filter.direction = promptDirection();

    const std::string minText = promptOptional("最小金额（绝对值，回车不限）：");
    if (!minText.empty()) {
        filter.minAmountCents = std::llabs(parseMoneyCents(minText, "最小金额"));
    }
    const std::string maxText = promptOptional("最大金额（绝对值，回车不限）：");
    if (!maxText.empty()) {
        filter.maxAmountCents = std::llabs(parseMoneyCents(maxText, "最大金额"));
    }
    if (filter.minAmountCents.has_value() && filter.maxAmountCents.has_value() &&
        *filter.minAmountCents > *filter.maxAmountCents) {
        throw ValidationError("最小金额不能大于最大金额。");
    }

    filter.budgetStatus = promptBudgetStatus(true);
    filter.projectId = chooseProject();

    const auto records = app_.analytics().queryRecords(actor, filter);
    printRecords(records, actor.role != Role::Employee);
    if (actor.role == Role::Employee) {
        console::out << "本人余额：" << formatMoneyYuan(app_.records().employeeBalance(actor, actor.id))
                  << "\n";
    } else {
        console::out << "公司账面余额：" << formatMoneyYuan(app_.analytics().companyBalance(actor))
                  << "\n";
    }
    pause();
}

void ConsoleUI::addRecord() {
    const User& actor = currentUser();
    console::out << "\n可关联的已批准预算：\n";
    const auto allBudgets = app_.budgets().list(actor, BudgetFilter{});
    std::vector<Budget> available;
    for (const Budget& budget : allBudgets) {
        if (budget.status == BudgetStatus::Approved ||
            budget.status == BudgetStatus::Partial ||
            budget.status == BudgetStatus::Executed) {
            available.push_back(budget);
        }
    }
    if (available.empty()) {
        console::out << "（暂无已批准预算，可先不关联）\n";
    } else {
        printBudgets(available, "employee");
    }

    const std::string category = promptCategory("其他");
    const std::string amount = prompt("金额（正数收入，负数支出）：");
    const std::string occurred = promptDateTime("发生时间", nowTimestamp());
    const std::string description = promptOptional("说明（可空）：");
    const auto budgetId = promptBudgetLink(std::nullopt);

    const Record record = app_.records().create(
        actor, category, amount, occurred, description, budgetId, makeRequestKey());
    printSuccess("已新增记录 #" + std::to_string(record.id) + "，金额 " +
                 formatMoneyYuan(record.amountCents));
    pause();
}

void ConsoleUI::editRecord() {
    const User& actor = currentUser();
    const auto records = app_.records().list(actor, RecordFilter{});
    if (records.empty()) {
        printInfo("还没有可修改的记录。");
        pause();
        return;
    }
    printRecords(records, false);
    const long long recordId = promptInt("要修改的记录编号（0 取消）：");
    if (recordId == 0) {
        return;
    }
    const Record record = app_.records().get(actor, recordId);

    const std::string category = promptCategory(record.category);
    const std::string amount =
        promptOptional("金额（回车保持 " + formatMoney(record.amountCents) + "）：");
    const std::string amountValue =
        amount.empty() ? formatMoney(record.amountCents) : amount;
    const std::string occurred = promptDateTime("发生时间", record.occurredAt);
    const std::string description =
        promptOptional("说明（回车保持原值）：");
    const std::string descriptionValue =
        description.empty() ? record.description : description;
    const auto budgetId = promptBudgetLink(record.budgetId);

    const Record updated = app_.records().update(
        actor, recordId, category, amountValue, occurred, descriptionValue, budgetId,
        makeRequestKey());
    printSuccess("已修改记录 #" + std::to_string(updated.id));
    pause();
}

void ConsoleUI::budgetsMenu() {
    const Role role = currentUser().role;
    while (true) {
        clearScreen();
        printUserHeader();
        if (role == Role::Employee) {
            console::out << "1. 查看我的预算申请\n";
            console::out << "2. 提交预算申请\n";
        } else if (role == Role::Boss) {
            console::out << "1. 查看待审批预算（按优先级）\n";
            console::out << "2. 查看全部预算\n";
            console::out << "3. 审批预算\n";
        } else {
            console::out << "1. 查询全部预算申请\n";
        }
        console::out << "0. 返回\n";
        const int choice = promptInt("请选择：");
        if (choice == 0) {
            return;
        }
        if (role == Role::Employee && choice == 1) {
            const auto budgets = app_.budgets().list(currentUser(), BudgetFilter{});
            printBudgets(budgets, "employee");
            pause();
        } else if (role == Role::Employee && choice == 2) {
            submitBudget();
        } else if (role == Role::Boss && choice == 1) {
            const auto budgets = app_.budgets().pendingPriority(currentUser());
            printBudgets(budgets, "boss");
            pause();
        } else if (role == Role::Boss && choice == 2) {
            queryBudgets();
        } else if (role == Role::Boss && choice == 3) {
            approveBudget();
        } else if (role == Role::Finance && choice == 1) {
            queryBudgets();
        } else {
            printError("没有这个菜单项。");
            pause();
        }
    }
}

void ConsoleUI::queryBudgets() {
    const User& actor = currentUser();
    BudgetFilter filter;
    filter.status = promptBudgetStatus(true);
    if (actor.role != Role::Employee) {
        filter.applicantId = chooseEmployee();
    }
    filter.projectId = chooseProject();
    const std::string start = promptOptional("提交开始日期（回车不限）：");
    const std::string end = promptOptional("提交结束日期（回车不限）：");
    const auto range = normalizeDateRange(start, end);
    filter.start = range.first;
    filter.end = range.second;

    const auto budgets = app_.analytics().queryBudgets(actor, filter);
    printBudgets(budgets, actor.role == Role::Boss ? "boss" : (actor.role == Role::Finance ? "finance" : "employee"));
    pause();
}

void ConsoleUI::submitBudget() {
    const User& actor = currentUser();
    const auto projects = app_.admin().listProjects(actor);
    printProjects(projects);
    const long long projectId = promptInt("选择项目编号（0 取消）：");
    if (projectId == 0) {
        return;
    }
    const std::string amount = prompt("申请额度：");
    const std::string purpose = prompt("用途说明：");
    const Budget budget = app_.budgets().submit(
        actor, projectId, amount, purpose, makeRequestKey());
    printSuccess("已提交预算申请 #" + std::to_string(budget.id) + "，当前状态：" +
                 budgetStatusLabel(budget.status));
    pause();
}

void ConsoleUI::approveBudget() {
    const User& actor = currentUser();
    const auto budgets = app_.budgets().pendingPriority(actor);
    if (budgets.empty()) {
        printInfo("当前没有待审批预算。");
        pause();
        return;
    }
    printBudgets(budgets, "boss");
    const long long budgetId = promptInt("要审批的预算编号（0 取消）：");
    if (budgetId == 0) {
        return;
    }
    const Budget budget = app_.budgets().get(actor, budgetId);
    printBudgetDetail(budget);

    console::out << "1. 批准\n2. 拒绝\n0. 取消\n";
    const int decision = promptInt("请选择：");
    if (decision == 0) {
        return;
    }
    if (decision == 1) {
        const std::string comment = promptOptional("审批意见（可空）：");
        const Budget updated = app_.budgets().approve(
            actor, budgetId, comment, makeRequestKey());
        printSuccess("已批准预算 #" + std::to_string(updated.id));
    } else if (decision == 2) {
        std::string reason;
        while (reason.empty()) {
            reason = prompt("拒绝理由（必填）：");
            if (reason.empty()) {
                printError("拒绝理由不能为空。");
            }
        }
        const Budget updated = app_.budgets().reject(
            actor, budgetId, reason, makeRequestKey());
        printSuccess("已拒绝预算 #" + std::to_string(updated.id));
    } else {
        printInfo("已取消。");
    }
    pause();
}

void ConsoleUI::accountsMenu() {
    while (true) {
        clearScreen();
        printUserHeader();
        console::out << "1. 查看账户\n";
        console::out << "2. 创建账户\n";
        console::out << "3. 修改账户权限/密码\n";
        console::out << "0. 返回\n";
        const int choice = promptInt("请选择：");
        if (choice == 0) {
            return;
        }
        if (choice == 1) {
            printUsers(app_.admin().listUsers(currentUser()));
            pause();
        } else if (choice == 2) {
            try {
                const std::string username = prompt("用户名（字母开头）：");
                const std::string password = promptPassword();
                const std::string fullName = prompt("姓名：");
                console::out << "角色：1 员工  2 老板  3 财务\n";
                const int roleChoice = promptInt("角色：");
                Role role = Role::Employee;
                if (roleChoice == 2) {
                    role = Role::Boss;
                } else if (roleChoice == 3) {
                    role = Role::Finance;
                }
                const int level = promptInt("账户级别（1-3）：");
                const User user = app_.admin().createUser(
                    currentUser(), username, password, fullName, role, level,
                    makeRequestKey());
                printSuccess("已创建账户 " + user.username + "（" +
                             roleLabel(user.role) + "）");
                pause();
            } catch (const ConflictError& error) {
                printError(error.what());
                printInfo("如该账户是刚才创建成功的，可在“3. 修改账户权限/密码”中修改；"
                          "否则请换一个用户名。");
                pause();
            } catch (const AppError& error) {
                printError(error.what());
                printInfo("本次没有创建账户；可以直接重新选择“2. 创建账户”重试。");
                pause();
            }
        } else if (choice == 3) {
            editAccount();
        } else {
            printError("没有这个菜单项。");
            pause();
        }
    }
}

void ConsoleUI::editAccount() {
    const auto users = app_.admin().listUsers(currentUser());
    printUsers(users);
    const long long userId = promptInt("要修改的账户编号（0 取消）：");
    if (userId == 0) {
        return;
    }

    const User* target = nullptr;
    for (const User& user : users) {
        if (user.id == userId) {
            target = &user;
            break;
        }
    }
    if (target == nullptr) {
        printError("没有这个账户编号。");
        pause();
        return;
    }

    console::out << "当前账户：" << target->username << "，姓名：" << target->fullName
                 << "，权限：" << roleLabel(target->role)
                 << "，级别：" << target->accountLevel
                 << "，状态：" << (target->active ? "启用" : "停用") << "\n";

    Role role = target->role;
    while (true) {
        console::out << "新权限：1 员工  2 老板  3 财务  0 保持当前\n";
        const int choice = promptInt("新权限：");
        if (choice == 0) {
            break;
        }
        if (choice == 1) {
            role = Role::Employee;
            break;
        }
        if (choice == 2) {
            role = Role::Boss;
            break;
        }
        if (choice == 3) {
            role = Role::Finance;
            break;
        }
        printError("请输入 0、1、2 或 3。");
    }

    const std::string levelText = promptOptional(
        "新级别（1-3，回车保持 " + std::to_string(target->accountLevel) + "）：");
    const int level = levelText.empty() ? target->accountLevel
                                        : parseInt(levelText, "账户级别");
    if (level < 1 || level > 3) {
        throw ValidationError("账户级别必须是 1、2 或 3。");
    }

    const std::string activeText = promptOptional(
        "状态（1 启用 / 0 停用，回车保持当前）：");
    bool active = target->active;
    if (!activeText.empty()) {
        if (activeText != "0" && activeText != "1") {
            throw ValidationError("状态只能是 0 或 1。");
        }
        active = activeText == "1";
    }

    const std::string fullName = promptOptional(
        "姓名（回车保持 " + target->fullName + "）：");
    const std::string nameValue = fullName.empty() ? target->fullName : fullName;
    const std::string newPassword = promptPassword("新密码（回车保持当前密码）：");

    try {
        const User updated = app_.admin().updateUser(
            currentUser(), userId, nameValue, role, level, active, newPassword,
            makeRequestKey());
        printSuccess("已修改账户 " + updated.username + "（" + roleLabel(updated.role) +
                     "，级别 " + std::to_string(updated.accountLevel) + "）");
    } catch (const AppError& error) {
        printError(error.what());
    }
    pause();
}

void ConsoleUI::projectsMenu() {
    while (true) {
        clearScreen();
        printUserHeader();
        console::out << "1. 查看项目\n";
        console::out << "2. 创建项目\n";
        console::out << "3. 修改项目\n";
        console::out << "0. 返回\n";
        const int choice = promptInt("请选择：");
        if (choice == 0) {
            return;
        }
        if (choice == 1) {
            printProjects(app_.admin().listProjects(currentUser()));
            pause();
        } else if (choice == 2) {
            const std::string code = prompt("项目编号（如 PRJ-004）：");
            const std::string name = prompt("项目名称：");
            const int level = promptInt("项目级别（1-3）：");
            const Project project = app_.admin().createProject(
                currentUser(), code, name, level, makeRequestKey());
            printSuccess("已创建项目 " + project.code + " " + project.name);
            pause();
        } else if (choice == 3) {
            printProjects(app_.admin().listProjects(currentUser()));
            const long long projectId = promptInt("要修改的项目编号（0 取消）：");
            if (projectId == 0) {
                continue;
            }
            const Project project = app_.admin().getProject(currentUser(), projectId);
            const std::string name = promptOptional("新名称（回车保持 " + project.name + "）：");
            const std::string levelText =
                promptOptional("新级别（回车保持 " + std::to_string(project.level) + "）：");
            const std::string nameValue = name.empty() ? project.name : name;
            const int levelValue = levelText.empty() ? project.level : parseInt(levelText, "项目级别");
            const Project updated = app_.admin().updateProject(
                currentUser(), projectId, nameValue, levelValue, makeRequestKey());
            printSuccess("已修改项目 " + updated.code + " " + updated.name);
            pause();
        } else {
            printError("没有这个菜单项。");
            pause();
        }
    }
}

void ConsoleUI::statsMenu() {
    const User& actor = currentUser();
    const std::string start = promptOptional("开始日期（回车不限）：");
    const std::string end = promptOptional("结束日期（回车不限）：");
    console::out << "统计维度：1 员工  2 项目  3 类别\n";
    const int groupChoice = promptInt("统计维度：");
    std::string groupBy = "employee";
    if (groupChoice == 2) {
        groupBy = "project";
    } else if (groupChoice == 3) {
        groupBy = "category";
    }

    std::optional<long long> employeeId;
    if (actor.role != Role::Employee) {
        employeeId = chooseEmployee();
    }
    const auto projectId = chooseProject();
    const std::string category = promptOptional("类别（回车不限）：");

    const StatsResult result = app_.analytics().stats(
        actor, start, end, employeeId, projectId, category, groupBy);
    printStats(result);
    pause();
}

void ConsoleUI::balanceOverview() {
    const User& actor = currentUser();
    const auto employees = app_.admin().listEmployees(actor);
    std::vector<std::vector<std::string>> rows;
    for (const User& employee : employees) {
        const long long balance = app_.records().employeeBalance(actor, employee.id);
        rows.push_back({std::to_string(employee.id),
                        employee.fullName,
                        employee.username,
                        std::to_string(employee.accountLevel),
                        employee.active ? "启用" : "停用",
                        formatMoney(balance)});
    }
    printTable({"ID", "姓名", "用户名", "账户级别", "状态", "余额"}, rows);
    console::out << "公司账面余额：" << formatMoneyYuan(app_.analytics().companyBalance(actor))
              << "\n";
    app_.audit().log(actor, "查看员工余额", "账本", "", "成功",
                     "查看 " + std::to_string(employees.size()) + " 名员工的余额");
    pause();
}

void ConsoleUI::reportsMenu() {
    const Role role = currentUser().role;
    while (true) {
        clearScreen();
        printUserHeader();
        console::out << "1. 查看异常报告\n";
        if (role == Role::Finance) {
            console::out << "2. 提交异常报告\n";
        }
        console::out << "0. 返回\n";
        const int choice = promptInt("请选择：");
        if (choice == 0) {
            return;
        }
        if (choice == 1) {
            printReports(app_.reports().list(currentUser()));
            pause();
        } else if (role == Role::Finance && choice == 2) {
            createReport();
        } else {
            printError("没有这个菜单项。");
            pause();
        }
    }
}

void ConsoleUI::createReport() {
    const User& actor = currentUser();
    const auto records = app_.records().list(actor, RecordFilter{});
    if (records.empty()) {
        printInfo("当前没有可报告的记录。");
        pause();
        return;
    }
    printRecords(records, true);
    const std::string idsText = prompt("关联记录编号（逗号分隔）：");
    const std::vector<long long> ids = parseIds(idsText, "记录编号");
    const std::string description = prompt("异常描述：");
    const AnomalyReport report = app_.reports().create(
        actor, ids, description, makeRequestKey());
    printSuccess("已提交异常报告 #" + std::to_string(report.id));
    pause();
}

void ConsoleUI::logsMenu() {
    const User& actor = currentUser();
    LogFilter filter;
    const std::string start = promptOptional("开始日期（回车不限）：");
    const std::string end = promptOptional("结束日期（回车不限）：");
    const auto range = normalizeDateRange(start, end);
    filter.start = range.first;
    filter.end = range.second;
    filter.action = promptOptional("操作名称（回车不限）：");
    filter.result = promptOptional("结果（成功/失败/拒绝，回车不限）：");
    printLogs(app_.logs().list(actor, filter));
    pause();
}

void ConsoleUI::printTable(const std::vector<std::string>& headers,
                           const std::vector<std::vector<std::string>>& rows) const {
    if (headers.empty()) {
        return;
    }
    std::vector<std::size_t> widths(headers.size(), 0);
    for (std::size_t i = 0; i < headers.size(); ++i) {
        widths[i] = std::max<std::size_t>(6, utf8DisplayWidth(headers[i]));
    }
    for (const auto& row : rows) {
        for (std::size_t i = 0; i < headers.size() && i < row.size(); ++i) {
            const std::string cell = shortText(row[i], 36);
            widths[i] = std::max(widths[i], utf8DisplayWidth(cell));
        }
    }

    const auto border = [&]() {
        console::out << '+';
        for (std::size_t width : widths) {
            console::out << repeat('-', width + 2) << '+';
        }
        console::out << '\n';
    };

    border();
    console::out << '|';
    for (std::size_t i = 0; i < headers.size(); ++i) {
        console::out << ' ' << padRight(headers[i], widths[i]) << " |";
    }
    console::out << '\n';
    border();
    if (rows.empty()) {
        console::out << '|';
        for (std::size_t i = 0; i < widths.size(); ++i) {
            const std::string cell = i == 0 ? "（无记录）" : "";
            console::out << ' ' << padRight(cell, widths[i]) << " |";
        }
        console::out << '\n';
    } else {
        for (const auto& row : rows) {
            console::out << '|';
            for (std::size_t i = 0; i < headers.size(); ++i) {
                const std::string cell = i < row.size() ? shortText(row[i], 36) : "";
                console::out << ' ' << padRight(cell, widths[i]) << " |";
            }
            console::out << '\n';
        }
    }
    border();
}

void ConsoleUI::printRecords(const std::vector<Record>& records, bool showOwner) const {
    std::vector<std::string> headers = {"ID", "时间", "类别", "金额", "说明", "预算"};
    if (showOwner) {
        headers.insert(headers.begin() + 2, "员工");
    }
    std::vector<std::vector<std::string>> rows;
    for (const Record& record : records) {
        std::vector<std::string> row = {
            std::to_string(record.id),
            record.occurredAt,
        };
        if (showOwner) {
            row.push_back(record.ownerName);
        }
        row.push_back(record.category);
        row.push_back(formatMoney(record.amountCents));
        row.push_back(record.description.empty() ? "-" : record.description);
        row.push_back(budgetLinkText(record));
        rows.push_back(row);
    }
    printTable(headers, rows);
}

void ConsoleUI::printBudgets(const std::vector<Budget>& budgets,
                             const std::string& mode) const {
    std::vector<std::string> headers;
    if (mode == "boss") {
        headers = {"优先级", "ID", "申请人", "账级", "项目", "项级", "额度", "已执行", "状态", "提交时间"};
    } else if (mode == "finance") {
        headers = {"ID", "申请人", "项目", "额度", "已执行", "状态", "提交时间"};
    } else {
        headers = {"ID", "项目", "额度", "已执行", "状态", "提交时间", "审批信息"};
    }
    std::vector<std::vector<std::string>> rows;
    for (const Budget& budget : budgets) {
        std::vector<std::string> row;
        if (mode == "boss") {
            row = {std::to_string(budget.priorityScore()),
                   std::to_string(budget.id),
                   budget.applicantName,
                   std::to_string(budget.applicantLevel),
                   budget.projectName,
                   std::to_string(budget.projectLevel),
                   formatMoney(budget.amountCents),
                   formatMoney(budget.executedCents),
                   budgetStatusLabel(budget.status),
                   budget.submittedAt};
        } else if (mode == "finance") {
            row = {std::to_string(budget.id),
                   budget.applicantName,
                   budget.projectName,
                   formatMoney(budget.amountCents),
                   formatMoney(budget.executedCents),
                   budgetStatusLabel(budget.status),
                   budget.submittedAt};
        } else {
            row = {std::to_string(budget.id),
                   budget.projectName,
                   formatMoney(budget.amountCents),
                   formatMoney(budget.executedCents),
                   budgetStatusLabel(budget.status),
                   budget.submittedAt,
                   budgetDecisionText(budget)};
        }
        rows.push_back(row);
    }
    printTable(headers, rows);
}

void ConsoleUI::printUsers(const std::vector<User>& users) const {
    std::vector<std::vector<std::string>> rows;
    for (const User& user : users) {
        rows.push_back({std::to_string(user.id),
                        user.username,
                        user.fullName,
                        roleLabel(user.role),
                        std::to_string(user.accountLevel),
                        user.active ? "启用" : "停用",
                        user.createdAt});
    }
    printTable({"ID", "用户名", "姓名", "角色", "级别", "状态", "创建时间"}, rows);
}

void ConsoleUI::printProjects(const std::vector<Project>& projects) const {
    std::vector<std::vector<std::string>> rows;
    for (const Project& project : projects) {
        rows.push_back({std::to_string(project.id),
                        project.code,
                        project.name,
                        std::to_string(project.level),
                        project.active ? "启用" : "停用"});
    }
    printTable({"ID", "编号", "名称", "级别", "状态"}, rows);
}

void ConsoleUI::printReports(const std::vector<AnomalyReport>& reports) const {
    std::vector<std::vector<std::string>> rows;
    for (const AnomalyReport& report : reports) {
        rows.push_back({std::to_string(report.id),
                        report.reporterName,
                        joinIds(report.recordIds),
                        report.description,
                        report.createdAt});
    }
    printTable({"ID", "报告人", "关联记录", "描述", "提交时间"}, rows);
}

void ConsoleUI::printLogs(const std::vector<OperationLog>& logs) const {
    std::vector<std::vector<std::string>> rows;
    for (const OperationLog& log : logs) {
        std::string actorRole = log.actorRole;
        if (actorRole == "employee" || actorRole == "boss" || actorRole == "finance") {
            actorRole = roleLabel(roleFromDb(actorRole));
        }
        rows.push_back({std::to_string(log.id),
                        log.createdAt,
                        log.actorName,
                        actorRole,
                        log.action,
                        log.objectType + (log.objectId.empty() ? "" : " #" + log.objectId),
                        log.result,
                        log.detail});
    }
    printTable({"ID", "时间", "操作者", "角色", "操作", "对象", "结果", "详情"}, rows);
}

void ConsoleUI::printStats(const StatsResult& result) const {
    console::out << "统计维度：" << result.groupBy << "\n";
    console::out << "记录数：" << result.summary.count
              << "  收入：" << formatMoneyYuan(result.summary.incomeCents)
              << "  支出：" << formatMoneyYuan(result.summary.expenseCents)
              << "  净额：" << formatMoneyYuan(result.summary.netCents) << "\n";
    std::vector<std::vector<std::string>> rows;
    for (const StatsRow& row : result.rows) {
        rows.push_back({row.key,
                        std::to_string(row.count),
                        formatMoney(row.incomeCents),
                        formatMoney(row.expenseCents),
                        formatMoney(row.netCents)});
    }
    printTable({"分组", "记录数", "收入", "支出", "净额"}, rows);
}

void ConsoleUI::printBudgetDetail(const Budget& budget) const {
    console::out << "------------------------------------------------------------\n";
    console::out << "预算申请 #" << budget.id << "\n";
    console::out << "申请人：" << budget.applicantName << "（账户级别 " << budget.applicantLevel
              << "）\n";
    console::out << "项目：" << budget.projectName << "（项目级别 " << budget.projectLevel
              << "）\n";
    console::out << "优先级分数：" << budget.priorityScore() << "\n";
    console::out << "申请额度：" << formatMoneyYuan(budget.amountCents) << "\n";
    console::out << "已执行：" << formatMoneyYuan(budget.executedCents)
              << "  剩余：" << formatMoneyYuan(budget.remainingCents()) << "\n";
    console::out << "状态：" << budgetStatusLabel(budget.status) << "\n";
    console::out << "用途：" << budget.purpose << "\n";
    console::out << "提交时间：" << budget.submittedAt << "\n";
    console::out << "审批信息：" << budgetDecisionText(budget) << "\n";
    console::out << "------------------------------------------------------------\n";
}

void ConsoleUI::printSuccess(const std::string& message) const {
    console::out << "[成功] " << message << "\n";
}

void ConsoleUI::printInfo(const std::string& message) const {
    console::out << "[提示] " << message << "\n";
}

void ConsoleUI::printError(const std::string& message) const {
    console::out << "[错误] " << message << "\n";
}

void ConsoleUI::pause() const {
    console::out << "按回车继续...";
    std::string line;
    std::getline(std::cin, line);
}

void ConsoleUI::clearScreen() const {
    for (int i = 0; i < 40; ++i) {
        console::out << '\n';
    }
}

std::string ConsoleUI::prompt(const std::string& label) {
    console::out << label;
    std::string line;
    if (!std::getline(std::cin, line)) {
        throw InputClosed();
    }
    return trim(console::fromConsole(line));
}

std::string ConsoleUI::promptOptional(const std::string& label) {
    return prompt(label);
}

std::string ConsoleUI::promptPassword(const std::string& label) {
#ifdef _WIN32
    if (!_isatty(_fileno(stdin))) {
        return prompt(label);
    }
    console::out << label;
    std::string password;
    while (true) {
        const int ch = _getch();
        if (ch == 13) {
            console::out << '\n';
            break;
        }
        if (ch == 8) {
            if (!password.empty()) {
                password.pop_back();
                console::out << "\b \b";
            }
            continue;
        }
        if (ch == 3) {
            throw AppError("输入已取消。");
        }
        if (ch >= 32 && ch <= 126) {
            password.push_back(static_cast<char>(ch));
            console::out << '*';
        }
    }
    return console::fromConsole(password);
#else
    return prompt(label);
#endif
}

int ConsoleUI::promptInt(const std::string& label) {
    while (true) {
        const std::string text = prompt(label);
        try {
            return parseInt(text, "输入");
        } catch (const AppError& error) {
            printError(error.what());
        }
    }
}

std::optional<BudgetStatus> ConsoleUI::promptBudgetStatus(bool allowAll) {
    console::out << "预算状态：";
    if (allowAll) {
        console::out << "0 全部  ";
    }
    console::out << "1 待审批  2 已批准  3 已拒绝  4 部分执行  5 已执行\n";
    while (true) {
        const int choice = promptInt("状态：");
        if (allowAll && choice == 0) {
            return std::nullopt;
        }
        switch (choice) {
            case 1:
                return BudgetStatus::Pending;
            case 2:
                return BudgetStatus::Approved;
            case 3:
                return BudgetStatus::Rejected;
            case 4:
                return BudgetStatus::Partial;
            case 5:
                return BudgetStatus::Executed;
            default:
                printError("请输入 1 至 5。");
        }
    }
}

std::string ConsoleUI::promptDirection() {
    while (true) {
        const int choice = promptInt("方向（0 全部 / 1 收入 / 2 支出）：");
        if (choice == 0) {
            return "";
        }
        if (choice == 1) {
            return "income";
        }
        if (choice == 2) {
            return "expense";
        }
        printError("请输入 0、1 或 2。");
    }
}

std::optional<long long> ConsoleUI::chooseEmployee() {
    const auto employees = app_.admin().listEmployees(currentUser());
    if (employees.empty()) {
        return std::nullopt;
    }
    std::vector<std::vector<std::string>> rows;
    for (const User& user : employees) {
        rows.push_back({std::to_string(user.id),
                        user.fullName,
                        user.username,
                        std::to_string(user.accountLevel),
                        user.active ? "启用" : "停用"});
    }
    printTable({"ID", "姓名", "用户名", "账户级别", "状态"}, rows);
    const int choice = promptInt("员工编号（0 表示全部）：");
    if (choice == 0) {
        return std::nullopt;
    }
    for (const User& user : employees) {
        if (user.id == choice) {
            return user.id;
        }
    }
    throw ValidationError("没有这个员工编号。");
}

std::optional<long long> ConsoleUI::chooseProject() {
    const auto projects = app_.admin().listProjects(currentUser());
    if (projects.empty()) {
        return std::nullopt;
    }
    printProjects(projects);
    const int choice = promptInt("项目编号（0 表示全部/不选）：");
    if (choice == 0) {
        return std::nullopt;
    }
    for (const Project& project : projects) {
        if (project.id == choice) {
            return project.id;
        }
    }
    throw ValidationError("没有这个项目编号。");
}

std::string ConsoleUI::promptDateTime(const std::string& label,
                                      const std::string& defaultValue) {
    while (true) {
        const std::string text = prompt(label + " [" + defaultValue + "]：");
        try {
            return text.empty() ? defaultValue : normalizeTimestamp(text, label);
        } catch (const AppError& error) {
            printError(error.what());
        }
    }
}

std::string ConsoleUI::promptCategory(const std::string& defaultValue) {
    console::out << "常用类别：";
    for (std::size_t i = 0; i < kCategories.size(); ++i) {
        if (i > 0) {
            console::out << "、";
        }
        console::out << kCategories[i];
    }
    console::out << "\n";
    while (true) {
        const std::string text = prompt("类别 [" + defaultValue + "]：");
        const std::string value = text.empty() ? defaultValue : text;
        if (!value.empty()) {
            return value;
        }
        printError("类别不能为空。");
    }
}

std::optional<long long> ConsoleUI::promptBudgetLink(
    std::optional<long long> currentBudget) {
    if (currentBudget.has_value()) {
        console::out << "当前关联预算：#" << *currentBudget << "\n";
        const std::string text = promptOptional(
            "预算编号（回车保留，0 取消关联，其他数字改为新预算）：");
        if (text.empty()) {
            return currentBudget;
        }
        if (text == "0") {
            return std::nullopt;
        }
        return parseLongLong(text, "预算编号");
    }
    const std::string text = promptOptional("关联预算编号（回车不关联）：");
    if (text.empty() || text == "0") {
        return std::nullopt;
    }
    return parseLongLong(text, "预算编号");
}

std::string ConsoleUI::budgetDecisionText(const Budget& budget) {
    if (!budget.decidedByName.empty()) {
        std::string text = budget.decidedByName;
        if (budget.decidedAt.has_value()) {
            text += " " + *budget.decidedAt;
        }
        if (budget.rejectionReason.has_value() && !budget.rejectionReason->empty()) {
            text += "：" + *budget.rejectionReason;
        }
        return text;
    }
    if (budget.status == BudgetStatus::Pending) {
        return "待老板审批";
    }
    return "-";
}

}  // namespace ledger
