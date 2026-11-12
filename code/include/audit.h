#pragma once

#include <initializer_list>
#include <optional>
#include <string>
#include <utility>

#include "database.h"
#include "models.h"

namespace ledger {

class AuditLogger {
public:
    explicit AuditLogger(Database& database);

    void log(const std::optional<User>& actor,
             const std::string& action,
             const std::string& objectType,
             const std::string& objectId,
             const std::string& result,
             const std::string& detail,
             const std::string& beforeJson = "",
             const std::string& afterJson = "",
             const std::string& actorName = "",
             const std::string& actorRole = "");

private:
    Database& database_;
};

std::string auditJson(
    std::initializer_list<std::pair<std::string, std::string>> fields);

}  // namespace ledger
