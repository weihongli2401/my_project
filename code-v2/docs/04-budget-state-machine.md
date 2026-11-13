# 04 · 预算状态机

## 1. 五种状态

| 代码 | 中文 | 含义 |
|---|---|---|
| pending | 待审批 | 员工已提交，等待老板处理 |
| approved | 已批准 | 老板批准，尚未有实际支出 |
| rejected | 已拒绝 | 老板拒绝，终态 |
| partial | 部分执行 | 已批准，累计支出小于批准额度 |
| executed | 已执行 | 累计支出达到或超过批准额度 |

## 2. 审批转换

| 当前 | 动作 | 结果 | 前置条件 |
|---|---|---|---|
| pending | approve | approved | 操作者是老板 |
| pending | reject | rejected | 操作者是老板，理由必填 |
| approved | approve | 冲突 | 已审批 |
| rejected | approve | 冲突 | 终态 |
| partial | approve | 冲突 | 已审批 |
| executed | approve | 冲突 | 已审批 |
| pending | reject | rejected | 理由必填 |
| approved/partial/executed | reject | 冲突 | 已审批 |

代码入口：

```cpp
BudgetStateMachine::approve(current);
BudgetStateMachine::reject(current);
```

## 3. 执行状态推导

触发：关联支出新增、修改、解除关联。

设：

- `A` = 批准额度（`budget.amount`）；
- `E` = 关联负数支出绝对值之和（`budget.executed`）。

| 条件 | 结果 |
|---|---|
| E = 0 | approved |
| 0 < E < A | partial |
| E >= A | executed |

代码入口：

```cpp
BudgetStateMachine::fromExecution(budget);
```

### 是否允许回退

允许按当前累计额重新推导：

- 已执行 -> 部分执行：支出被改小或解除关联，使 E 回落到 `< A`；
- 部分执行 -> 已批准：全部关联支出被解除，E = 0；
- 已拒绝/待审批不参与执行推导。

需求只禁止“已执行/已批准回到待审批”，不禁止执行额回退。这里采用“状态由当前事实推导”的口径，避免展示的执行额与状态不一致。

## 4. 金额与预算的关系

- 预算批准本身不改变员工余额或公司余额；
- 只有实际支出记录写入账本后，才影响余额；
- 预算批准不预留额度；
- 公司余额不足只作为老板的参考，不阻止审批、不自动拒绝；
- 预算执行状态是事实汇总，不是系统做出的财务决策。

## 5. 优先级

当存在多项待审批预算时，老板列表按以下顺序排序：

1. 优先级分数 `P = 账户级别 + 项目级别`，高者优先；
2. P 相同，账户级别高者优先；
3. 仍相同，项目级别高者优先；
4. 仍相同，提交时间早者优先；
5. 仍相同，ID 小者优先。

注意：

- 优先级只影响展示顺序；
- 不自动批准/拒绝；
- 不占用公司余额；
- 不替代老板决策。

## 6. 非法状态示例

| 操作 | 结果 |
|---|---|
| 对 rejected 再 reject | Conflict |
| 对 rejected 再 approve | Conflict |
| 对 approved 再 approve | Conflict |
| 对 pending 执行额推导 | Conflict |
| 预算金额 <= 0 执行推导 | Validation |
| 对执行中的预算直接改 status | 禁止，必须走状态机 |

## 7. 服务层职责

- `BudgetService::reviewBudget`：权限、理由、状态机、审批记录、日志、事务；
- `BudgetExecutionService::recalculate`：汇总关联支出、调用 `fromExecution`、更新预算、日志由调用方写；
- `RecordService`：记录写入后调用执行重算；
- 任何服务不得直接 `budget.status = ...`，必须经过状态机。
