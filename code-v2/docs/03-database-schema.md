# 03 · 数据库 Schema

## 1. 基本信息

- 数据库：SQLite 3。
- 默认文件：`data/ledger-v2.db`。
- 初始化：`SqliteDatabase::open` 打开连接后执行 `initializeSchema()`。
- 当前 schema 版本：`schema_meta.schema_version = 1`。
- 金额：`INTEGER`，单位“分”，有符号。
- 时间：`TEXT`，格式 `YYYY-MM-DD HH:MM:SS`。
- 主键：`INTEGER PRIMARY KEY AUTOINCREMENT`。
- 外键：`PRAGMA foreign_keys = ON`。
- 不提供业务删除：schema 中没有 `deleted_at`，应用层也不提供 DELETE 用例。

## 2. 表

### users

| 列 | 类型 | 约束 | 说明 |
|---|---|---|---|
| id | INTEGER | PK | 账户 ID |
| username | TEXT | NOT NULL, UNIQUE, NOCASE | 登录名 |
| password_hash | TEXT | NOT NULL | 密码散列 |
| password_salt | TEXT | NOT NULL | 随机盐 |
| full_name | TEXT | NOT NULL | 显示名 |
| role | TEXT | CHECK employee/boss/finance | 角色 |
| account_level | INTEGER | CHECK 1–3 | 账户级别 |
| active | INTEGER | CHECK 0/1 | 是否启用 |
| created_at | TEXT | NOT NULL | 创建时间 |
| created_by | INTEGER | FK users(id) | 创建人；自注册可为空 |

### projects

| 列 | 类型 | 约束 | 说明 |
|---|---|---|---|
| id | INTEGER | PK | 项目 ID |
| code | TEXT | NOT NULL, UNIQUE, NOCASE | 项目编号 |
| name | TEXT | NOT NULL | 项目名 |
| level | INTEGER | CHECK 1–3 | 项目级别 |
| active | INTEGER | CHECK 0/1 | 是否启用 |
| created_at | TEXT | NOT NULL | 创建时间 |
| created_by | INTEGER | FK users(id) | 创建人 |

### budgets

| 列 | 类型 | 约束 | 说明 |
|---|---|---|---|
| id | INTEGER | PK | 预算 ID |
| applicant_id | INTEGER | FK users(id) | 申请人 |
| project_id | INTEGER | FK projects(id) | 项目 |
| amount_cents | INTEGER | CHECK >0 | 批准额度/申请额度 |
| executed_cents | INTEGER | CHECK >=0 | 已执行金额 |
| purpose | TEXT | NOT NULL | 用途 |
| status | TEXT | CHECK 五状态 | 预算状态 |
| submitted_at | TEXT | NOT NULL | 提交时间 |
| created_at | TEXT | NOT NULL | 创建时间 |
| updated_at | TEXT | NOT NULL | 更新时间 |

### records

| 列 | 类型 | 约束 | 说明 |
|---|---|---|---|
| id | INTEGER | PK | 记录 ID |
| owner_id | INTEGER | FK users(id) | 归属员工 |
| category | TEXT | NOT NULL | 类别 |
| amount_cents | INTEGER | NOT NULL | 有符号金额 |
| occurred_at | TEXT | NOT NULL | 发生时间 |
| description | TEXT | NOT NULL DEFAULT '' | 说明 |
| budget_id | INTEGER | FK budgets(id), NULL | 可选预算关联 |
| created_at | TEXT | NOT NULL | 创建时间 |
| updated_at | TEXT | NOT NULL | 更新时间 |

### approvals

| 列 | 类型 | 约束 | 说明 |
|---|---|---|---|
| id | INTEGER | PK | 审批 ID |
| budget_id | INTEGER | NOT NULL, UNIQUE, FK budgets(id) | 一预算一审批 |
| approver_id | INTEGER | FK users(id) | 审批人 |
| decision | TEXT | CHECK approved/rejected | 审批结果 |
| reason | TEXT | NOT NULL DEFAULT '' | 拒绝理由/意见 |
| decided_at | TEXT | NOT NULL | 审批时间 |

