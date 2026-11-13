#pragma once

#include <optional>
#include <string>
#include <vector>

#include "ledger/application/services.h"
#include "ledger/presentation/console_io.h"

namespace ledger::presentation {

// 控制台应用。所有业务调用都经过 ApplicationServices；
// 本类不直接访问 SQLite，也不实现权限/状态规则。
class ConsoleApp {
public:
    ConsoleApp(ConsoleIO& io,
               application::ApplicationServices& services,
               std::string version,
               std::string databasePath,
               bool databaseReady);

    int run();

private:
    const domain::User& currentUser() const;

    bool loginScreen();
    void registerScreen();
    void logout();

    void employeeMenu();
    void bossMenu();
    void financeMenu();

    void queryRecords();
    void addRecord();
    void editRecord();

    void budgetsMenu();
    void queryBudgets();
    void submitBudget();
    void reviewBudget();

    void accountsMenu();
    void editAccount();
    void projectsMenu();

    void statsMenu();
    void reportsMenu();
    void createReport();
    void logsMenu();
    void balanceOverview();

    std::string prompt(const std::string& label);
    std::string promptOptional(const std::string& label);
    int promptInt(const std::string& label);
    std::optional<long long> promptOptionalId(const std::string& label);
    domain::Role promptRole();
    std::optional<domain::BudgetStatus> promptBudgetStatus(bool allowAll);
    std::optional<domain::RecordDirection> promptDirection();
    std::optional<domain::UserId> chooseEmployee();
    std::optional<domain::ProjectId> chooseProject();
    std::string promptDateTime(const std::string& label,
                               const std::string& defaultValue);

    void printTable(const std::vector<std::string>& headers,
                    const std::vector<std::vector<std::string>>& rows) const;
    void printRecords(const std::vector<application::RecordSummary>& records,
                      bool showOwner) const;
    void printBudgets(const std::vector<application::BudgetSummary>& budgets,
                      bool showApplicant) const;
    void printUsers(const std::vector<domain::User>& users) const;
    void printProjects(const std::vector<domain::Project>& projects) const;
    void printReports(const std::vector<application::ReportSummary>& reports) const;
    void printLogs(const std::vector<domain::OperationLog>& logs) const;
    void printStats(const application::StatsSummary& stats) const;
    void printError(const core::Error& error) const;
    void printStatus(const core::Status& status) const;
    void printBanner() const;
    void pause() const;

    ConsoleIO& io_;
    application::ApplicationServices& services_;
    std::string version_;
    std::string databasePath_;
    bool databaseReady_;
    std::optional<domain::User> current_;
};

}  // namespace ledger::presentation
