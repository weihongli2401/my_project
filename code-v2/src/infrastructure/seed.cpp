#include "ledger/infrastructure/seed.h"

#include <utility>

namespace ledger::infrastructure {

namespace {

core::Result<domain::User> createUser(application::UnitOfWork& unitOfWork,
                                      application::PasswordHasher& hasher,
                                      application::Clock& clock,
                                      const std::string& username,
                                      const std::string& password,
                                      const std::string& fullName,
                                      domain::Role role,
                                      int accountLevel) {
    auto hash = hasher.hash(password);
    if (!hash) {
        return core::Result<domain::User>::failure(hash.error());
    }
    domain::User user;
    user.username = username;
    user.fullName = fullName;
    user.role = role;
    user.accountLevel = accountLevel;
    user.active = true;
    user.createdAt = clock.now();
    return unitOfWork.users().create(user, hash.value());
}

core::Status createProject(application::UnitOfWork& unitOfWork,
                           application::Clock& clock,
                           const std::string& code,
                           const std::string& name,
                           int level) {
    domain::Project project;
    project.code = code;
    project.name = name;
    project.level = level;
    project.active = true;
    project.createdAt = clock.now();
    auto created = unitOfWork.projects().create(project);
    if (!created) {
        return core::Status::failure(created.error());
    }
    return core::ok();
}

}  // namespace

core::Status seedDefaults(application::UnitOfWorkFactory& unitOfWorkFactory,
                          application::PasswordHasher& passwordHasher,
                          application::Clock& clock) {
    auto unitOfWork = unitOfWorkFactory.create();
    if (!unitOfWork) {
        return core::Status::failure(unitOfWork.error());
    }
    auto begin = unitOfWork.value()->begin();
    if (!begin) {
        return begin;
    }

    auto users = unitOfWork.value()->users().list();
    if (!users) {
        unitOfWork.value()->rollback();
        return core::Status::failure(users.error());
    }
    if (!users.value().empty()) {
        return unitOfWork.value()->commit();
    }

    const auto failAndRollback = [&](const core::Error& error) {
        unitOfWork.value()->rollback();
        return core::Status::failure(error);
    };

    auto boss = createUser(*unitOfWork.value(), passwordHasher, clock, "boss",
                           "Boss@123", "王老板", domain::Role::Boss, 3);
    if (!boss) {
        return failAndRollback(boss.error());
    }
    auto finance = createUser(*unitOfWork.value(), passwordHasher, clock, "finance",
                              "Finance@123", "李财务", domain::Role::Finance, 2);
    if (!finance) {
        return failAndRollback(finance.error());
    }
    auto alice = createUser(*unitOfWork.value(), passwordHasher, clock, "alice",
                            "Alice@123", "张小明", domain::Role::Employee, 2);
    if (!alice) {
        return failAndRollback(alice.error());
    }
    auto bob = createUser(*unitOfWork.value(), passwordHasher, clock, "bob",
                          "Bob@123", "李小红", domain::Role::Employee, 1);
    if (!bob) {
        return failAndRollback(bob.error());
    }

    auto project1 = createProject(*unitOfWork.value(), clock, "PRJ-001", "市场推广", 2);
    if (!project1) {
        unitOfWork.value()->rollback();
        return project1;
    }
    auto project2 = createProject(*unitOfWork.value(), clock, "PRJ-002", "产品研发", 3);
    if (!project2) {
        unitOfWork.value()->rollback();
        return project2;
    }
    auto project3 = createProject(*unitOfWork.value(), clock, "PRJ-003", "行政运营", 1);
    if (!project3) {
        unitOfWork.value()->rollback();
        return project3;
    }

    return unitOfWork.value()->commit();
}

}  // namespace ledger::infrastructure
