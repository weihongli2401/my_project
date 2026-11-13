# 02 · 架构设计

## 1. 分层

```text
┌──────────────────────────────────────────────┐
│ presentation                                 │
│ ConsoleIO / ConsoleApp / 后续菜单和对话框     │
└──────────────────────┬───────────────────────┘
                       │ 只调用 application
┌──────────────────────▼───────────────────────┐
│ application                                  │
│ DTO / ports / AuthService / RecordService ...│
│ Result / UnitOfWork / AuditService           │
└──────────────────────┬───────────────────────┘
                       │ 只依赖 domain + core
┌──────────────────────▼───────────────────────┐
│ domain                                       │
│ 枚举 / 实体 / 状态机 / 权限 / 校验            │
└──────────────────────┬───────────────────────┘
                       │ 只依赖 core
┌──────────────────────▼───────────────────────┐
│ core                                         │
│ Result / Error / Money / Timestamp            │
└──────────────────────────────────────────────┘

infrastructure 实现 application 的端口：
SQLite Repository / UnitOfWork / Clock / PasswordHasher
main.cpp 是组合根，负责把实现注入 application 和 presentation。
```

### 依赖规则

- `core` 不依赖任何层；
- `domain` 只依赖 `core`；
- `application` 只依赖 `core`、`domain`，不出现 `sqlite3.h`、`std::cin`、`std::cout`；
- `infrastructure` 依赖 `application` 端口和 `domain` 实体；
- `presentation` 依赖 `application`，不依赖 `infrastructure` 具体类；
- 只有 `main.cpp` 同时看到所有层。

违反以上规则的代码不进入主分支。

## 2. 错误模型

### `core::Error`

```cpp
struct Error {
    ErrorCode code;
    std::string message;
    std::string field;
};
```

`ErrorCode`：

| 值 | 用途 |
|---|---|
| Validation | 输入格式/业务规则不满足 |
| Authentication | 登录失败 |
| PermissionDenied | 越权 |
| NotFound | 目标不存在 |
| Conflict | 状态冲突、重复审批 |
| DuplicateRequest | 重复请求键 |
| NotImplemented | 框架阶段占位 |
| Database | SQLite/事务错误 |
| Internal | 未预期错误 |

### `core::Result<T>`

- `success(value)` / `failure(error)`；
- `hasValue()`、`operator bool`；
- `value()` 在错误上抛 `std::logic_error`（程序错误）；
- `error()` 在成功上抛 `std::logic_error`；
- `Status = Result<Unit>` 表示无返回值的成功/失败。

### 规则

- 可预期失败返回 `Result`，不抛业务异常；
- 只有违反前置条件（空指针、越界）才用异常；
- 界面层统一把 `Error` 转换成中文提示；
- 不允许用错误字符串判断错误类型，必须看 `ErrorCode`。

## 3. 事务

### UnitOfWork

```cpp
class UnitOfWork {
    Status begin();
    Status commit();
    Status rollback();
    UserRepository& users();
    ProjectRepository& projects();
    RecordRepository& records();
    BudgetRepository& budgets();
    ApprovalRepository& approvals();
    ReportRepository& reports();
    LogRepository& logs();
};
```

- 每个写用例创建一个 UnitOfWork；
- 业务写入、审批记录、日志全部走同一个 UnitOfWork；
- 成功 `commit`，失败 `rollback`；
- `SqliteUnitOfWork` 析构时若仍 active，自动 rollback；
- 读用例可复用 UnitOfWork，也可由 Repository 直接读；框架统一先用 UnitOfWork，保持边界简单。

### 事务模板

```text
create uow
begin
permission check
validate
repository read/write
audit.record(uow, ...)
commit
```

失败路径：

```text
begin
...
任何一步返回 error -> rollback -> 返回 error
```

## 4. 权限

唯一入口：`domain::AuthorizationPolicy`。

```cpp
AuthorizationPolicy::require(actor, Permission::ReviewBudget);
AuthorizationPolicy::require(actor, Permission::UpdateOwnRecord, record.ownerId);
```

- 服务层在读写前调用；
- 员工“本人”权限通过 `ownerId` 判断；
- 界面不判断角色，只展示服务返回的错误；
- 新增权限点必须同时更新矩阵和测试。

## 5. 审计日志

`AuditService::record(UnitOfWork&, ...)`：

- 接收当前事务；
- 写 `OperationLog`；
- 写日志失败时，业务操作必须一起回滚；
- `beforeJson`/`afterJson` 用于修改类操作；
- 登录失败等无登录用户场景传 `std::nullopt` + `actorName/actorRole`。

日志仓储只提供 `append` 和查询，不提供 update/delete。

## 6. 应用服务

每个服务是一个“用例集合”，不是领域实体：

| 服务 | 职责 |
|---|---|
| AuthService | 登录、注册、登出 |
| AdminService | 账户、项目 |
| RecordService | 收支、余额 |
| BudgetService | 预算提交/审批/查询/优先级 |
| BudgetExecutionService | 根据关联支出重算预算 |
| ReportService | 异常报告 |
| AnalyticsService | 统计、公司余额 |
| LogService | 日志查询 |

服务方法统一返回 `Result<T>` 或 `Status`，不返回裸实体 + 错误字符串。

## 7. 展示层

### ConsoleIO

- `write` / `writeLine` / `readLine` / `readPassword`；
- 中文编码转换封装在 `StdConsoleIO`；
- 业务菜单后续只调用服务，不直接读写数据库；
- 测试可以用脚本化 `ConsoleIO` 替换真实控制台。

### ConsoleApp

当前只打印框架状态和模块列表。后续替换为：

- `LoginView`；
- `EmployeeMenu` / `BossMenu` / `FinanceMenu`；
- 表格/表单/确认对话框；
- 所有菜单动作调用 application 服务。

## 8. 数据与金额

- 金额：`core::Money`，内部 `long long cents`；
- 时间：`core::Timestamp`，内部 `"YYYY-MM-DD HH:MM:SS"`；
- 查询范围：`parseTimeRange`，日期自动补 00:00:00 / 23:59:59；
- 统计中的收入/支出/净额都用 `Money`，不混用 `double`。

## 9. 控制台编码

`StdConsoleIO`：

- `Auto`：真实控制台按 `GetConsoleOutputCP` / `GetConsoleCP`；管道/重定向用 UTF-8；
- `Utf8`：强制 65001；
- `Gbk`：强制 936；
- 内部字符串始终 UTF-8；
- 输出前转控制台代码页，输入后转回 UTF-8。

## 10. 为什么没有 Qt

当前环境的 Qt 5.15 是 `win32-msvc` 构建，PATH 中没有 `cl.exe`，现有 g++/MSYS2 工具链不能直接链接 Qt。GUI 需要先补 MSVC/CMake 工具链，或改用 Win32 API；这属于独立决策，不应混在业务重构里。
