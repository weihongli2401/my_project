# 05 · 文件 / 类 / 函数行为说明

> 本文件按文件逐个说明“它做什么、类做什么、函数做什么、当前是已实现还是占位”。
> 当前只有 core、domain、SQLite 建表/事务、控制台编码和框架测试是实现的；应用服务和 Repository 是骨架。

## 1. 总表

| 目录 | 职责 | 当前状态 |
|---|---|---|
| include/ledger/core | 错误、Result、金额、时间 | 已实现 |
| include/ledger/domain | 枚举、实体、过滤条件、状态机、权限、校验 | 已实现 |
| include/ledger/application | 端口、DTO、服务接口 | 接口完成，业务占位 |
| include/ledger/infrastructure | SQLite、时钟、密码散列 | 连接/建表/事务实现，Repository 占位 |
| include/ledger/presentation | 控制台 IO、框架外壳 | 已实现 |
| src | 对应实现 | 见下 |
| tests | 框架测试 | 已实现 |

---

## 2. core

### 2.1 `include/ledger/core/error.h`

**文件职责**：定义跨层错误分类和错误对象。

| 名称 | 类型 | 行为 |
|---|---|---|
| `ErrorCode` | enum | 错误分类：Validation、Authentication、PermissionDenied、NotFound、Conflict、DuplicateRequest、NotImplemented、Database、Internal |
| `Error` | struct | 保存 `code`、`message`、`field` |
| `Error::make` | 静态函数 | 构造 Error，移动 message/field |
| `errorCodeName` | 函数 | 把 ErrorCode 转成稳定的英文名，用于日志/调试 |

### 2.2 `include/ledger/core/result.h`

**文件职责**：用 `Result<T>` 表达可预期失败，替代“抛异常/返回空指针/返回错误字符串”的混用。

| 名称 | 类型 | 行为 |
|---|---|---|
| `Unit` | struct | 无返回值成功的占位类型 |
| `Result<T>` | 模板类 | 内部 `std::variant<T, Error>` |
| `Result::success` | 静态函数 | 构造成功结果，移动 T |
| `Result::failure` | 静态函数 | 构造失败结果，移动 Error |
| `hasValue` | 函数 | 是否成功 |
| `operator bool` | 函数 | 同 hasValue，便于 `if (result)` |
| `value()` | 函数（两个重载） | 返回 T；在失败上调用抛 `std::logic_error` |
| `error()` | 函数 | 返回 Error；在成功上调用抛 `std::logic_error` |
| `Status` | 类型别名 | `Result<Unit>` |
| `ok()` | 函数 | 返回成功的 Status |
| `fail<T>` | 函数模板 | 用 code/message/field 构造失败 Result<T> |
| `fail` | 函数 | 构造失败 Status |

设计约束：

- 业务失败必须返回 Result，不抛业务异常；
- `value()`/`error()` 的错误使用是程序 bug，不是业务分支；
- `Result<T>` 的拷贝/移动由 `std::variant` 自动生成；T 为 move-only 时 Result 也可移动。

### 2.3 `include/ledger/core/money.h`

**文件职责**：以整数分表示金额，避免浮点误差。

| 名称 | 类型 | 行为 |
|---|---|---|
| `Money` | 类 | 内部 `long long cents_`，默认 0 |
| `Money::fromCents` | 静态函数 | 直接用分构造 |
| `Money::parse` | 静态函数 | 解析字符串为分；支持负号、逗号、`¥`、`￥`、`元`；拒绝空、非数字、超过两位小数、超出范围 |
| `cents` | 函数 | 返回分 |
| `isZero` / `isNegative` / `isPositive` | 函数 | 判断金额 |
| `format` | 函数 | 格式化为带千分位的两位小数 |
| `operator+` / `operator-` | 函数 | 金额加减 |
| `operator-`（一元） | 函数 | 取反 |
| 比较运算符 | 函数 | 按分值比较 |
| `Money(long long)` | 私有构造 | 只允许 fromCents/内部使用 |

当前状态：已实现，框架测试覆盖解析、格式化、非法小数。

### 2.4 `include/ledger/core/timestamp.h`

**文件职责**：统一秒级时间字符串和查询时间范围。

