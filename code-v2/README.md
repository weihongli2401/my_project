# 多人共享记账系统 v2 · 框架阶段

这是按第三版需求重建的 C++17 框架，不是可用业务版本。当前只完成：

- 分层目录和依赖方向；
- `Result` / `Error` 错误模型；
- 金额、时间、领域枚举、实体、查询条件；
- 预算状态机、权限矩阵、输入校验；
- Repository / UnitOfWork / Clock / PasswordHasher 端口；
- 应用服务接口和 `NotImplemented` 骨架；
- SQLite 连接、schema 初始化和 UnitOfWork 骨架；
- 控制台编码适配和框架自检外壳；
- 框架测试。

登录、账户、记账、预算、统计、日志等业务用例目前返回 `NotImplemented`。后续按垂直切片实现，见 [docs/06-implementation-roadmap.md](docs/06-implementation-roadmap.md)。

## 编译与运行

```bash
cd code-v2
mingw32-make
./ledger_v2.exe --check
./ledger_v2.exe
```

测试：

```bash
mingw32-make test
```

默认数据库：`data/ledger-v2.db`。可以指定：

```bash
./ledger_v2.exe --db data/my-ledger.db
./ledger_v2.exe --encoding gbk
```

## 目录

```text
code-v2/
├── docs/                    设计与逐文件/逐函数说明
├── include/ledger/
│   ├── core/                错误、Result、金额、时间
│   ├── domain/              枚举、实体、过滤条件、状态机、权限、校验
│   ├── application/         端口、DTO、服务骨架
│   ├── infrastructure/      SQLite、时钟、密码散列占位
│   └── presentation/        控制台 IO 和框架外壳
├── src/                     与 include 对应的实现
├── tests/                   框架测试
├── Makefile
└── README.md
```

## 阅读顺序

1. [docs/00-overview.md](docs/00-overview.md)：框架范围和当前状态。
2. [docs/01-requirements-and-acceptance.md](docs/01-requirements-and-acceptance.md)：用例验收矩阵。
3. [docs/02-architecture.md](docs/02-architecture.md)：分层、依赖、错误和事务。
4. [docs/03-database-schema.md](docs/03-database-schema.md)：数据库结构。
5. [docs/04-budget-state-machine.md](docs/04-budget-state-machine.md)：预算状态机。
6. [docs/05-file-class-function-reference.md](docs/05-file-class-function-reference.md)：每个文件、类、函数的职责。
7. [docs/06-implementation-roadmap.md](docs/06-implementation-roadmap.md)：后续实现顺序和完成标准。

## 范围假设

- 严格按第三版需求；不补实验一的共享账本/结算功能。
- 使用控制台界面；GUI 不在本阶段范围。
- 允许全新数据库，不兼容旧 `code/` 的数据。
- 旧 `code/` 保留作对照，验收通过后再替换。
