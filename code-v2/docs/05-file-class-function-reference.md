# 05 · 文件 / 类 / 函数行为说明

> 本文件按文件说明“它做什么、类做什么、函数做什么、当前状态”。
> `code-v2` 已达到可运行状态：业务服务、SQLite Repository、密码散列、种子数据、三角色控制台菜单均已实现；尚未做 GUI。

## 1. 总表

| 部分 | 职责 | 状态 |
|---|---|---|
| core | Result/Error/Money/Timestamp | 完成 |
| domain | 枚举、实体、过滤条件、状态机、权限、校验 | 完成 |
| application | 端口、DTO、业务服务 | 完成 |
| infrastructure | SQLite、密码、时钟、种子 | 完成 |
| presentation | 控制台 IO、登录/三角色菜单 | 完成 |
| tests | 框架 + 集成测试 | 完成 |

---

## 2. core

### 2.1 `include/ledger/core/error.h`

| 名称 | 行为 |
|---|---|
| `ErrorCode` | 错误分类：Validation/Authentication/PermissionDenied/NotFound/Conflict/DuplicateRequest/NotImplemented/Database/Internal |
| `Error::make` | 构造错误对象 |
| `errorCodeName` | ErrorCode 转稳定英文名 |

### 2.2 `include/ledger/core/result.h`

| 名称 | 行为 |
|---|---|
| `Unit` | 无返回值成功占位 |
| `Result<T>::success/failure` | 构造成功/失败 |
| `hasValue/operator bool` | 是否成功 |
| `value()` | 返回 T；失败时抛 `std::logic_error` |
| `error()` | 返回 Error；成功时抛 `std::logic_error` |
| `Status` | `Result<Unit>` |
| `ok()` | 成功 Status |
| `fail<T>()/fail()` | 构造失败结果 |

### 2.3 `include/ledger/core/money.h`

| 名称 | 行为 |
|---|---|
| `Money::parse` | 解析金额字符串，支持负号、逗号、`¥/￥/元`；拒绝超过两位小数、非法字符、越界 |
| `Money::fromCents` | 用分构造 |
| `cents/isZero/isNegative/isPositive` | 金额查询 |
| `format` | 千分位两位小数 |
| `+/-/一元 -` | 金额运算 |
| 比较运算符 | 按分比较 |

### 2.4 `include/ledger/core/timestamp.h`

| 名称 | 行为 |
|---|---|
| `Timestamp::parse` | 解析日期/日期时间，校验真实日历时间 |
| `Timestamp::fromNow` | 本地当前时间到秒 |
| `toString/empty` | 读取/判空 |
| 比较运算符 | ISO 字符串比较 |
| `TimeRange` | 查询起止 |
| `parseTimeRange` | 空表示不限；日期开始补 00:00:00，结束补 23:59:59；分钟结束补 :59；校验顺序 |

---

## 3. domain

### 3.1 `include/ledger/domain/enums.h`

| 名称 | 行为 |
|---|---|
| `Role` | Employee/Boss/Finance |
| `BudgetStatus` | Pending/Approved/Rejected/Partial/Executed |
| `ApprovalDecision` | Approved/Rejected |
| `RecordDirection` | Income/Expense |
| `Permission` | 18 个权限点 |
| `BudgetAction` | Approve/Reject/RegisterExecution/RecalculateExecution |
| `roleToCode/fromCode/label/defaultAccountLevel/isStaff` | 角色转换、默认级别（员工 1/财务 2/老板 3）、是否 staff |
| `budgetStatusToCode/fromCode/label` | 预算状态转换 |
| `approvalDecisionToCode/fromCode/label` | 审批结果转换 |
| `recordDirectionToCode/fromCode/label` | 收支方向转换 |
| `permissionName/budgetActionName` | 调试名称 |

### 3.2 `include/ledger/domain/entities.h`

