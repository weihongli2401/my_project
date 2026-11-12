#include "audit.h"

#include <sstream>

#include "common.h"

namespace ledger {

AuditLogger::AuditLogger(Database& database) : database_(database) {}

void AuditLogger::log(const std::optional<User>& actor,
                      const std::string& action,
                      const std::string& objectType,
                      const std::string& objectId,
                      const std::string& result,
                      const std::string& detail,
                      const std::string& beforeJson,
                      const std::string& afterJson,
                      const std::string& actorName,
                      const std::string& actorRole) {
    const std::string displayName = actor ? actor->fullName : (actorName.empty() ? "未知用户" : actorName);
    const std::string roleValue = actor ? roleToDb(actor->role) : (actorRole.empty() ? "未知" : actorRole);

    auto statement = database_.prepare(
        "INSERT INTO operation_logs ("
        "actor_id, actor_name, actor_role, action, object_type, object_id, "
        "result, detail, before_json, after_json, created_at"
        ") VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
    if (actor) {
        statement.bind(1, actor->id);
    } else {
        statement.bindNull(1);
    }
    statement.bind(2, displayName);
    statement.bind(3, roleValue);
    statement.bind(4, action);
    statement.bind(5, objectType);
    statement.bind(6, objectId);
    statement.bind(7, result);
    statement.bind(8, detail);
    statement.bind(9, beforeJson);
    statement.bind(10, afterJson);
    statement.bind(11, nowTimestamp());
    statement.step();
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
        stream << '"' << jsonEscape(field.first) << "\":\""
               << jsonEscape(field.second) << '"';
    }
    stream << '}';
    return stream.str();
}

}  // namespace ledger