| 名称 | 类型 | 行为 |
|---|---|---|
| `Timestamp` | 类 | 内部 `"YYYY-MM-DD HH:MM:SS"` |
| `Timestamp::parse` | 静态函数 | 解析日期/日期时间；用 `mktime` 校验真实日历时间；拒绝非法日期 |
| `Timestamp::fromNow` | 静态函数 | 取本地当前时间到秒 |
| `toString` / `empty` | 函数 | 读取内部字符串 / 判断空 |
| `operator==` / `!=` / `<` / `<=` | 函数 | 字符串比较（ISO 格式可直接比较） |
| `TimeRange` | struct | start/end 字符串 |
| `parseTimeRange` | 函数 | 空表示不限；日期开始补 00:00:00，结束补 23:59:59；只有分钟时结束补 :59；开始晚于结束返回 Validation |

当前状态：已实现，框架测试覆盖日期补全和范围补全。

---

## 3. domain

### 3.1 `include/ledger/domain/enums.h`

**文件职责**：领域枚举和稳定的代码/中文转换。

| 名称 | 类型 | 行为 |
|---|---|---|
| `Role` | enum | Employee / Boss / Finance |
| `BudgetStatus` | enum | Pending / Approved / Rejected / Partial / Executed |
| `ApprovalDecision` | enum | Approved / Rejected |
| `RecordDirection` | enum | Income / Expense |
| `Permission` | enum | 18 个权限点，见 3.5 |
| `BudgetAction` | enum | Approve / Reject / RegisterExecution / RecalculateExecution |
| `roleToCode` / `roleFromCode` | 函数 | Role 与数据库代码互转；未知代码回退 Employee |
| `roleLabel` | 函数 | 中文角色名 |
| `defaultAccountLevel` | 函数 | 员工 1、财务 2、老板 3 |
| `isStaff` | 函数 | 是否老板或财务 |
| `budgetStatusToCode` / `budgetStatusFromCode` / `budgetStatusLabel` | 函数 | 预算状态代码与中文 |
| `approvalDecisionToCode` / `approvalDecisionFromCode` / `approvalDecisionLabel` | 函数 | 审批结果代码与中文 |
| `recordDirectionToCode` / `recordDirectionFromCode` / `recordDirectionLabel` | 函数 | 收支方向 |
| `permissionName` | 函数 | 权限点英文名，用于错误信息 |
| `budgetActionName` | 函数 | 预算动作英文名 |

当前状态：已实现。

### 3.2 `include/ledger/domain/entities.h`

**文件职责**：领域实体和 ID 别名。实体只保存状态，不写数据库、不写界面。

| 名称 | 类型 | 字段/行为 |
|---|---|---|
| `UserId` / `ProjectId` / `RecordId` / `BudgetId` / `ApprovalId` / `ReportId` / `LogId` | 类型别名 | 均为 `long long` |
| `PasswordHash` | struct | `hash`、`salt` |
| `User` | struct | id、username、fullName、role、accountLevel、active、createdAt |
| `UserCredential` | struct | User + PasswordHash，只给认证仓储使用 |
| `Project` | struct | id、code、name、level、active、createdAt |
| `Record` | struct | id、ownerId、category、amount、occurredAt、description、可选 budgetId、createdAt、updatedAt |
| `Budget` | struct | id、applicantId、projectId、amount、executed、purpose、status、submittedAt、createdAt、updatedAt |
| `Approval` | struct | id、budgetId、approverId、decision、reason、decidedAt |
| `AnomalyReport` | struct | id、reporterId、recordIds、description、createdAt |
| `OperationLog` | struct | id、可选 actorId、actorName、actorRole、action、objectType、objectId、result、detail、beforeJson、afterJson、createdAt |

当前状态：结构体已定义；不包含业务方法，业务规则在状态机/服务中。

### 3.3 `include/ledger/domain/filters.h`

**文件职责**：查询条件对象，避免服务方法参数爆炸。

| 名称 | 字段 |
|---|---|
| `RecordFilter` | start/end、employeeId、category、direction、minAmount/maxAmount、budgetStatus、projectId、limit |
| `BudgetFilter` | status、applicantId、projectId、start/end、minAmount/maxAmount、limit |
| `LogFilter` | actorId、action、objectType、result、start/end、limit |