| 名称 | 行为 |
|---|---|
| ID 别名 | UserId/ProjectId/RecordId/BudgetId/ApprovalId/ReportId/LogId |
| `PasswordHash` | hash/salt |
| `User` | 账户、角色、级别、状态、创建时间 |
| `UserCredential` | User + PasswordHash |
| `Project` | 编号、名称、级别、状态 |
| `Record` | 归属、类别、有符号金额、时间、说明、可选预算 |
| `Budget` | 申请人、项目、额度、已执行、状态、时间 |
| `Approval` | 审批人、结果、理由、时间 |
| `AnomalyReport` | 报告人、关联记录、描述 |
| `OperationLog` | 操作者、动作、对象、结果、前后 JSON |

实体只保存状态，不包含 SQL/UI。

### 3.3 `include/ledger/domain/filters.h`

| 名称 | 字段 |
|---|---|
| `RecordFilter` | 时间、员工、类别、方向、金额、预算状态、项目、limit |
| `BudgetFilter` | 状态、申请人、项目、时间、金额、limit |
| `LogFilter` | 操作者、动作、对象、结果、时间、limit |

### 3.4 `include/ledger/domain/budget_state_machine.h`

| 名称 | 行为 |
|---|---|
| `approve` | 仅 Pending -> Approved；否则 Conflict |
| `reject` | 仅 Pending -> Rejected；否则 Conflict |
| `fromExecution` | Approved/Partial/Executed 可按累计额推导：0 -> Approved，0<E<A -> Partial，E>=A -> Executed |
| `isReviewFinal` | 非 Pending |

### 3.5 `include/ledger/domain/authorization.h`

| 名称 | 行为 |
|---|---|
| `allows` | 按角色和 ownerId 判断权限；停用账户一律 false |
| `require` | allows 为真返回 ok，否则 PermissionDenied + permissionName |

权限矩阵：员工本人记录/预算/统计/日志；老板全部 + 审批 + 账户/项目 + 异常报告；财务全部查看 + 异常报告 + 公司余额，不能审批/改记录/管账户。

### 3.6 `include/ledger/domain/validation.h`

| 名称 | 行为 |
|---|---|
| `normalizeUsername` | 字母开头，3–32 位字母数字下划线 |
| `validatePassword` | 6–128 字符 |
| `normalizeProjectCode` | 2–20 位，大写 |
| `normalizeText` | 去空白、必填、最大长度 |
| `normalizeCategory` | 支出类别，最长 30 |
| `validateAccountLevel` | 1–3 |

---

## 4. application

### 4.1 `include/ledger/application/ports.h`

#### Repository

| 类/方法 | 行为 |
|---|---|
| `UserRepository::findCredentialByUsername` | 按用户名查凭证 |
| `findById/list` | 查账户 |
| `create` | 创建账户（带密码散列） |
| `update` | 更新姓名/角色/级别/状态 |
| `updatePassword` | 更新密码散列 |
| `ProjectRepository::findById/list/create/update` | 项目 |
| `RecordRepository::findById/list/create/update` | 收支 |
| `RecordRepository::sumByOwner` | 员工余额 |
| `RecordRepository::sumAll` | 公司余额 |
| `BudgetRepository::findById/list/create/update` | 预算 |
| `BudgetRepository::sumExecuted` | 关联负数支出累计 |
| `ApprovalRepository::findByBudgetId/create` | 一预算一审批 |
| `ReportRepository::findById/list/create/existsDuplicate` | 异常报告 |
| `LogRepository::append/list/distinctActions` | 日志只追加 |
| `UnitOfWork::begin/commit/rollback` | 事务 |
| `UnitOfWork` 的 7 个仓储访问器 | 当前事务仓储 |
| `UnitOfWorkFactory::create` | 创建 UoW |
| `PasswordHasher::hash/verify` | 密码散列 |
| `Clock::now` | 当前时间 |

### 4.2 `include/ledger/application/dto.h`

