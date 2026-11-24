# UML 与 code-v2 代码对应说明

## 1. 文件清单

本次按原图的四种类型重画，没有改变 UML 类型：

| 类型 | PlantUML 源文件 | 渲染图 |
|---|---|---|
| 类图 | [UML类图.puml](UML类图.puml) | [UML类图.png](UML类图.png) |
| 包图 | [UML包图.puml](UML包图.puml) | [UML包图.png](UML包图.png) |
| 用例图 | [UML用例图.puml](UML用例图.puml) | [UML用例图.png](UML用例图.png) |
| 时序图 | [UML时序图.puml](UML时序图.puml) | [UML时序图.png](UML时序图.png) |

- 图针对的是 `code-v2/` 的新分层实现，不是旧 `code/`。
- 源文件是 PlantUML；PNG 由 PlantUML 1.2024.3 + Java 21 渲染。
- 旧 `UML图/` 保留原样，没有覆盖。

---

## 2. 类图与代码对应

### 2.1 类图的画法

类图是“核心类视图”，不是把每个 DTO、每个枚举、每个私有函数都画进去；否则图会不可读。图中保留：

- 领域实体和关键领域规则；
- 应用服务、端口、UnitOfWork；
- 基础设施实现；
- 控制台入口。

DTO、枚举、过滤条件和私有辅助函数在 `docs/05-file-class-function-reference.md` 中有完整说明。

### 2.2 类/接口映射

#### core

| UML 元素 | 代码位置 | 说明 |
|---|---|---|
| `Result` | `include/ledger/core/result.h` | `Result<T>` / `Status`，业务失败不靠异常 |
| `Money` | `include/ledger/core/money.h` / `src/core/money.cpp` | 以“分”为内部单位，解析/格式化金额 |

#### domain

| UML 元素 | 代码位置 | 说明 |
|---|---|---|
| `User` | `include/ledger/domain/entities.h` | 账户、角色、级别、启用状态 |
| `Project` | 同上 | 项目编号、名称、级别 |
| `Record` | 同上 | 有符号收支、归属员工、可选预算 |
| `Budget` | 同上 | 申请额度、已执行额、五状态 |
| `Approval` | 同上 | 审批人、决定、理由 |
| `AnomalyReport` | 同上 | 报告人、关联记录 ID、描述 |
| `OperationLog` | 同上 | 操作者、动作、对象、结果、前后 JSON |
| `BudgetStateMachine` | `include/ledger/domain/budget_state_machine.h` / `src/domain/budget_state_machine.cpp` | 批准/拒绝/按执行额推导状态 |
| `AuthorizationPolicy` | `include/ledger/domain/authorization.h` / `src/domain/authorization.cpp` | 唯一权限矩阵；类图为了简洁未画全部依赖 |

类图还省略了 `Role`、`BudgetStatus`、`ApprovalDecision`、`RecordDirection` 和 `Validation`，它们分别位于 `enums.h` 和 `validation.h`。

#### application

| UML 元素 | 代码位置 | 说明 |
|---|---|---|
| `ApplicationServices` | `include/ledger/application/services.h` / `src/application/services.cpp` | 组合根，按顺序构造并暴露各服务 |
| `AuthService` | 同上 | 登录/注册/登出 |
| `AdminService` | 同上 | 账户、项目、员工列表 |
| `RecordService` | 同上 | 收支新增/修改/查询/余额 |
| `BudgetService` | 同上 | 预算提交/审批/查询/优先级 |
| `BudgetExecutionService` | 同上 | 按关联支出重算执行额和状态 |
| `ReportService` | 同上 | 异常报告提交/查询 |
| `AnalyticsService` | 同上 | 统计、公司余额、员工余额 |
| `LogService` | 同上 | 日志查询、操作类型 |
| `AuditService` | 同上 | 向当前 UnitOfWork 追加审计日志 |
| `UnitOfWork` | `include/ledger/application/ports.h` | 事务 + 7 个 Repository 访问器 |
| `UnitOfWorkFactory` | 同上 | 创建 UnitOfWork |
| `UserRepository` 等 7 个 Repository | 同上 | 领域数据访问端口 |
| `PasswordHasher` / `Clock` | 同上 | 密码散列、时间抽象 |

`AuthService` 等服务的构造依赖 `UnitOfWorkFactory`、`PasswordHasher`、`Clock`；类图中的依赖箭头对应这些构造/调用关系。

