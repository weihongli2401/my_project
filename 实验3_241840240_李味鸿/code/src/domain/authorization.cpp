#include "ledger/domain/authorization.h"

namespace ledger::domain {

bool AuthorizationPolicy::allows(const User& actor,
                                 Permission permission,
                                 std::optional<UserId> ownerId) {
    if (!actor.active) {
        return false;
    }

    if (actor.role == Role::Employee) {
        switch (permission) {
            case Permission::ViewOwnRecords:
                return !ownerId.has_value() || *ownerId == actor.id;
            case Permission::CreateRecord:
                return true;
            case Permission::UpdateOwnRecord:
                return ownerId.has_value() && *ownerId == actor.id;
            case Permission::SubmitBudget:
            case Permission::ViewOwnBudgets:
            case Permission::ViewOwnLogs:
            case Permission::ViewOwnStats:
                return true;
            default:
                return false;
        }
    }

    if (actor.role == Role::Boss) {
        switch (permission) {
            case Permission::ViewAllRecords:
            case Permission::ViewAllBudgets:
            case Permission::ReviewBudget:
            case Permission::ViewAllLogs:
            case Permission::ViewOwnLogs:
            case Permission::ManageAccounts:
            case Permission::ManageProjects:
            case Permission::ViewAllAnomalyReports:
            case Permission::ViewAllStats:
            case Permission::ViewCompanyBalance:
                return true;
            default:
                return false;
        }
    }

    if (actor.role == Role::Finance) {
        switch (permission) {
            case Permission::ViewAllRecords:
            case Permission::ViewAllBudgets:
            case Permission::ViewAllLogs:
            case Permission::ViewOwnLogs:
            case Permission::CreateAnomalyReport:
            case Permission::ViewOwnAnomalyReports:
            case Permission::ViewAllStats:
            case Permission::ViewCompanyBalance:
                return true;
            default:
                return false;
        }
    }

    return false;
}

core::Status AuthorizationPolicy::require(const User& actor,
                                          Permission permission,
                                          std::optional<UserId> ownerId) {
    if (allows(actor, permission, ownerId)) {
        return core::ok();
    }
    return core::fail(core::ErrorCode::PermissionDenied,
                      "当前用户没有权限执行该操作：" + permissionName(permission));
}

}  // namespace ledger::domain