| 名称 | 用途 |
|---|---|
| `LoginRequest/LoginResult` | 登录 |
| `RegisterUserRequest` | 用户名/密码/权限 |
| `CreateUserRequest/UpdateUserRequest` | 老板账户管理 |
| `CreateProjectRequest/UpdateProjectRequest` | 项目 |
| `CreateRecordRequest/UpdateRecordRequest` | 收支输入 |
| `RecordSummary` | Record + owner/project/budgetStatus |
| `SubmitBudgetRequest/ReviewBudgetRequest` | 预算 |
| `BudgetSummary` | Budget + applicant/project/levels/approver |
| `CreateReportRequest/ReportSummary` | 异常报告 |
| `StatsRequest/StatsRow/StatsSummary` | 统计 |

### 4.3 `include/ledger/application/services.h`

#### AuditService

| 方法 | 行为 |
|---|---|
| 构造 | 保存 Clock |
| `record(UnitOfWork&, ...)` | 构造 OperationLog，调用 `uow.logs().append`；日志与业务同事务 |

#### AuthService

| 方法 | 行为 |
|---|---|
| `login` | 查凭证、校验 active/密码、写成功/失败日志、返回 User |
| `registerUser` | 校验用户名/密码、查重、生成盐和散列、创建、写日志 |
| `logout` | 事务内写登出日志 |

#### AdminService

| 方法 | 行为 |
|---|---|
| `listUsers` | 老板查全部账户，写日志 |
| `listEmployees` | 老板/财务查员工列表 |
| `createUser` | 老板创建账户；查重、散列、日志 |
| `updateUser` | 老板修改姓名/角色/级别/状态/密码；禁止自降级/自停用；写前后快照 |
| `listProjects` | 查项目；停用项目仅 staff |
| `createProject` | 项目编号唯一、级别 1–3、日志 |
| `updateProject` | 修改名称/级别、日志 |

#### BudgetExecutionService

| 方法 | 行为 |
|---|---|
| `recalculate` | 汇总关联负数支出，设置 executed，调用状态机，更新预算 |

#### RecordService

| 方法 | 行为 |
|---|---|
| `createRecord` | 员工新增；校验类别/金额/时间/说明；预算关联校验；写记录、重算预算、日志 |
| `updateRecord` | 员工改本人记录；保存前后快照；重算旧/新预算；日志 |
| `queryRecords` | 员工强制本人；老板/财务可筛选；时间范围规范化；日志 |
| `employeeBalance` | 员工本人或 staff 查余额；日志 |

#### BudgetService

| 方法 | 行为 |
|---|---|
| `submitBudget` | 员工提交，金额 >0，项目有效，状态 Pending；日志 |
| `reviewBudget` | 老板审批；拒绝理由必填；状态机；审批记录；日志 |
| `queryBudgets` | 员工本人、staff 全部；多条件；日志 |
| `pendingPriority` | 老板待审批按分数、账户级别、项目级别、提交时间、ID 排序；日志 |

#### ReportService

| 方法 | 行为 |
|---|---|
| `createReport` | 财务提交；关联记录必须存在；记录 ID 去重排序；重复检查；日志 |
| `queryReports` | 老板全部、财务本人；员工拒绝 |

#### AnalyticsService

| 方法 | 行为 |
|---|---|
| `stats` | 员工本人、staff 全部；按员工/项目/类别聚合并统计收入/支出/净额；日志 |
| `companyBalance` | 使用 `sumAll` 计算公司余额；日志 |
| `employeeBalance` | 指定员工余额；权限检查；日志 |

#### LogService

| 方法 | 行为 |
|---|---|
| `queryLogs` | 员工强制本人、staff 全部；时间/动作/结果过滤；日志 |
| `listActions` | staff 查询操作类型；日志 |

#### ApplicationServices

| 方法 | 行为 |
|---|---|
| 构造 | 按依赖顺序构造 AuditService、BudgetExecutionService、各业务服务 |
| `auth/admin/records/budgets/reports/analytics/logs` | 返回服务引用 |

---

## 5. infrastructure