金额范围用 `std::optional<Money>`；方向用 `std::optional<RecordDirection>`。

### 3.4 `include/ledger/domain/budget_state_machine.h`

**文件职责**：预算状态的唯一转换入口。

| 名称 | 行为 |
|---|---|
| `approve(current)` | 仅 Pending -> Approved；否则 Conflict |
| `reject(current)` | 仅 Pending -> Rejected；否则 Conflict |
| `fromExecution(budget)` | 仅 Approved/Partial/Executed 可推导；E=0 -> Approved；0<E<A -> Partial；E>=A -> Executed |
| `isReviewFinal(status)` | 非 Pending 即已审批 |

当前状态：已实现，框架测试覆盖批准、重复批准、执行额三种情况。

### 3.5 `include/ledger/domain/authorization.h`

**文件职责**：权限矩阵唯一实现。

| 名称 | 行为 |
|---|---|
| `allows(actor, permission, ownerId)` | 按角色和 ownerId 判断；停用账户一律 false |
| `require(actor, permission, ownerId)` | allows 为真返回 ok；否则 PermissionDenied + permissionName |

权限矩阵：

| 权限 | 员工 | 老板 | 财务 |
|---|---|---|---|
| ViewOwnRecords | 是（owner 必须本人） | 否 | 否 |
| ViewAllRecords | 否 | 是 | 是 |
| CreateRecord | 是 | 否 | 否 |
| UpdateOwnRecord | 是（owner 必须本人） | 否 | 否 |
| SubmitBudget | 是 | 否 | 否 |
| ViewOwnBudgets | 是 | 否 | 否 |
| ViewAllBudgets | 否 | 是 | 是 |
| ReviewBudget | 否 | 是 | 否 |
| ViewOwnLogs | 是 | 是 | 是 |
| ViewAllLogs | 否 | 是 | 是 |
| ManageAccounts | 否 | 是 | 否 |
| ManageProjects | 否 | 是 | 否 |
| CreateAnomalyReport | 否 | 否 | 是 |
| ViewOwnAnomalyReports | 否 | 否 | 是 |
| ViewAllAnomalyReports | 否 | 是 | 否 |
| ViewOwnStats | 是 | 否 | 否 |
| ViewAllStats | 否 | 是 | 是 |
| ViewCompanyBalance | 否 | 是 | 是 |

当前状态：已实现，框架测试覆盖员工本人/他人、老板审批、财务不能审批、员工不能看全部。

### 3.6 `include/ledger/domain/validation.h`

**文件职责**：领域输入格式校验，返回规范化值或 Validation 错误。

| 名称 | 行为 |
|---|---|
| `normalizeUsername` | 去空白；字母开头，3–32 位字母数字下划线 |
| `validatePassword` | 6–128 字符；返回原密码 |
| `normalizeProjectCode` | 去空白、转大写；2–20 位字母数字下划线短横线 |
| `normalizeText` | 去空白；required 时非空；最大长度 |
| `normalizeCategory` | 调用 normalizeText，字段“收支类别”，最长 30 |
| `validateAccountLevel` | 1–3 |

当前状态：已实现。

---

## 4. application

### 4.1 `include/ledger/application/ports.h`

**文件职责**：应用层依赖的抽象接口。这里没有 SQL、没有控制台。

#### Repository

| 类 | 方法 | 行为 |
|---|---|---|
| `UserRepository` | `findCredentialByUsername` | 按用户名查用户+密码散列 |
| | `findById` | 按 ID 查用户 |
| | `list` | 全部用户 |
| | `create` | 创建用户，返回带 ID 的 User |
| | `update` | 更新姓名/角色/级别/状态 |
| | `updatePassword` | 更新密码散列和盐 |
| `ProjectRepository` | `findById` / `list` / `create` / `update` | 项目查询、创建、修改 |
| `RecordRepository` | `findById` / `list` / `create` / `update` / `sumByOwner` | 收支记录与员工余额 |
| `BudgetRepository` | `findById` / `list` / `create` / `update` / `sumExecuted` | 预算与已执行额 |
| `ApprovalRepository` | `findByBudgetId` / `create` | 一预算一审批 |
| `ReportRepository` | `findById` / `list` / `create` / `existsDuplicate` | 异常报告 |
| `LogRepository` | `append` / `list` / `distinctActions` | 日志只追加 |

