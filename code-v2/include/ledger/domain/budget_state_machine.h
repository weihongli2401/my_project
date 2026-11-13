#pragma once

#include "ledger/core/result.h"
#include "ledger/domain/entities.h"

namespace ledger::domain {

// 预算审批状态机。所有状态转换必须经过这里，禁止在服务层直接改 status。
class BudgetStateMachine {
public:
    // 待审批 -> 已批准；其他状态返回 Conflict。
    static core::Result<BudgetStatus> approve(BudgetStatus current);

    // 待审批 -> 已拒绝；其他状态返回 Conflict。
    static core::Result<BudgetStatus> reject(BudgetStatus current);

    // 根据当前已执行金额推导执行状态。
    // 仅允许 已批准 / 部分执行 / 已执行 进入执行推导；
    // 累计为 0 -> 已批准，0 < 累计 < 额度 -> 部分执行，累计 >= 额度 -> 已执行。
    static core::Result<BudgetStatus> fromExecution(const Budget& budget);

    // 是否已经过老板审批（无论批准还是拒绝）。
    static bool isReviewFinal(BudgetStatus status);
};

}  // namespace ledger::domain