### 5.1 `include/ledger/infrastructure/sqlite_database.h`

| 名称 | 行为 |
|---|---|
| `SqliteDatabase::open` | UTF-8 路径、创建父目录、打开 SQLite（Windows 用 `sqlite3_open16` 支持中文绝对路径）、启用外键、初始化 schema |
| 析构 | 关闭连接 |
| `raw` | sqlite3* |
| `execute` | sqlite3_exec，失败返回 Database 错误 |
| `lastInsertId` | 最近插入 ID |
| `initializeSchema` | 执行内置 schema |

### 5.2 `include/ledger/infrastructure/sqlite_unit_of_work.h`

| 类 | 实现 |
|---|---|
| `SqliteUserRepository` | find credential/by id/list/create/update/updatePassword；SQL 参数绑定；UNIQUE -> Conflict |
| `SqliteProjectRepository` | find/by list/create/update |
| `SqliteRecordRepository` | find/list 动态过滤/create/update/sumByOwner/sumAll |
| `SqliteBudgetRepository` | find/list 动态过滤/create/update/sumExecuted |
| `SqliteApprovalRepository` | findByBudgetId/create；UNIQUE -> Conflict |
| `SqliteReportRepository` | find/list/create/existsDuplicate |
| `SqliteLogRepository` | append/list 动态过滤/distinctActions |
| `SqliteUnitOfWork` | 7 个仓储成员；BEGIN IMMEDIATE/COMMIT/ROLLBACK；析构回滚 |
| `SqliteUnitOfWorkFactory` | create 新 UoW |

### 5.3 `include/ledger/infrastructure/sha256_password_hasher.h`

| 方法 | 行为 |
|---|---|
| `hash` | 16 字节随机盐 + 迭代 SHA-256（12000 次） |
| `verify` | 重新计算并常量时间比较 |

### 5.4 `include/ledger/infrastructure/seed.h`

| 方法 | 行为 |
|---|---|
| `seedDefaults` | 用户表为空时创建 4 个默认账户和 3 个项目；已有用户直接提交返回 |

### 5.5 `include/ledger/infrastructure/system_clock.h`

| 方法 | 行为 |
|---|---|
| `now` | `Timestamp::fromNow()` |

---

## 6. presentation

### 6.1 `include/ledger/presentation/console_io.h`

| 名称 | 行为 |
|---|---|
| `ConsoleIO` | write/writeLine/readLine/readPassword/eof |
| `StdConsoleIO::Encoding` | Auto/Utf8/Gbk |
| 构造 | 设置控制台代码页；Auto 检测 stdin/stdout 是否控制台 |
| `write/writeLine` | UTF-8 -> 控制台代码页 |
| `readLine` | 控制台编码 -> UTF-8；EOF 标记 |
| `readPassword` | Windows 控制台隐藏输入；非控制台退化为 readLine |
| `eof` | 是否输入结束 |

### 6.2 `include/ledger/presentation/console_app.h`

