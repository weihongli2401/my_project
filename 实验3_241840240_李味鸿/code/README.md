# 多人共享记账系统 v2

按第三版需求重新设计的 C++17 控制台应用。使用分层架构、SQLite 持久化和可回归测试。

## 功能

- 登录、注册、登出；注册只需用户名、密码、权限。
- 员工：收支记录新增/修改/查询、本人余额、预算申请、统计、本人日志。
- 老板：全公司账本/预算/统计/日志、预算审批、账户管理、项目管理、异常报告、员工余额一览。
- 财务：全公司账本/预算/统计/日志、异常报告、员工余额一览。
- 预算五状态：待审批、已批准、已拒绝、部分执行、已执行。
- 预算执行额根据关联支出自动重算；优先级 = 账户级别 + 项目级别，仅作展示/参考。
- 操作日志永久追加；修改记录保存前后快照。
- 中文控制台编码自动适配：`auto` / `utf8` / `gbk`。
- SQLite 持久化；默认账户和项目首次启动自动创建。

## 编译与运行

```bash
cd code-v2
mingw32-make
./ledger_v2.exe
```

## 重置测试数据

仅用于测试，不是软件内部功能：

```bat
tools\reset-data.bat -Force
```

默认删除 `data/ledger-v2.db` 及其 `-wal/-shm/-journal`，然后调用 `--check` 重新初始化默认账户和项目。

清空 `data/` 下所有测试数据库：

```bat
tools\reset-data.bat -All -Force
```

指定数据库：

```bat
tools\reset-data.bat -Database my-test.db -Force
```

只删除、不重新初始化：

```bat
tools\reset-data.bat -All -Force -NoInitialize
```

注意：

- 脚本只删除 `data/` 下的 SQLite 文件，不删除代码；
- 建议先关闭正在运行的程序；
- 不加 `-Force` 时会要求输入 `y` 确认；
- 如果 `ledger_v2.exe` 还没编译，先执行 `mingw32-make`。

自检：

```bash
./ledger_v2.exe --check
```

指定数据库：

```bash
./ledger_v2.exe --db data/my-ledger.db
```

编码：

```bash
./ledger_v2.exe --encoding gbk    # 中文 Windows 控制台
./ledger_v2.exe --encoding utf8   # UTF-8 终端
./ledger_v2.exe --encoding auto   # 默认：真实控制台按当前代码页，重定向用 UTF-8
```

## 默认账户

| 角色 | 用户名 | 密码 |
|---|---|---|
| 老板 | `boss` | `Boss@123` |
| 财务 | `finance` | `Finance@123` |
| 员工 | `alice` | `Alice@123` |
| 员工 | `bob` | `Bob@123` |

首次启动自动创建。已有用户时不会覆盖。

## 控制台菜单

### 员工

1. 我的账本 / 查询
2. 新增收支记录
3. 修改收支记录
4. 预算申请（查看/提交）
5. 统计分析
6. 操作日志
0. 退出登录

### 老板

1. 全部账本 / 查询
2. 待审批预算（按优先级）
3. 审批预算
4. 账户管理（查看/创建/修改权限和密码）
5. 项目管理
6. 统计分析
7. 异常报告
8. 操作日志
9. 员工余额一览
0. 退出登录

### 财务

1. 全部账本 / 查询
2. 预算查询
3. 统计分析
4. 提交异常报告
5. 查看异常报告
6. 操作日志
7. 员工余额一览
0. 退出登录

## 架构

```text
presentation  ConsoleIO / ConsoleApp
      ↓
application   Auth/Admin/Record/Budget/Report/Analytics/Log 服务
      ↓
domain        枚举/实体/状态机/权限/校验
      ↓
core          Result/Error/Money/Timestamp
      ↑
infrastructure SQLite Repository / UnitOfWork / Clock / PasswordHasher / Seed
```

- 只有 `main.cpp` 同时看到所有层；
- 应用层不出现 SQL 和 `std::cin/std::cout`；
- 权限只经过 `AuthorizationPolicy`；
- 预算状态只经过 `BudgetStateMachine`；
- 写操作和审计日志共享一个 `UnitOfWork` 事务。

## 目录

```text
code-v2/
├── docs/
├── include/ledger/core|domain|application|infrastructure|presentation
├── src/
├── tests/framework_tests.cpp
├── tools/reset-data.ps1
├── tools/reset-data.bat
├── data/
├── Makefile
└── README.md
```

## 测试

```bash
mingw32-make test
```

覆盖：

- Money/Timestamp/Result；
- 预算状态机、权限矩阵；
- 登录、注册、账户创建/修改；
- 收支新增/修改/余额；
- 预算提交、审批、重复审批、执行额重算；
- 统计/公司余额；
- 异常报告与重复报告；
- 日志范围；
- 优先级排序；
- SQLite schema 与事务。

## UML

按原图四种类型重画，并给出了逐项代码映射：

- [UML 类图](UML/UML类图.png)
- [UML 包图](UML/UML包图.png)
- [UML 用例图](UML/UML用例图.png)
- [UML 时序图](UML/UML时序图.png)
- [UML 与代码对应说明](UML/UML与代码对应说明.md)

## 文档

- [docs/00-overview.md](docs/00-overview.md)
- [docs/01-requirements-and-acceptance.md](docs/01-requirements-and-acceptance.md)
- [docs/02-architecture.md](docs/02-architecture.md)
- [docs/03-database-schema.md](docs/03-database-schema.md)
- [docs/04-budget-state-machine.md](docs/04-budget-state-machine.md)
- [docs/05-file-class-function-reference.md](docs/05-file-class-function-reference.md)
- [docs/06-implementation-roadmap.md](docs/06-implementation-roadmap.md)

## 说明

- 旧 `code/` 保留作对照，v2 使用新数据库。
- 当前为控制台界面；实验三不强制 GUI。
- 密码使用加盐、迭代 SHA-256，仅用于课程项目；生产应使用 Argon2/bcrypt/PBKDF2。
- 不接外部财务系统，不做银行/工资/税务，不设量化性能指标。
