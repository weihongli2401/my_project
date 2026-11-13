# 06 · 实施路线图

## 原则

- 一次只做一个垂直切片；
- 每个切片从端口/测试开始，再写 SQL，再写服务，最后接菜单；
- 切片未通过验收，不开始下一个；
- 每个切片都必须有：领域/服务测试、SQLite 集成测试、权限反向测试、失败回滚测试、控制台脚本回归；
- 不在浏览器/终端里“点一遍看起来没报错”就算完成。

## 切片 0：框架基线（当前）

- [x] 目录和分层；
- [x] Result/Error；
- [x] Money/Timestamp；
- [x] 领域枚举/实体；
- [x] 预算状态机；
- [x] 权限矩阵；
- [x] 输入校验；
- [x] 端口/DTO/服务骨架；
- [x] SQLite 连接与 schema；
- [x] UnitOfWork 事务骨架；
- [x] 控制台编码；
- [x] 框架测试；
- [x] 逐文件/类/函数文档。

完成标准：`mingw32-make test` 通过，`ledger_v2.exe --check` 通过。

## 切片 1：认证与账户

范围：

- UserRepository 的 SQLite 实现；
- 密码散列实现（替换 StubPasswordHasher）；
- AuthService::login/registerUser/logout；
- AdminService::listUsers/createUser/updateUser；
- 注册/登录/账户菜单；
- 登录失败、停用、重复用户名、同名重试、老板自降级等测试。

完成标准：

- 正确密码登录；错误密码/停用账户失败；
- 注册后能登录；重复用户名被拒绝；失败不残留用户；
- 老板能创建/修改账户；员工/财务不能；
- 所有写操作同事务；
- 菜单可以注册、登录、退出。

## 切片 2：项目与收支

范围：

- ProjectRepository/RecordRepository 的 SQLite 实现；
- AdminService 项目部分；
- RecordService::createRecord/updateRecord/queryRecords/employeeBalance；
- 员工记账菜单、查询菜单；
- 余额一致性测试；
- 记录修改前后快照。

完成标准：

- 正/负金额、余额计算；
- 员工不能看/改他人记录；
- 修改记录后余额更新；
- 多条件查询；
- 记录和日志同事务。

## 切片 3：预算与执行

范围：

- BudgetRepository/ApprovalRepository 的 SQLite 实现；
- BudgetService::submitBudget/reviewBudget/queryBudgets/pendingPriority；
- BudgetExecutionService::recalculate；
- 预算提交/审批/优先级菜单；
- 五状态和执行额测试。

完成标准：

- 待审批 -> 批准/拒绝；拒绝理由必填；
- 重复审批冲突；
- 关联支出后部分执行/已执行；
- 修改/解除关联后执行额重算；
- 优先级排序正确且只影响展示。

## 切片 4：财务、统计、日志

范围：

- ReportRepository/LogRepository 的 SQLite 实现；
- ReportService、AnalyticsService、LogService；
- 异常报告、统计、日志菜单；
- 员工/老板/财务可见范围测试。

完成标准：

- 财务提交报告、老板查看、财务看自己；
- 统计净额与公司余额一致；
- 日志永久追加、员工只看自己；
- 统计按员工/项目/类别。

## 切片 5：控制台体验与端到端

范围：

- 所有菜单的返回/取消/EOF；
- 失效输入、空列表、超长文本；
- 中文编码 auto/gbk/utf8；
- 失败后重试与事务恢复；
- 端到端脚本：员工记账 -> 预算 -> 老板审批 -> 支出 -> 财务报告 -> 老板查看日志。

完成标准：

- 所有角色主流程可走通；
- 关键异常不崩溃；
- 重启后数据仍在；
- `--check` 和完整测试通过；
- 文档状态更新。

## 切片 6：替换旧 code

- 旧 `code/` 保留为 `code-v1-reference`（或 Git tag）；
- 新 `code-v2/` 通过验收后改名为 `code/`；
- 更新根 README 和提交说明；
- 不在同一次提交里同时改业务和换目录。

## 风险与对策

| 风险 | 对策 |
|---|---|
| 一次实现太多，UI 和服务互相污染 | 垂直切片，先服务测试后菜单 |
| SQL 散落 | 只允许出现在 infrastructure Repository |
| 状态转换绕过状态机 | code review 检查 `status =` 赋值 |
| 事务和日志不一致 | 强制传 UnitOfWork 给 AuditService |
| 编码回归 | 每个切片跑 gbk/utf8 输出检查 |
| 同名/重复提交回归 | 固定测试：失败后同名同键重试 |
| 旧功能丢失 | 旧 code 保留，直到新版本通过验收 |

## 每切片交付物

1. 服务接口实现；
2. SQLite Repository；
3. 单元/集成测试；
4. 控制台菜单；
5. 文档状态更新；
6. 一次独立 Git 提交。