#### infrastructure

| UML 元素 | 代码位置 | 说明 |
|---|---|---|
| `SqliteUnitOfWork` | `include/ledger/infrastructure/sqlite_unit_of_work.h` / `src/infrastructure/sqlite_unit_of_work.cpp` | BEGIN IMMEDIATE / COMMIT / ROLLBACK；持有 7 个 Repository |
| `SqliteUnitOfWorkFactory` | 同上 | 创建 SqliteUnitOfWork |
| `SqliteUserRepository` | 同上 | 类图中作为 7 个 Repository 实现的代表 |
| `SqliteDatabase` | `include/ledger/infrastructure/sqlite_database.h` / `src/infrastructure/sqlite_database.cpp` | 打开数据库、schema、外键 |
| `Sha256PasswordHasher` | `include/ledger/infrastructure/sha256_password_hasher.h` / `src/infrastructure/sha256_password_hasher.cpp` | 加盐迭代 SHA-256 |
| `SystemClock` | `include/ledger/infrastructure/system_clock.h` / `src/infrastructure/system_clock.cpp` | 系统时间 |

类图只画了 `SqliteUserRepository` 代表；其余 6 个实现同样是 `Sqlite*Repository`，在图中用注释说明，避免图过大。实际代码中 7 个实现分别对应 `users/projects/records/budgets/approvals/anomaly_reports/operation_logs`。

#### presentation

| UML 元素 | 代码位置 | 说明 |
|---|---|---|
| `ConsoleApp` | `include/ledger/presentation/console_app.h` / `src/presentation/console_app.cpp` | 登录/注册/员工/老板/财务菜单 |
| `ConsoleIO` | `include/ledger/presentation/console_io.h` | 输入输出抽象 |
| `StdConsoleIO` | `src/presentation/console_io.cpp` | 编码转换、密码输入、EOF |

### 2.3 类图关系说明

- **组合（实心菱形）**：`ApplicationServices` 持有各服务；`SqliteUnitOfWork` 持有 Repository 实现。
- **实现（空心三角 + 虚线）**：`SqliteUnitOfWork` 实现 `UnitOfWork`；`SqliteUnitOfWorkFactory` 实现 `UnitOfWorkFactory`；`SqliteUserRepository` 实现 `UserRepository`；`Sha256PasswordHasher` 实现 `PasswordHasher`；`SystemClock` 实现 `Clock`；`StdConsoleIO` 实现 `ConsoleIO`。
- **依赖（虚线箭头）**：服务依赖 `UnitOfWork`、`PasswordHasher`、`BudgetStateMachine`、`BudgetExecutionService`；`ConsoleApp` 依赖 `ApplicationServices` 和 `ConsoleIO`。
- **领域关联**：一个用户拥有多条记录/预算/日志/报告；预算最多一条审批；记录最多关联一个预算。

---

## 3. 包图与代码对应

| UML 包 | 代码目录/文件 | 职责 |
|---|---|---|
| `presentation` | `include/ledger/presentation/`、`src/presentation/` | 控制台 UI，不直接访问数据库 |
| `application.services` | `services.h/.cpp` | 用例编排、权限、事务、审计 |
| `application.ports` | `ports.h` | Repository、UnitOfWork、Hasher、Clock 接口 |
| `application.dto` | `dto.h` | 请求/响应/Summary |
| `domain.entities` | `entities.h`、`enums.h`、`filters.h` | 实体、枚举、过滤条件 |
| `domain.budget state machine` | `budget_state_machine.h/.cpp` | 预算状态转换 |
| `domain.authorization` | `authorization.h/.cpp` | 权限矩阵 |
| `domain.validation` | `validation.h/.cpp` | 用户名/密码/项目/文本校验 |
| `core.result / error` | `error.h`、`result.h` | 错误模型 |
| `core.money / timestamp` | `money.h`、`timestamp.h` | 金额、时间、查询范围 |
| `infrastructure.sqlite` | `sqlite_database.*`、`sqlite_unit_of_work.*` | SQL、连接、事务、Repository |
| `infrastructure.security` | `sha256_password_hasher.*` | 密码散列 |
| `infrastructure.system` | `system_clock.*` | 系统时钟 |
| `infrastructure.seed` | `seed.*` | 默认账户和项目 |
| `main.cpp` | `src/main.cpp` | 参数、编码、DB、seed、服务装配 |

包图表达的依赖规则：

