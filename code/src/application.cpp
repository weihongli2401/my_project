#include "services.h"

#include <sqlite3.h>

#include <optional>
#include <string>

#include "common.h"
#include "security.h"

namespace ledger {

void requireEmployee(const User& actor) {
    if (!actor.active) {
        throw PermissionDenied("请先登录。");
    }
    if (actor.role != Role::Employee) {
        throw PermissionDenied("只有员工可以执行该操作。");
    }
}

void requireBoss(const User& actor) {
    if (!actor.active) {
        throw PermissionDenied("请先登录。");
    }
    if (actor.role != Role::Boss) {
        throw PermissionDenied("只有老板可以执行该操作。");
    }
}

void requireFinance(const User& actor) {
    if (!actor.active) {
        throw PermissionDenied("请先登录。");
    }
    if (actor.role != Role::Finance) {
        throw PermissionDenied("只有财务可以执行该操作。");
    }
}

void requireStaff(const User& actor) {
    if (!actor.active) {
        throw PermissionDenied("请先登录。");
    }
    if (actor.role != Role::Boss && actor.role != Role::Finance) {
        throw PermissionDenied("只有老板或财务可以执行该操作。");
    }
}

void requireEmployeeOrStaff(const User& actor) {
    if (!actor.active) {
        throw PermissionDenied("请先登录。");
    }
}

void consumeRequestKey(Database& database,
                       const std::string& key,
                       long long actorId,
                       const std::string& action) {
    if (key.empty()) {
        return;
    }
    sqlite3_stmt* statement = nullptr;
    const int prepareResult = sqlite3_prepare_v2(
        database.raw(),
        "INSERT INTO idempotency_keys (key, actor_id, action, created_at) "
        "VALUES (?, ?, ?, ?)",
        -1,
        &statement,
        nullptr);
    if (prepareResult != SQLITE_OK) {
        throw AppError("重复请求检查失败。");
    }
    sqlite3_bind_text(statement, 1, key.c_str(), -1, SQLITE_TRANSIENT);
    if (actorId > 0) {
        sqlite3_bind_int64(statement, 2, actorId);
    } else {
        sqlite3_bind_null(statement, 2);
    }
    sqlite3_bind_text(statement, 3, action.c_str(), -1, SQLITE_TRANSIENT);
    const std::string now = nowTimestamp();
    sqlite3_bind_text(statement, 4, now.c_str(), -1, SQLITE_TRANSIENT);

    const int result = sqlite3_step(statement);
    sqlite3_finalize(statement);
    if ((result & 0xFF) == SQLITE_CONSTRAINT) {
        throw DuplicateRequest("检测到重复提交，本次请求没有重复执行。");
    }
    if (result != SQLITE_DONE) {
        throw AppError("重复请求检查失败。");
    }
}

namespace {

long long insertUser(Database& database,
                     const std::string& username,
                     const std::string& password,
                     const std::string& fullName,
                     Role role,
                     int level,
                     long long createdBy) {
    const std::string salt = generateSalt();
    const std::string hash = security::hashPassword(password, salt);
    auto statement = database.prepare(
        "INSERT INTO users (username, password_hash, password_salt, full_name, "
        "role, account_level, active, created_at, created_by) "
        "VALUES (?, ?, ?, ?, ?, ?, 1, ?, ?)");
    statement.bind(1, username);
    statement.bind(2, hash);
    statement.bind(3, salt);
    statement.bind(4, fullName);
    statement.bind(5, roleToDb(role));
    statement.bind(6, level);
    statement.bind(7, nowTimestamp());
    if (createdBy > 0) {
        statement.bind(8, createdBy);
    } else {
        statement.bindNull(8);
    }
    statement.step();
    return database.lastInsertId();
}

long long insertProject(Database& database,
                        const std::string& code,
                        const std::string& name,
                        int level,
                        long long createdBy) {
    auto statement = database.prepare(
        "INSERT INTO projects (code, name, level, active, created_at, created_by) "
        "VALUES (?, ?, ?, 1, ?, ?)");
    statement.bind(1, code);
    statement.bind(2, name);
    statement.bind(3, level);
    statement.bind(4, nowTimestamp());
    if (createdBy > 0) {
        statement.bind(5, createdBy);
    } else {
        statement.bindNull(5);
    }
    statement.step();
    return database.lastInsertId();
}

}  // namespace

Application::Application(const std::string& databasePath, bool demo)
    : db_(databasePath),
      audit_(db_),
      auth_(db_, audit_),
      admin_(db_, audit_),
      budgets_(db_, audit_),
      records_(db_, audit_, budgets_),
      reports_(db_, audit_),
      analytics_(db_, audit_, records_, budgets_),
      logs_(db_, audit_) {
    db_.initialize();
    seedDefaults(*this, demo);
}

void seedDefaults(Application& app, bool demo) {
    auto countStatement = app.db().prepare("SELECT COUNT(*) FROM users");
    countStatement.step();
    if (countStatement.getInt64(0) > 0) {
        return;
    }

    long long bossId = 0;
    {
        Transaction transaction(app.db());
        bossId = insertUser(app.db(), "boss", "Boss@123", "王老板", Role::Boss, 3, 0);
        insertUser(app.db(), "finance", "Finance@123", "李财务", Role::Finance, 2, bossId);
        insertUser(app.db(), "alice", "Alice@123", "张小明", Role::Employee, 2, bossId);
        insertUser(app.db(), "bob", "Bob@123", "李小红", Role::Employee, 1, bossId);

        insertProject(app.db(), "PRJ-001", "市场推广", 2, bossId);
        insertProject(app.db(), "PRJ-002", "产品研发", 3, bossId);
        insertProject(app.db(), "PRJ-003", "行政运营", 1, bossId);
        transaction.commit();
    }

    if (!demo) {
        return;
    }

    try {
        User boss = app.auth().login("boss", "Boss@123");
        User alice = app.auth().login("alice", "Alice@123");
        User bob = app.auth().login("bob", "Bob@123");
        const std::vector<Project> projects = app.admin().listProjects(alice);
        if (projects.empty()) {
            return;
        }
        const Project project = projects.front();

        Budget aliceBudget = app.budgets().submit(
            alice, project.id, "5000", "客户会议差旅与样品采购");
        app.budgets().approve(boss, aliceBudget.id, "同意，请按预算执行");
        app.records().create(alice, "差旅", "-1200", nowTimestamp(),
                             "客户会议机票", aliceBudget.id);
        app.records().create(alice, "采购", "-320", nowTimestamp(),
                             "客户样品采购", aliceBudget.id);
        app.records().create(alice, "工资", "8000", nowTimestamp(),
                             "本月工资", std::nullopt);
        app.records().create(bob, "办公", "-450", nowTimestamp(),
                             "办公用品", std::nullopt);
        app.budgets().submit(bob, project.id, "3000", "下季度市场活动物料");
    } catch (const AppError&) {
        // 演示数据失败不影响基础账户和项目；基础数据已经提交。
    }
}

}  // namespace ledger