### anomaly_reports

| 列 | 类型 | 约束 | 说明 |
|---|---|---|---|
| id | INTEGER | PK | 报告 ID |
| reporter_id | INTEGER | FK users(id) | 财务 |
| record_ids | TEXT | NOT NULL | 逗号分隔记录 ID；后续可改 JSON |
| description | TEXT | NOT NULL | 异常描述 |
| created_at | TEXT | NOT NULL | 提交时间 |

### operation_logs

| 列 | 类型 | 约束 | 说明 |
|---|---|---|---|
| id | INTEGER | PK | 日志 ID |
| actor_id | INTEGER | FK users(id), NULL | 操作者；登录失败可为空 |
| actor_name | TEXT | NOT NULL | 操作者显示名 |
| actor_role | TEXT | NOT NULL | 角色代码或“未知” |
| action | TEXT | NOT NULL | 操作名称 |
| object_type | TEXT | NOT NULL | 对象类型 |
| object_id | TEXT | NOT NULL DEFAULT '' | 对象 ID |
| result | TEXT | NOT NULL | 成功/失败/拒绝 |
| detail | TEXT | NOT NULL DEFAULT '' | 详情 |
| before_json | TEXT | NOT NULL DEFAULT '' | 修改前快照 |
| after_json | TEXT | NOT NULL DEFAULT '' | 修改后快照 |
| created_at | TEXT | NOT NULL | 时间 |

### idempotency_keys

| 列 | 类型 | 约束 | 说明 |
|---|---|---|---|
| key | TEXT | PK | 请求键 |
| actor_id | INTEGER | FK users(id), NULL | 发起人；注册可为空 |
| action | TEXT | NOT NULL | 操作名 |
| created_at | TEXT | NOT NULL | 时间 |

### schema_meta

| 列 | 类型 | 约束 | 说明 |
|---|---|---|---|
| key | TEXT | PK | 元数据键 |
| value | TEXT | NOT NULL | 元数据值 |

## 3. 索引

| 索引 | 目的 |
|---|---|
| idx_records_owner_time | 员工账本按时间查询 |
| idx_records_budget | 预算执行额汇总 |
| idx_budgets_applicant_status | 员工预算/待审批 |
| idx_budgets_project | 按项目查询/统计 |
| idx_logs_time | 日志时间过滤 |
| idx_logs_actor | 员工只能看自己日志 |
| idx_reports_reporter | 财务看自己的报告 |

## 4. 关系

```text
users 1 ── * records
users 1 ── * budgets
projects 1 ── * budgets
budgets 1 ── 0..1 approvals
records * ── 0..1 budgets
users 1 ── * anomaly_reports
users 1 ── * operation_logs
```

## 5. 事务边界

- 一个写用例一个事务；
- 预算审批：更新 `budgets` + 插入 `approvals` + 写 `operation_logs`；
- 记录新增/修改：写 `records` + 重算 `budgets` + 写 `operation_logs`；
- 注册/创建账户：写 `users` + 写 `operation_logs` + 写 `idempotency_keys`（如有请求键）。

## 6. 迁移策略

- `schema_meta.schema_version` 当前为 `1`；
- 后续变更只在 `initializeSchema` 中追加幂等迁移；
- 禁止在迁移中删除业务数据；
- 迁移失败必须整体回滚；
- 旧 `code/` 的 `ledger.db` 不自动迁移，v2 使用新文件。

## 7. 当前实现状态

- 建表：已实现；
- 外键：已启用；
- 索引：已创建；
- Repository SQL：已实现（User/Project/Record/Budget/Approval/Report/Log）；
- 种子数据：已实现（boss/finance/alice/bob + 三个项目）；
- 事务：BEGIN IMMEDIATE / COMMIT / ROLLBACK；
- WAL：尚未启用，后续按需要评估；
- 数据库删除/业务删除：不提供。