```text
presentation -> application -> domain -> core
infrastructure -> application.ports / domain
main -> presentation / application / infrastructure
```

- `application` 不依赖 `presentation` 和 `infrastructure`；
- `domain` 不依赖 `application`；
- `core` 不依赖任何其它层；
- SQL 只在 `infrastructure.sqlite`。

这与 `docs/02-architecture.md` 的分层约束一致。

---

## 4. 用例图与代码对应

### 4.1 参与者与菜单

| 参与者 | 代码入口 |
|---|---|
| 访客 | `ConsoleApp::loginScreen()` / `registerScreen()` |
| 员工 | `ConsoleApp::employeeMenu()` |
| 老板 | `ConsoleApp::bossMenu()` |
| 财务 | `ConsoleApp::financeMenu()` |

### 4.2 用例映射

| 用例 | 控制台方法 | 应用服务 |
|---|---|---|
| 登录 | `loginScreen` | `AuthService::login` |
| 注册账号 | `registerScreen` | `AuthService::registerUser` |
| 查看本人账本 | `queryRecords` | `RecordService::queryRecords` |
| 新增收支记录 | `addRecord` | `RecordService::createRecord` |
| 修改本人记录 | `editRecord` | `RecordService::updateRecord` |
| 查看本人余额 | `queryRecords` 尾部 | `RecordService::employeeBalance` |
| 提交预算申请 | `submitBudget` | `BudgetService::submitBudget` |
| 查看本人预算 | `budgetsMenu` / `queryBudgets` | `BudgetService::queryBudgets` |
| 本人统计分析 | `statsMenu` | `AnalyticsService::stats` |
| 查看本人操作日志 | `logsMenu` | `LogService::queryLogs` |
| 查看全部账本 | `queryRecords` | `RecordService::queryRecords` |
| 查看全部预算 | `queryBudgets` | `BudgetService::queryBudgets` |
| 审批预算 | `reviewBudget` | `BudgetService::reviewBudget` + `BudgetStateMachine` |
| 账户管理 | `accountsMenu` / `editAccount` | `AdminService::listUsers/createUser/updateUser` |
| 项目管理 | `projectsMenu` | `AdminService::listProjects/createProject/updateProject` |
| 全公司统计分析 | `statsMenu` | `AnalyticsService::stats` |
| 查看异常报告 | `reportsMenu` | `ReportService::queryReports` |
| 查看全部操作日志 | `logsMenu` | `LogService::queryLogs` |
| 查看员工余额一览 | `balanceOverview` | `AdminService::listEmployees` + `AnalyticsService::employeeBalance` |
| 提交异常报告 | `createReport` | `ReportService::createReport` |
| 查看本人异常报告 | `reportsMenu` | `ReportService::queryReports` |

### 4.3 为什么审批用 `extend`

旧图把“批准”和“拒绝”画成同时 `include` 到“审批预算”，这会导致语义上“一次审批必须同时批准和拒绝”。

新图改为：

```text
批准预算 --<<extend>>--> 审批预算
拒绝预算 --<<extend>>--> 审批预算
```

表示审批是基用例，批准/拒绝是二选一的扩展分支。这与 `BudgetService::reviewBudget` 的实际逻辑一致：

```text
Pending --approve--> Approved
Pending --reject---> Rejected
其他状态 -> Conflict
```

---

## 5. 时序图与代码对应

时序图选择“预算提交 → 审批 → 关联支出 → 执行重算”这条主链，因为它同时覆盖：

- 事务边界；
- 权限/状态校验；
- 预算状态机；
- 审计日志；
- 预算执行额重算。

### 5.1 消息映射

| 时序图消息 | 实际代码 |
|---|---|
| `submitBudget(actor, request)` | `BudgetService::submitBudget` |
| `reviewBudget(actor, request)` | `BudgetService::reviewBudget` |
| `createRecord(actor, request)` | `RecordService::createRecord` |
| `recalculate(uow, budgetId)` | `BudgetExecutionService::recalculate` |
| `approve(Pending)` / `reject(Pending)` | `BudgetStateMachine::approve/reject` |
| `fromExecution(budget)` | `BudgetStateMachine::fromExecution` |
| `begin/commit/rollback` | `UnitOfWork` / `SqliteUnitOfWork` |
| `projects().findById` | `SqliteProjectRepository::findById` |
| `budgets().findById/create/update` | `SqliteBudgetRepository` |
| `approvals().create` | `SqliteApprovalRepository::create` |
| `records().create` | `SqliteRecordRepository::create` |
| `budgets().sumExecuted` | `SqliteBudgetRepository::sumExecuted` |
| `logs().append` | `SqliteLogRepository::append` |
| `AuditService::record` | `AuditService::record` |