所有方法返回 `Result<T>` 或 `Status`，不返回裸指针/错误字符串。

#### UnitOfWork

| 方法 | 行为 |
|---|---|
| `begin` | 开启事务 |
| `commit` | 提交 |
| `rollback` | 回滚 |
| `users/projects/records/budgets/approvals/reports/logs` | 当前事务内的仓储访问器 |

`UnitOfWorkFactory::create` 返回 `Result<std::unique_ptr<UnitOfWork>>`。

#### 基础设施端口

| 类 | 方法 | 行为 |
|---|---|---|
| `PasswordHasher` | `hash` / `verify` | 密码散列与校验 |
| `Clock` | `now` | 当前时间 |

当前状态：接口完成；SQLite 实现是占位。

### 4.2 `include/ledger/application/dto.h`

**文件职责**：应用层输入/输出对象，隔离领域实体和界面。

| 名称 | 用途 |
|---|---|
| `LoginRequest` / `LoginResult` | 登录输入/输出 |
| `RegisterUserRequest` | 用户名、密码、权限 |
| `CreateUserRequest` / `UpdateUserRequest` | 老板创建/修改账户 |
| `CreateProjectRequest` / `UpdateProjectRequest` | 项目创建/修改 |
| `CreateRecordRequest` / `UpdateRecordRequest` | 收支输入 |
| `RecordSummary` | Record + 员工名/项目名/预算状态 |
| `SubmitBudgetRequest` / `ReviewBudgetRequest` | 预算提交/审批 |
| `BudgetSummary` | Budget + 申请人/项目/审批人名 |
| `CreateReportRequest` / `ReportSummary` | 异常报告 |
| `StatsRequest` / `StatsRow` / `StatsSummary` | 统计 |
| `domain::RecordFilter` / `BudgetFilter` / `LogFilter` | 查询条件直接复用领域过滤对象 |

金额/时间输入在 DTO 中使用字符串，由服务层用 `Money::parse` / `Timestamp::parse` 解析；已解析的领域对象在 Summary 中返回。

### 4.3 `include/ledger/application/services.h`

**文件职责**：应用服务接口和组合根。当前方法存在，但业务返回 `NotImplemented`。

#### AuditService

| 方法 | 行为 |
|---|---|
| 构造函数 | 保存 Clock |
| `record(UnitOfWork&, actor, action, objectType, objectId, result, detail, beforeJson, afterJson, actorName, actorRole)` | 构造 OperationLog 并调用 `uow.logs().append`；必须与业务同事务 |

当前状态：实现，但日志仓储是占位，所以实际返回 NotImplemented。

#### AuthService

| 方法 | 预期行为 | 当前 |
|---|---|---|
| `login` | 查凭证、校验密码、写登录日志、返回 User | NotImplemented |
| `registerUser` | 校验用户名/密码/权限、唯一性、创建账户、写日志 | NotImplemented |
| `logout` | 开事务、写登出日志、提交 | 骨架（日志仓储占位） |

#### AdminService

| 方法 | 预期行为 | 当前 |
|---|---|---|
| `listUsers` | 老板查询全部账户 | NotImplemented |
| `createUser` | 老板创建账户；角色/级别；事务+日志 | NotImplemented |
| `updateUser` | 老板修改姓名/角色/级别/状态/密码 | NotImplemented |
| `listProjects` | 查询项目，可含停用 | NotImplemented |
| `createProject` | 老板创建项目，编号唯一，级别 1–3 | NotImplemented |
| `updateProject` | 老板修改项目名称/级别 | NotImplemented |

#### BudgetExecutionService

| 方法 | 预期行为 | 当前 |
|---|---|---|
| `recalculate(uow, budgetId)` | 汇总关联负数支出，调用状态机，更新预算 | NotImplemented |

#### RecordService

| 方法 | 预期行为 | 当前 |
|---|---|---|
| `createRecord` | 员工新增本人记录；校验金额/时间/预算关联；写日志；重算预算 | NotImplemented |
| `updateRecord` | 员工修改本人记录；保存前后快照；重算预算 | NotImplemented |
| `queryRecords` | 按过滤条件查询；员工强制本人 | NotImplemented |
| `employeeBalance` | 员工余额 = 记录金额代数和 | NotImplemented |