| 方法 | 行为 |
|---|---|
| 构造 | 保存 IO、ApplicationServices、版本、数据库路径 |
| `run` | 登录/角色菜单循环；捕获 InputClosed 退出 |
| `loginScreen` | 0 退出、1 注册、用户名/密码登录 |
| `registerScreen` | 用户名/密码/权限；失败可重试 |
| `employeeMenu` | 账本/新增/修改/预算/统计/日志 |
| `bossMenu` | 全部账本/待审批/审批/账户/项目/统计/报告/日志/余额 |
| `financeMenu` | 全部账本/预算/统计/报告/日志/余额 |
| `queryRecords` | 多条件查询；员工本人、staff 全公司 |
| `addRecord/editRecord` | 新增/修改本人记录；预算关联 |
| `budgetsMenu/queryBudgets/submitBudget/reviewBudget` | 预算查看/提交/审批 |
| `accountsMenu/editAccount` | 账户查看/创建/修改 |
| `projectsMenu` | 项目查看/创建/修改 |
| `statsMenu` | 统计维度/过滤/展示 |
| `reportsMenu/createReport` | 异常报告查看/提交 |
| `logsMenu` | 日志过滤/展示 |
| `balanceOverview` | 员工余额 + 公司余额 |
| `prompt/promptOptional` | 读一行并去掉首尾空白；EOF 抛 InputClosed |
| `promptInt` | 循环读取整数 |
| `promptOptionalId` | 空/0 -> nullopt；非法格式提示 |
| `promptRole` | 1/2/3 -> 员工/老板/财务 |
| `promptBudgetStatus` | 0 全部或 1–5 |
| `promptDirection` | 0 全部/1 收入/2 支出 |
| `chooseEmployee` | 列出员工，选择 ID 或 0 全部 |
| `chooseProject` | 列出项目，选择 ID 或 0 全部 |
| `promptDateTime` | 默认当前时间；校验后返回秒级时间 |
| `printBanner` | 登录标题 |
| `printTable` | 简单管道分隔表格；空表显示“无记录” |
| `printRecords` | ID/时间/员工/类别/金额/说明/预算 |
| `printBudgets` | ID/申请人/项目/额度/已执行/状态/提交/审批人 |
| `printUsers` | ID/用户名/姓名/角色/级别/状态 |
| `printProjects` | ID/编号/名称/级别/状态 |
| `printReports` | ID/报告人/关联记录/描述/时间 |
| `printLogs` | ID/时间/操作者/角色/操作/对象/结果/详情 |
| `printStats` | 汇总 + 分组表 |
| `printError/printStatus` | 显示 Error/Status |
| `pause` | 回车继续；EOF 抛 InputClosed |

---

## 7. 实现文件

| 文件 | 关键内容 |
|---|---|
| `src/core/error.cpp` | Error::make、errorCodeName |
| `src/core/money.cpp` | Money 解析/格式化/运算；私有 trim |
| `src/core/timestamp.cpp` | Timestamp 解析/now；私有 trim/split/parsePart/Parts/parseParts/formatParts；parseTimeRange |
| `src/domain/enums.cpp` | 全部枚举转换/标签/权限名 |
| `src/domain/budget_state_machine.cpp` | approve/reject/fromExecution/isReviewFinal |
| `src/domain/authorization.cpp` | allows/require 权限矩阵 |
| `src/domain/validation.cpp` | 用户名/密码/项目编号/文本/类别/级别 |
| `src/application/services.cpp` | 私有 trim/escapeJson/auditJson/inTransaction/require/parseTimestamp/requiredUser/requiredProject/recordJson/budgetJson/enrichRecord/enrichBudget/enrichReport/validateBudgetLink；全部服务实现 |
| `src/infrastructure/sqlite_database.cpp` | UTF-8 路径转换、schema、open/execute/lastInsertId |
| `src/infrastructure/sqlite_unit_of_work.cpp` | 私有 Stmt 封装、映射函数、所有 Repository SQL、UoW 事务 |
| `src/infrastructure/sha256_password_hasher.cpp` | SHA-256、盐、迭代散列 |
| `src/infrastructure/seed.cpp` | 默认账户/项目种子 |
| `src/infrastructure/system_clock.cpp` | 系统时钟 |
| `src/presentation/console_io.cpp` | 编码转换、输入/输出、密码输入 |
| `src/presentation/console_app.cpp` | 登录/注册/三角色菜单/全部 UI 操作 |
| `src/main.cpp` | 参数解析、编码、DB、seed、服务装配 |
| `tests/framework_tests.cpp` | 框架 + 集成测试 |
| `Makefile` | 编译、测试、clean；`-MMD -MP` 依赖 |

### 7.1 `src/main.cpp`

