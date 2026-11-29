# 06 · 实施状态与后续边界

## 1. 已完成

### 框架基线

- [x] core/domain/application/infrastructure/presentation 分层；
- [x] Result/Error/Money/Timestamp；
- [x] 领域枚举、实体、过滤条件；
- [x] 预算状态机；
- [x] 权限矩阵；
- [x] 输入校验；
- [x] 端口、DTO、服务接口；
- [x] SQLite schema、UnitOfWork、Repository；
- [x] 控制台编码；
- [x] 框架/集成测试；
- [x] 逐文件/类/函数文档。

### 认证与账户

- [x] 加盐迭代 SHA-256；
- [x] 登录、注册、登出；
- [x] 账户查询、创建、修改权限/状态/密码；
- [x] 默认账户种子；
- [x] 登录失败、停用、重复用户名、权限反向测试。

### 项目与收支

- [x] ProjectRepository / RecordRepository；
- [x] 项目创建/修改；
- [x] 收支新增/修改/查询；
- [x] 有符号金额、余额、负余额；
- [x] 记录修改前后快照；
- [x] 多条件查询；
- [x] 记录与日志同事务。

### 预算与执行

- [x] BudgetRepository / ApprovalRepository；
- [x] 提交、审批、拒绝理由、重复审批；
- [x] 五状态；
- [x] 关联支出执行额重算；
- [x] 修改/解除关联后的状态回退；
- [x] 账户级别 + 项目级别优先级排序。

### 财务、统计、日志

- [x] ReportRepository / LogRepository；
- [x] 财务异常报告、老板查看、财务看自己；
- [x] 统计（员工/项目/类别）；
- [x] 公司余额/员工余额；
- [x] 日志永久追加、员工只看自己；
- [x] 关键操作日志。

### 控制台

- [x] 登录、注册；
- [x] 员工菜单；
- [x] 老板菜单；
- [x] 财务菜单；
- [x] 账户/项目管理；
- [x] 统计/报告/日志/余额一览；
- [x] EOF、空输入、返回/取消；
- [x] auto/utf8/gbk 编码。

### UML

- [x] 重画类图、包图、用例图、时序图；
- [x] 保留原 UML 类型，不把用例图/时序图改成别的图；
- [x] 增加 `UML/UML与代码对应说明.md`，逐项映射代码文件/类/方法。

### 测试辅助

- [x] `tools/reset-data.ps1`：删除默认/指定/全部测试数据库；
- [x] `tools/reset-data.bat`：Windows 双击/命令行入口；
- [x] 删除后调用 `--check` 重新建库和写入默认账户。

### 验证

- [x] `mingw32-make test` 通过；
- [x] `ledger_v2.exe --check` 通过；
- [x] 默认账户可登录；
- [x] 员工/老板/财务主流程手工验证；
- [x] 脚本化输入验证员工新增/查询/预算、老板审批、财务报告。

## 2. 当前不做

- 不实现 GUI。实验三不强制图形界面；当前 Qt 工具链是 MSVC，现有 g++ 不能直接链接。
- 不补实验一的共享账本/邀请/结算。
- 不接外部财务系统、银行、工资、税务。
- 不设量化性能指标。
- 不实现独立安全模块。
- 不删除业务记录/日志。

## 3. 后续可选增强

如果课程或后续实验需要，可以按以下顺序做：

1. **端到端脚本测试**：把控制台输入序列固化为测试脚本，覆盖每个菜单。
2. **数据迁移**：为旧 `code/` 数据提供迁移工具（当前不兼容）。
3. **GUI**：确定 MSVC/Qt 或 Win32 工具链后单独实现，不混入业务层。
4. **性能与索引**：在真实数据规模下评估 WAL、分页、统计 SQL。
5. **密码方案升级**：Argon2/bcrypt/PBKDF2。

## 4. 风险与约束

| 风险 | 当前对策 |
|---|---|
| 应用服务绕过权限 | 服务入口统一 `AuthorizationPolicy::require` |
| 预算状态被直接改 | 唯一入口 `BudgetStateMachine` |
| SQL 散落 | 只在 infrastructure Repository |
| 日志与业务不一致 | `AuditService` 强制共享 UnitOfWork |
| 中文终端乱码 | `StdConsoleIO` 编码转换 + `--encoding` |
| 头文件改动导致旧对象 ABI 不一致 | Makefile 使用 `-MMD -MP` 依赖文件 |
| EOF 导致菜单死循环 | `ConsoleIO::eof` + `InputClosed` 退出 |
| 用户名唯一导致“重建同名”失败 | 提供账户修改权限/密码，而不是重复创建 |