#### BudgetService

| 方法 | 预期行为 | 当前 |
|---|---|---|
| `submitBudget` | 员工提交预算，状态 Pending | NotImplemented |
| `reviewBudget` | 老板批准/拒绝；拒绝理由必填；写审批+日志 | NotImplemented |
| `queryBudgets` | 按权限和条件查询预算 | NotImplemented |
| `pendingPriority` | 待审批按优先级排序 | NotImplemented |

#### ReportService

| 方法 | 预期行为 | 当前 |
|---|---|---|
| `createReport` | 财务提交异常报告；关联记录；查重 | NotImplemented |
| `queryReports` | 老板全部、财务本人 | NotImplemented |

#### AnalyticsService

| 方法 | 预期行为 | 当前 |
|---|---|---|
| `stats` | 按员工/项目/类别统计收入/支出/净额 | NotImplemented |
| `companyBalance` | 全部员工余额之和 | NotImplemented |
| `employeeBalance` | 指定员工余额 | NotImplemented |

#### LogService

| 方法 | 预期行为 | 当前 |
|---|---|---|
| `queryLogs` | 员工本人、老板/财务全部；多条件过滤 | NotImplemented |
| `listActions` | 返回日志中出现过的操作名 | NotImplemented |

#### ApplicationServices

| 方法 | 行为 |
|---|---|
| 构造函数 | 构造 AuditService、BudgetExecutionService、各业务服务并注入依赖 |
| `auth/admin/records/budgets/reports/analytics/logs` | 返回对应服务引用 |

---

## 5. infrastructure

### 5.1 `include/ledger/infrastructure/sqlite_database.h`

| 名称 | 行为 | 状态 |
|---|---|---|
| `SqliteDatabase::open(path)` | 创建父目录、打开 SQLite、启用外键、初始化 schema；返回 shared_ptr | 已实现 |
| 析构 | 关闭连接 | 已实现 |
| 拷贝 | 禁用 | 已实现 |
| `raw()` | 返回 sqlite3* | 已实现 |
| `execute(sql)` | sqlite3_exec；失败返回 Database 错误 | 已实现 |
| `lastInsertId()` | 最近插入 ID | 已实现 |
| 私有构造 | 接管 sqlite3* | 已实现 |
| `initializeSchema()` | 执行内置 schema | 已实现 |

### 5.2 `include/ledger/infrastructure/sqlite_unit_of_work.h`

| 类 | 方法 | 当前行为 |
|---|---|---|
| `SqliteUserRepository` | 构造 + 6 个 UserRepository 方法 | 全部返回 NotImplemented |
| `SqliteProjectRepository` | 构造 + 4 个方法 | 全部返回 NotImplemented |
| `SqliteRecordRepository` | 构造 + 5 个方法 | 全部返回 NotImplemented |
| `SqliteBudgetRepository` | 构造 + 5 个方法 | 全部返回 NotImplemented |
| `SqliteApprovalRepository` | 构造 + 2 个方法 | 全部返回 NotImplemented |
| `SqliteReportRepository` | 构造 + 4 个方法 | 全部返回 NotImplemented |
| `SqliteLogRepository` | 构造 + 3 个方法 | 全部返回 NotImplemented |
| `SqliteUnitOfWork` | 构造/析构 | 析构时若 active 自动 rollback |
| | `begin/commit/rollback` | 用 `BEGIN IMMEDIATE` / `COMMIT` / `ROLLBACK` 实现 |
| | 7 个仓储访问器 | 返回成员仓储 |
| `SqliteUnitOfWorkFactory` | 构造 + `create` | 返回新的 SqliteUnitOfWork；不自动 begin |

### 5.3 `include/ledger/infrastructure/system_clock.h`

| 方法 | 行为 | 状态 |
|---|---|---|
| `SystemClock::now` | 调用 `Timestamp::fromNow()` | 已实现 |

### 5.4 `include/ledger/infrastructure/stub_password_hasher.h`

| 方法 | 行为 | 状态 |
|---|---|---|
| `StubPasswordHasher::hash` | 返回 NotImplemented | 占位 |
| `StubPasswordHasher::verify` | 永远 false | 占位 |

后续替换为加盐迭代散列；接口不变。

---

## 6. presentation

