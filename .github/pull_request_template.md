## 背景

说明为什么需要这次改动，关联的 issue/讨论。

## 改动

- [ ] 功能/修复内容
- [ ] 影响的共享文件与 `// Personal:` 钩子
- [ ] 资源/设置/Personal.ini 变化

## 验证

- [ ] `build\VisualStudio\build.bat Build x64 Release 1`
- [ ] `locale\build.bat Build x64 Release 1`
- [ ] 手动回归：标签页 / 设置 / WebDAV / 备份 / 主题 / 搜索
- [ ] `scripts\check-upstream-drift.ps1`
- [ ] 新提交使用中文（`scripts\check-commit-language.ps1`）

## 风险

说明可能的回归点、需要重启的项、未覆盖的测试。
