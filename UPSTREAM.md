# 上游同步与分支约定

本项目是 Notepad4（`zufuliu/notepad4`）的个人二开。目标不是另起一个编辑器，而是**在官方骨架上做薄钩子**，让上游合并保持可操作。

## 分支模型

| 分支 / 引用 | 用途 | 规则 |
| --- | --- | --- |
| `main`（本地） | 官方基线镜像，当前对齐 `v26.10r6392`（`46405bb8`） | **只允许 fast-forward**；不提交个人改动，不从个人分支合并进来 |
| `personal/rebuild-v26.10r6392` | 个人默认分支（远端 HEAD） | 所有个人功能在这里提交 |
| `upstream` remote | `https://github.com/zufuliu/notepad4.git` | 只 fetch，不 push |
| `personal` remote | `https://github.com/Lauvex/Notepad4-TxtSyntax.git` | 个人分支与标签的发布目标 |

`main` 与个人默认分支互不合并。上游更新只通过 `upstream` 的 tag 进入个人分支。

## 上游同步流程

```text
git fetch upstream --tags
git switch -c sync/v26.11rXXXX personal/rebuild-v26.10r6392
git merge upstream/v26.11rXXXX
# 解决共享文件中的 // Personal: 钩子冲突
# 构建 Release x64 + 跑个人回归清单
git tag personal-v26.11rXXXX-1
```

建议开启 `git config rerere.enabled true`，冲突解决会被记住。合并后用 `git range-diff` 对比个人补丁在新基线上的变化。

## 代码边界

- 个人实现放在 `src/Personal/**`，官方文件只留入口级钩子，统一标记 `// Personal:`。
- 官方文件中的 `// Personal:` 钩子清单见 [二开接入清单](doc/personal-integration-map.md)；新增钩子必须同步更新该文档。
- 新个人源文件通过 [Personal.props](build/Personal.props) 的通配符自动加入工程，不再逐文件修改 `Notepad4.vcxproj`。
- 个人资源与字符串后续放入 `src/Personal/Resources/`，官方 `.rc` 只保留一行 include；个人控件/命令 ID 使用保留段。
- 个人设置写入 `Config/Personal.ini`，不混入官方 `[Settings]`（官方保存会整段替换该 section）。

## 共享文件偏离预算

以官方基线 `46405bb8` 为参照，发布前检查：

- `src/Notepad4.cpp` 的个人偏离应逐步收敛到 300 行以内（当前主要是 `Tabs_*` 尚未迁出）。
- 其他共享文件只允许钩子级改动；超过约 50 行的个人逻辑应迁入 `src/Personal/`。
- 新增/删除官方文件必须记录在接入清单中。

## 回归清单

每次合并上游后至少验证：

1. 标签页：新建/打开/切换/拖动/固定/关闭/单标签。
2. 备份与恢复：本地、WebDAV（坚果云与通用服务器）、密码凭据。
3. 弹窗：固定深浅配色、主题切换。
4. 「全部设置」窗口、菜单布局、全局搜索。
5. TXT Syntax 与中文资源。

## 最近同步记录

| 日期 | 官方基线 | 个人默认分支 | 备注 |
| --- | --- | --- | --- |
| 2026-12-05 | `v26.10r6392`（`46405bb8`） | `personal/rebuild-v26.10r6392` | 当前基线；个人模块已迁入 `src/Personal/`，设置与资源结构待继续拆分 |