### 6.1 `include/ledger/presentation/console_io.h`

| 名称 | 行为 | 状态 |
|---|---|---|
| `ConsoleIO` | 接口：write/writeLine/readLine/readPassword | 接口 |
| `StdConsoleIO::Encoding` | Auto/Utf8/Gbk | 已实现 |
| 构造函数 | 根据模式设置控制台代码页；Auto 检测 stdout/stdin 是否控制台 | 已实现 |
| `write` | 内部 UTF-8 转控制台代码页后写 stdout | 已实现 |
| `writeLine` | write + 换行 | 已实现 |
| `readLine` | 提示、读取、控制台编码转 UTF-8 | 已实现 |
| `readPassword` | 控制台隐藏输入；非控制台退化为 readLine | 已实现 |
| `toConsole` / `fromConsole` | Windows 代码页转换；非 Windows 原样 | 已实现 |

### 6.2 `include/ledger/presentation/console_app.h`

| 名称 | 行为 | 状态 |
|---|---|---|
| 构造函数 | 保存 ConsoleIO、ApplicationServices、版本、数据库路径、就绪标志 | 已实现 |
| `run` | 打印框架状态，返回 0；不执行真实业务 | 已实现 |
| `printBanner` | 标题 | 已实现 |
| `printStatus` | 版本、数据库、框架阶段说明 | 已实现 |
| `printModules` | 已装配的 7 个服务 | 已实现 |
| `printNextSteps` | 后续切片提示 | 已实现 |

---

## 7. 实现文件

### 7.1 `src/core/error.cpp`

- 实现 `Error::make`：赋值 code/message/field，移动字符串。
- 实现 `errorCodeName`：ErrorCode -> 稳定英文名。

### 7.2 `src/core/money.cpp`

- 私有 `trim`：去首尾空白。
- `Money::fromCents`：构造。
- `Money::parse`：清理逗号/货币符号/元；处理正负号、小数点、两位小数、13 位整数上限；返回分。
- `Money::format`：分转千分位字符串，处理负数。
- 运算符：加减、取反。

### 7.3 `src/core/timestamp.cpp`

- 私有 `trim`、`split`、`parsePart`：字符串/整数解析。
- 私有 `Parts`：年月日时分秒 + dateOnly/hasSeconds。
- 私有 `parseParts`：解析并校验真实日历时间。
- 私有 `formatParts`：格式化为 ISO 秒级。
- `Timestamp::parse`：调用 parseParts。
- `Timestamp::fromNow`：本地时间。
- `parseTimeRange`：补全开始/结束，比较顺序。

### 7.4 `src/domain/enums.cpp`

实现所有枚举转换/标签/权限名函数；未知代码回退默认值，保证数据库脏数据不会崩溃。

### 7.5 `src/domain/budget_state_machine.cpp`

实现 approve/reject/fromExecution/isReviewFinal；所有失败返回 `ErrorCode::Conflict` 或 `Validation`。

### 7.6 `src/domain/authorization.cpp`

实现 `allows` 的权限矩阵和 `require` 的错误包装。

### 7.7 `src/domain/validation.cpp`

实现用户名/密码/项目编号/文本/类别/级别校验；使用 `std::regex` 和 trim。

### 7.8 `src/application/services.cpp`

- 私有 `notImplemented<T>` / `notImplementedStatus`：统一返回 NotImplemented。
- `AuditService`：构造、record（构造 OperationLog，写日志仓储）。
- `AuthService`：构造、login/registerUser 占位、logout 事务+日志骨架。
- `AdminService`：构造 + 6 个占位方法。
- `BudgetExecutionService`：构造 + recalculate 占位。
- `RecordService`：构造 + 4 个占位方法。
- `BudgetService`：构造 + 4 个占位方法。
- `ReportService`：构造 + 2 个占位方法。
- `AnalyticsService`：构造 + 3 个占位方法。
- `LogService`：构造 + 2 个占位方法。
- `ApplicationServices`：按依赖顺序构造所有服务。

### 7.9 `src/infrastructure/sqlite_database.cpp`

- 私有 `kSchema`：全部建表/索引/版本 SQL。
- 私有 `sqliteError`：取 sqlite3_errmsg。
- `open`：建父目录、打开、启用外键、初始化 schema。
- `execute`：sqlite3_exec。
- `lastInsertId`：sqlite3_last_insert_rowid。
- `initializeSchema`：执行 kSchema。