| 函数 | 行为 |
|---|---|
| `argumentToUtf8` | Windows 下把 argv 从 UTF-8 或系统 ANSI 转为内部 UTF-8，支持中文绝对路径 |
| `printHelp` | 打印用法、编码、默认账户 |
| `parseEncoding` | auto/utf8/gbk -> StdConsoleIO::Encoding；非法返回错误 |
| `main` | 解析参数、初始化编码、打开 DB、seed、装配 SqliteUnitOfWorkFactory/Sha256PasswordHasher/SystemClock/ApplicationServices/ConsoleApp |

### 7.2 `tests/framework_tests.cpp`

| 函数 | 行为 |
|---|---|
| `check` | 断言并累计失败 |
| `employee` | 构造测试员工用户 |
| `main` | 核心/领域测试 + SQLite/服务集成测试 + 清理临时数据库 |

### 7.3 `sqlite_database.cpp` 私有函数

| 函数 | 行为 |
|---|---|
| `kSchema` | 建表/索引/版本 SQL |
| `sqliteError` | 取 sqlite3_errmsg |
| `utf8ToWide` | Windows UTF-8 -> 宽字符，用于路径创建 |
| `initializeSchema` | 执行 schema |

### 7.4 `sqlite_unit_of_work.cpp` 私有函数

| 函数 | 行为 |
|---|---|
| `Stmt` | prepare/bind/step/get/finalize 的 RAII 封装 |
| `parseTimestamp` | DB 时间字符串 -> Timestamp，失败抛异常由 Repository 捕获 |
| `mapUser/mapProject/mapRecord/mapBudget/mapApproval/mapReport/mapLog` | SQLite 行 -> 领域对象 |
| `parseRecordIds/joinIds` | 报告记录 ID 的存储格式 |
| `databaseFailure/databaseStatusFailure` | 统一 Database 错误 |
| `isUniqueViolation` | 识别 UNIQUE 冲突 |
| `exec` | BEGIN/COMMIT/ROLLBACK |

---

## 8. 文档与辅助文件

| 文件 | 内容 |
|---|---|
| `docs/00-overview.md` | 范围、完成度、关键设计 |
| `docs/01-requirements-and-acceptance.md` | 用例/异常/验收 |
| `docs/02-architecture.md` | 分层/依赖/事务/权限/审计/UI/编码 |
| `docs/03-database-schema.md` | 表/约束/索引/关系/迁移 |
| `docs/04-budget-state-machine.md` | 五状态/执行推导/优先级 |
| `docs/05-file-class-function-reference.md` | 本文件 |
| `docs/06-implementation-roadmap.md` | 完成状态/后续边界 |
| `README.md` | 编译/运行/功能/目录/重置脚本 |
| `.gitignore` | 忽略对象、可执行文件、数据库、依赖文件 |
| `data/.gitkeep` | 保留数据目录 |
| `tools/reset-data.ps1` | 测试用清库脚本：删除 DB/WAL/SHM/JOURNAL，再调用 `--check` 初始化 |
| `tools/reset-data.bat` | PowerShell 脚本的 Windows 批处理入口（绕过执行策略） |
| `UML/UML类图.puml` / `.png` | 核心类图；类/接口/关系与代码对应 |
| `UML/UML包图.puml` / `.png` | 分层包图；依赖方向与目录对应 |
| `UML/UML用例图.puml` / `.png` | 三角色用例；审批用 extend 表达二选一 |
| `UML/UML时序图.puml` / `.png` | 预算提交/审批/关联支出/执行重算主链 |
| `UML/UML与代码对应说明.md` | UML 元素到文件、类、方法、用例的逐项映射 |

---

## 9. 测试覆盖

`tests/framework_tests.cpp` 覆盖：

- Money 解析/格式化/非法小数；
- Timestamp/查询范围；
- Result 错误类型；
- 预算状态机；
- 权限矩阵；
- SQLite schema、UoW 事务；
- 种子数据、登录；
- 账户创建/修改/密码；
- 收支新增/修改/余额；
- 预算提交/审批/重复审批/执行额重算；
- 统计/公司余额；
- 异常报告/重复报告；
- 日志范围；
- 优先级排序；
- 财务/员工越权拒绝。
