#include "services.h"

#include <optional>

#include "common.h"
#include "row_mappers.h"
#include "security.h"
#include "validation_helpers.h"

namespace ledger {

AdminService::AdminService(Database& database, AuditLogger& audit)
    : database_(database), audit_(audit) {}

User AdminService::createUser(const User& actor,
                              const std::string& username,
                              const std::string& password,
                              const std::string& fullName,
                              Role role,
                              int accountLevel,
                              const std::string& requestKey) {
    requireBoss(actor);
    const std::string usernameValue = validation::username(username);
    const std::string passwordValue = validation::password(password);
    const std::string nameValue = validation::requireText(fullName, "姓名", 40);
    if (accountLevel < 1 || accountLevel > 3) {
        throw ValidationError("账户级别必须是 1、2 或 3。");
    }

    auto existing = database_.prepare("SELECT id FROM users WHERE username = ? COLLATE NOCASE");
    existing.bind(1, usernameValue);
    if (existing.step()) {
        throw ConflictError("该用户名已经存在。");
    }

    const std::string salt = generateSalt();
    const std::string hash = security::hashPassword(passwordValue, salt);
    const std::string createdAt = nowTimestamp();

    Transaction transaction(database_);
    consumeRequestKey(database_, requestKey, actor.id, "创建账户");
    auto insert = database_.prepare(
        "INSERT INTO users (username, password_hash, password_salt, full_name, "
        "role, account_level, active, created_at, created_by) "
        "VALUES (?, ?, ?, ?, ?, ?, 1, ?, ?)");
    insert.bind(1, usernameValue);
    insert.bind(2, hash);
    insert.bind(3, salt);
    insert.bind(4, nameValue);
    insert.bind(5, roleToDb(role));
    insert.bind(6, accountLevel);
    insert.bind(7, createdAt);
    insert.bind(8, actor.id);
    insert.step();

    const long long userId = database_.lastInsertId();
    auto query = database_.prepare(
        "SELECT id, username, full_name, role, account_level, active, created_at "
        "FROM users WHERE id = ?");
    query.bind(1, userId);
    query.step();
    User user = rows::user(query);

    audit_.log(actor, "创建账户", "用户", std::to_string(userId), "成功",
               "创建" + roleLabel(role) + "账户 " + usernameValue, "",
               auditJson({{"username", usernameValue},
                          {"full_name", nameValue},
                          {"role", roleToDb(role)},
                          {"account_level", std::to_string(accountLevel)}}));
    transaction.commit();
    return user;
}

std::vector<User> AdminService::listUsers(const User& actor) {
    requireBoss(actor);
    auto statement = database_.prepare(
        "SELECT id, username, full_name, role, account_level, active, created_at "
        "FROM users ORDER BY role, account_level DESC, id");
    std::vector<User> users;
    while (statement.step()) {
        users.push_back(rows::user(statement));
    }
    audit_.log(actor, "查询账户", "用户", "", "成功",
               "查询到 " + std::to_string(users.size()) + " 个账户");
    return users;
}

std::vector<User> AdminService::listEmployees(const User& actor) {
    requireStaff(actor);
    auto statement = database_.prepare(
        "SELECT id, username, full_name, role, account_level, active, created_at "
        "FROM users WHERE role = 'employee' AND active = 1 "
        "ORDER BY account_level DESC, id");
    std::vector<User> users;
    while (statement.step()) {
        users.push_back(rows::user(statement));
    }
    return users;
}

User AdminService::updateUser(const User& actor,
                              long long userId,
                              const std::string& fullName,
                              Role role,
                              int accountLevel,
                              bool active,
                              const std::string& newPassword,
                              const std::string& requestKey) {
    requireBoss(actor);
    const std::string nameValue = validation::requireText(fullName, "姓名", 40);
    if (accountLevel < 1 || accountLevel > 3) {
        throw ValidationError("账户级别必须是 1、2 或 3。");
    }
    if (userId == actor.id && (role != Role::Boss || !active)) {
        throw ValidationError("不能取消自己的老板权限或停用自己的账户。");
    }
    const std::string passwordValue =
        newPassword.empty() ? std::string() : validation::password(newPassword);

    Transaction transaction(database_);
    auto query = database_.prepare(
        "SELECT id, username, full_name, role, account_level, active, created_at "
        "FROM users WHERE id = ?");
    query.bind(1, userId);
    if (!query.step()) {
        throw NotFoundError("账户不存在。");
    }
    User before = rows::user(query);
    consumeRequestKey(database_, requestKey, actor.id, "修改账户");

    auto update = database_.prepare(
        "UPDATE users SET full_name = ?, role = ?, account_level = ?, active = ? "
        "WHERE id = ?");
    update.bind(1, nameValue);
    update.bind(2, roleToDb(role));
    update.bind(3, accountLevel);
    update.bind(4, active ? 1 : 0);
    update.bind(5, userId);
    update.step();

    if (!passwordValue.empty()) {
        const std::string salt = generateSalt();
        const std::string hash = security::hashPassword(passwordValue, salt);
        auto passwordUpdate = database_.prepare(
            "UPDATE users SET password_hash = ?, password_salt = ? WHERE id = ?");
        passwordUpdate.bind(1, hash);
        passwordUpdate.bind(2, salt);
        passwordUpdate.bind(3, userId);
        passwordUpdate.step();
    }

    auto updatedQuery = database_.prepare(
        "SELECT id, username, full_name, role, account_level, active, created_at "
        "FROM users WHERE id = ?");
    updatedQuery.bind(1, userId);
    updatedQuery.step();
    User after = rows::user(updatedQuery);

    audit_.log(actor, "修改账户", "用户", std::to_string(userId), "成功",
               "修改账户 " + before.username,
               auditJson({{"full_name", before.fullName},
                          {"role", roleToDb(before.role)},
                          {"account_level", std::to_string(before.accountLevel)},
                          {"active", before.active ? "1" : "0"}}),
               auditJson({{"full_name", after.fullName},
                          {"role", roleToDb(after.role)},
                          {"account_level", std::to_string(after.accountLevel)},
                          {"active", after.active ? "1" : "0"},
                          {"password_changed", passwordValue.empty() ? "0" : "1"}}));
    transaction.commit();
    return after;
}

User AdminService::findUserByUsername(const std::string& username) {
    auto statement = database_.prepare(
        "SELECT id, username, full_name, role, account_level, active, created_at "
        "FROM users WHERE username = ? COLLATE NOCASE");
    statement.bind(1, username);
    if (!statement.step()) {
        throw NotFoundError("用户不存在。");
    }
    return rows::user(statement);
}

Project AdminService::createProject(const User& actor,
                                    const std::string& code,
                                    const std::string& name,
                                    int level,
                                    const std::string& requestKey) {
    requireBoss(actor);
    const std::string codeValue = validation::projectCode(code);
    const std::string nameValue = validation::requireText(name, "项目名称", 60);
    if (level < 1 || level > 3) {
        throw ValidationError("项目级别必须是 1、2 或 3。");
    }

    auto existing = database_.prepare("SELECT id FROM projects WHERE code = ? COLLATE NOCASE");
    existing.bind(1, codeValue);
    if (existing.step()) {
        throw ConflictError("该项目编号已经存在。");
    }

    Transaction transaction(database_);
    consumeRequestKey(database_, requestKey, actor.id, "创建项目");
    auto insert = database_.prepare(
        "INSERT INTO projects (code, name, level, active, created_at, created_by) "
        "VALUES (?, ?, ?, 1, ?, ?)");
    insert.bind(1, codeValue);
    insert.bind(2, nameValue);
    insert.bind(3, level);
    insert.bind(4, nowTimestamp());
    insert.bind(5, actor.id);
    insert.step();
    const long long projectId = database_.lastInsertId();

    auto query = database_.prepare(
        "SELECT id, code, name, level, active, created_at FROM projects WHERE id = ?");
    query.bind(1, projectId);
    query.step();
    Project project = rows::project(query);

    audit_.log(actor, "创建项目", "项目", std::to_string(projectId), "成功",
               "创建项目 " + codeValue + " " + nameValue, "",
               auditJson({{"code", codeValue},
                          {"name", nameValue},
                          {"level", std::to_string(level)}}));
    transaction.commit();
    return project;
}

Project AdminService::updateProject(const User& actor,
                                    long long projectId,
                                    const std::string& name,
                                    int level,
                                    const std::string& requestKey) {
    requireBoss(actor);
    const std::string nameValue = validation::requireText(name, "项目名称", 60);
    if (level < 1 || level > 3) {
        throw ValidationError("项目级别必须是 1、2 或 3。");
    }

    Transaction transaction(database_);
    auto query = database_.prepare(
        "SELECT id, code, name, level, active, created_at FROM projects WHERE id = ?");
    query.bind(1, projectId);
    if (!query.step()) {
        throw NotFoundError("项目不存在。");
    }
    Project before = rows::project(query);
    consumeRequestKey(database_, requestKey, actor.id, "修改项目");

    auto update = database_.prepare("UPDATE projects SET name = ?, level = ? WHERE id = ?");
    update.bind(1, nameValue);
    update.bind(2, level);
    update.bind(3, projectId);
    update.step();

    auto updatedQuery = database_.prepare(
        "SELECT id, code, name, level, active, created_at FROM projects WHERE id = ?");
    updatedQuery.bind(1, projectId);
    updatedQuery.step();
    Project project = rows::project(updatedQuery);

    audit_.log(actor, "修改项目", "项目", std::to_string(projectId), "成功",
               "修改项目 " + before.code,
               auditJson({{"name", before.name}, {"level", std::to_string(before.level)}}),
               auditJson({{"name", nameValue}, {"level", std::to_string(level)}}));
    transaction.commit();
    return project;
}

std::vector<Project> AdminService::listProjects(const User& actor, bool includeInactive) {
    if (!actor.active) {
        throw PermissionDenied("请先登录。");
    }
    std::string sql =
        "SELECT id, code, name, level, active, created_at FROM projects";
    if (!includeInactive) {
        sql += " WHERE active = 1";
    }
    sql += " ORDER BY level DESC, code";
    auto statement = database_.prepare(sql);
    std::vector<Project> projects;
    while (statement.step()) {
        projects.push_back(rows::project(statement));
    }
    return projects;
}

Project AdminService::getProject(const User& actor, long long projectId) {
    if (!actor.active) {
        throw PermissionDenied("请先登录。");
    }
    auto statement = database_.prepare(
        "SELECT id, code, name, level, active, created_at FROM projects WHERE id = ?");
    statement.bind(1, projectId);
    if (!statement.step()) {
        throw NotFoundError("项目不存在。");
    }
    return rows::project(statement);
}

}  // namespace ledger