### 7.10 `src/infrastructure/sqlite_unit_of_work.cpp`

- 私有 `todo<T>` / `todoStatus`：统一 NotImplemented。
- 私有 `exec`：执行 BEGIN/COMMIT/ROLLBACK，失败返回 Database 错误。
- 7 个 Repository 的所有方法：返回 NotImplemented。
- `SqliteUnitOfWork`：构造仓储、begin/commit/rollback、析构回滚。
- `SqliteUnitOfWorkFactory::create`：返回新 UoW。

### 7.11 `src/infrastructure/system_clock.cpp`

- `SystemClock::now`：返回 `Timestamp::fromNow()`。

### 7.12 `src/infrastructure/stub_password_hasher.cpp`

- `hash`：返回 NotImplemented。
- `verify`：false。

### 7.13 `src/presentation/console_io.cpp`

- 私有 UTF-8/宽字符/代码页转换函数。
- `StdConsoleIO` 构造：Auto/Utf8/Gbk。
- `toConsole` / `fromConsole`：输出/输入编码转换。
- `write` / `writeLine`：写 stdout。
- `readLine`：读一行并转 UTF-8。
- `readPassword`：Windows 控制台隐藏输入，非控制台退化。

### 7.14 `src/presentation/console_app.cpp`

实现构造、run、printBanner/Status/Modules/NextSteps；当前只打印框架状态，不调用业务服务。

### 7.15 `src/main.cpp`

- 私有 `printHelp`：帮助。
- 私有 `parseEncoding`：auto/utf8/gbk。
- `main`：解析 `--db/--encoding/--check/--version/--help`；打开数据库；`--check` 输出自检；否则装配 SqliteUnitOfWorkFactory、StubPasswordHasher、SystemClock、ApplicationServices、ConsoleApp 并运行。

### 7.16 `tests/framework_tests.cpp`

- `check(bool, name)`：累计失败。
- `employee(id)`：构造测试用户。
- `main`：测试 Money、Timestamp、parseTimeRange、BudgetStateMachine、AuthorizationPolicy、SQLite 建表、UnitOfWork 事务。

### 7.17 `Makefile`

| 目标 | 行为 |
|---|---|
| `all` | 编译 `ledger_v2.exe` |
| `test` | 编译并运行 `ledger_v2_tests.exe` |
| `run` | 运行 app |
| `clean` | 删除对象和可执行文件 |

变量：`CXX`、`CXXFLAGS`、`SQLITE_CFLAGS`、`SQLITE_LIBS`。默认 SQLite 路径为本机 MSYS2；其他环境可覆盖。

---

## 8. 文档文件

| 文件 | 内容 |
|---|---|
| `docs/00-overview.md` | 框架范围、完成度、关键设计选择 |
| `docs/01-requirements-and-acceptance.md` | 用例矩阵、异常、验收、完成定义 |
| `docs/02-architecture.md` | 分层、依赖、错误、事务、权限、审计、UI、编码 |
| `docs/03-database-schema.md` | 表、列、约束、索引、关系、迁移 |
| `docs/04-budget-state-machine.md` | 五状态、转换、执行推导、优先级 |
| `docs/05-file-class-function-reference.md` | 本文件：逐文件/类/函数说明 |
| `docs/06-implementation-roadmap.md` | 垂直切片、顺序、完成标准 |

## 9. 工程辅助文件

| 文件 | 行为 |
|---|---|
| `README.md` | 框架定位、编译/运行/测试命令、目录和阅读顺序 |
| `.gitignore` | 忽略 `*.o`、`*.exe`、`data/*.db` 等构建/运行产物 |
| `data/.gitkeep` | 保留空数据目录，运行时生成 SQLite 文件 |
| `Makefile` | 编译 app、编译并运行测试、clean |

## 10. 尚未存在的文件

以下文件属于后续切片，当前故意不创建，避免“空文件看起来像已实现”：

- 具体菜单 View（登录/员工/老板/财务）；
- SQLite 各 Repository 的 SQL 实现；
- 密码散列实现；
- 种子数据；
- 端到端 UI 脚本测试。
