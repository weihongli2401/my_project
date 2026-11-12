#pragma once

#include <optional>
#include <string>
#include <vector>

#include "models.h"
#include "services.h"

namespace ledger {

class ConsoleUI {
public:
    explicit ConsoleUI(Application& application);
    int run();

private:
    Application& app_;
    std::optional<User> current_;

    bool loginScreen();
    void registerScreen();
    void employeeMenu();
    void bossMenu();
    void financeMenu();
    void logout();

    void queryRecords();
    void addRecord();
    void editRecord();

    void budgetsMenu();
    void queryBudgets();
    void submitBudget();
    void approveBudget();

    void accountsMenu();
    void editAccount();
    void projectsMenu();
    void statsMenu();
    void balanceOverview();
    void reportsMenu();
    void createReport();
    void logsMenu();

    const User& currentUser() const;
    void printBanner() const;
    void printUserHeader() const;
    void printTable(const std::vector<std::string>& headers,
                    const std::vector<std::vector<std::string>>& rows) const;
    void printRecords(const std::vector<Record>& records, bool showOwner) const;
    void printBudgets(const std::vector<Budget>& budgets, const std::string& mode) const;
    void printUsers(const std::vector<User>& users) const;
    void printProjects(const std::vector<Project>& projects) const;
    void printReports(const std::vector<AnomalyReport>& reports) const;
    void printLogs(const std::vector<OperationLog>& logs) const;
    void printStats(const StatsResult& result) const;
    void printBudgetDetail(const Budget& budget) const;
    void printSuccess(const std::string& message) const;
    void printInfo(const std::string& message) const;
    void printError(const std::string& message) const;
    void pause() const;
    void clearScreen() const;

    std::string prompt(const std::string& label);
    std::string promptOptional(const std::string& label);
    std::string promptPassword(const std::string& label = "密码：");
    int promptInt(const std::string& label);
    std::optional<BudgetStatus> promptBudgetStatus(bool allowAll);
    std::string promptDirection();
    std::optional<long long> chooseEmployee();
    std::optional<long long> chooseProject();
    std::string promptDateTime(const std::string& label, const std::string& defaultValue);
    std::string promptCategory(const std::string& defaultValue);
    std::optional<long long> promptBudgetLink(std::optional<long long> currentBudget);

    static std::string budgetDecisionText(const Budget& budget);
};

}  // namespace ledger
