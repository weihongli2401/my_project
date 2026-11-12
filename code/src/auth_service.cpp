#include "services.h"

#include <optional>

#include "common.h"
#include "row_mappers.h"
#include "security.h"

namespace ledger {

AuthService::AuthService(Database& database, AuditLogger& audit)
    : database_(database), audit_(audit) {}

User AuthService::login(const std::string& username, const std::string& password) {
    const std::string name = trim(username);
    if (name.empty() || password.empty()) {
        audit_.log(std::nullopt, "登录", "会话", "", "失败", "用户名或密码为空",
                   "", "", name.empty() ? "未知用户" : name);
        throw AuthenticationError("请输入用户名和密码。");
    }

    auto statement = database_.prepare(
        "SELECT id, username, full_name, role, account_level, active, created_at, "
        "password_hash, password_salt "
        "FROM users WHERE username = ? COLLATE NOCASE");
    statement.bind(1, name);
    if (!statement.step()) {
        audit_.log(std::nullopt, "登录", "会话", "", "失败", "用户名不存在",
                   "", "", name);
        throw AuthenticationError("用户名或密码错误。");
    }

    User user = rows::user(statement);
    const std::string passwordHash = statement.getText(7);
    const std::string salt = statement.getText(8);

    if (!user.active) {
        audit_.log(user, "登录", "会话", std::to_string(user.id), "失败", "账户已停用");
        throw AuthenticationError("该账户已停用，请联系老板。");
    }
    if (!security::verifyPassword(password, passwordHash, salt)) {
        audit_.log(user, "登录", "会话", std::to_string(user.id), "失败", "密码错误");
        throw AuthenticationError("用户名或密码错误。");
    }

    audit_.log(user, "登录", "会话", std::to_string(user.id), "成功",
               user.fullName + " 登录系统");
    return user;
}

void AuthService::logout(const User& actor) {
    audit_.log(actor, "登出", "会话", std::to_string(actor.id), "成功", "退出登录");
}

}  // namespace ledger