### 5.2 事务说明

图中的事务是简化表示。实际代码由 `inTransaction` 完成：

```text
create UnitOfWork
  -> begin()
  -> body(uow)
  -> commit()
  -> 失败则 rollback()
```

`submitBudget`、`reviewBudget`、`createRecord` 都会在同一事务内写：

- 业务表；
- `approvals`（审批时）；
- `operation_logs`。

因此图里的“日志”和“业务数据”不是两个独立事务。

### 5.3 预算执行重算

关联支出时：

```text
records.create(... budget_id ...)
  -> BudgetExecutionService::recalculate(uow, budgetId)
  -> budgets.sumExecuted(budgetId)       // SUM(-amount_cents)
  -> BudgetStateMachine::fromExecution() // Approved/Partial/Executed
  -> budgets.update(executed, status)
```

这就是类图中 `RecordService --> BudgetExecutionService` 和 `BudgetExecutionService --> BudgetStateMachine` 的代码依据。

---

## 6. 与旧 UML 的主要差异

| 项目 | 旧图问题 | 新图处理 |
|---|---|---|
| 对应用代码 | 旧图面向旧 `code/`，没有 v2 的 ports/UnitOfWork/服务分层 | 全部按 `code-v2/` 的实际类和方法重画 |
| 审批用例 | 批准/拒绝同时 `include`，语义错误 | 改为 `extend`，明确二选一 |
| 类图 | 关系不能体现 UnitOfWork、Repository 端口、审计 | 增加 UnitOfWork/Factory/Repository 端口、AuditService、BudgetExecutionService |
| 包图 | 依赖方向不清晰 | 明确 `presentation -> application -> domain -> core`，`infrastructure` 实现端口 |
| 时序图 | 未体现事务、审批表、日志、执行重算 | 按时序展示 begin/commit、approvals、operation_logs、recalculate |
| 图与文档 | 图、README、docs 各说各话 | 本文件给出逐项映射，和 docs/02、docs/05 对齐 |

---

## 7. 重新生成

### 方式一：使用 PlantUML CLI

```bash
java -jar plantuml.jar -tpng -charset UTF-8 UML类图.puml
java -jar plantuml.jar -tpng -charset UTF-8 UML包图.puml
java -jar plantuml.jar -tpng -charset UTF-8 UML用例图.puml
java -jar plantuml.jar -tpng -charset UTF-8 UML时序图.puml
```

### 方式二：VS Code PlantUML 插件

安装 `jebbs.plantuml` 后打开 `.puml`，使用预览/导出 PNG。

本次实际使用的渲染器是：

```text
PlantUML 1.2024.3
Java 21
```

类图使用 PlantUML 默认布局；如果本机装有 Graphviz，也可以改用 Graphviz 布局。包图/用例图/时序图不依赖外部 Graphviz。

---

## 8. 看图时的注意点

1. **类图是核心视图**：只画关键类，DTO/枚举/Validation 的完整列表在 `docs/05`。
2. **7 个 Repository 实现只画了一个代表**：`SqliteUserRepository`，其余 6 个实现同名规则；类图下方有注释。
3. **时序图是主链**：没有展开登录、查询、统计、异常报告；这些在用例图和 `ConsoleApp` 方法表里对应。
4. **状态机是唯一入口**：任何预算状态变化都应经过 `BudgetStateMachine`，服务层不要直接改 `status`。
5. **审计和业务同事务**：这是 v2 相比旧代码最重要的结构改进之一；时序图里的 `AuditService` 不是事后异步日志。

---

## 9. 代码入口索引

| 内容 | 文件 |
|---|---|
| 服务实现 | `src/application/services.cpp` |
| 端口/DTO/服务声明 | `include/ledger/application/` |
| 领域实体/状态机/权限 | `include/ledger/domain/` |
| SQLite 与 Repository | `src/infrastructure/sqlite_unit_of_work.cpp` |
| 控制台菜单 | `src/presentation/console_app.cpp` |
| 组合根 | `src/main.cpp` |
| 详细类/函数说明 | `docs/05-file-class-function-reference.md` |
| 架构约束 | `docs/02-architecture.md` |
