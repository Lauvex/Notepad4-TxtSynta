# Notepad4 TxtSyntax 二开接入清单

以官方 `v26.10r6392`（`46405bb8`）为比对起点。个人版提交 `91723dd9` 及其后的工作树改动都属于本次保留范围。功能验收及迁移顺序见 [已确认方案](personal-refactor-review.md)。

| 功能 | 二开归属 | 上游接入与兼容性核对 |
| --- | --- | --- |
| 多标签页 | `src/Personal/Tabs/`（`TabBarUi.*`、`TabSession.inl`） | `Notepad4.cpp` 只保留启动、文件加载/保存、关闭、窗口消息和尺寸钩子。开关读取 `Personal.ini` 的 `PersonalTabs`。会话层暂时通过 `TabSession.inl` 复用编辑器文件状态。回归全局搜索跳转、自动保存和文件监视。 |
| TXT Syntax | `scintilla/lexers/LexTxtSyntax.cxx`、`src/EditLexers/stlTxtSyntax.cpp` | Scintilla 的语言声明及模块注册、编辑器扩展名和语言样式。回归默认 `.txt` 识别及切换官方纯文本。 |
| 旧版自定义高亮配置兼容 | `src/Personal/Syntax/SyntaxConfig.*` | 保留旧版配置的读取和归档。已移除高亮管理器、编辑窗口和菜单入口。内置语言和 TXT Syntax 继续沿用原有入口。 |
| 主题和自定义配色 | `src/Personal/Theme/PersonalThemes.*`、`src/Personal/Theme/ThemeEditor.*`、`res/themes/` | `Styles.cpp` 加载主题和语法样式，主窗口负责界面重绘。保留主题 ID、三个自定义文件名、旧配色迁移和实时预览。 |
| 菜单与设置 | `src/Personal/Settings/MenuLayout.*`、`SettingsDialog.*`、`PersonalSettings.*`、`src/Personal/Resources/` | 个人设置统一走 `Config/Personal.ini` 的 schema（`Version`、整数/布尔/字符串）；官方 `[Settings]`/`[Settings2]` 不再承载个人键。设置窗口可缩放、搜索带计数、重置全部会同时重置 `Personal.ini`。 |
| 全局搜索 | `src/Personal/Search/GlobalSearch.*` | 主窗口提供命令、最近文件、现有标签及正文索引，回归搜索结果跳转和快捷键。 |
| 快捷键、编码入口与帮助 | `src/Personal/Settings/KeyboardShortcuts.cpp`、`Notepad4.cpp`、语言资源 | `Dialogs.cpp` 只保留个人帮助链接和消息框父窗口钩子。回归快捷键汇总搜索、状态栏编码选择及个人版帮助入口。 |
| 本地备份与 WebDAV | `src/Personal/Storage/PersonalStorage.*` | 数据目录、备份配置、Windows 凭据及恢复回调。归档索引保持兼容：`SyntaxConfigs` 为 20，`Personal.ini` 追加为 21；工厂重置只要求 `Notepad4.ini-default`，其余默认文件可缺省。 |
| matepath | `matepath/src/` | 继续接入统一配置目录，保持独立构建和执行。 |
| 构建与发布 | `build/`、`locale/`、`tools/`、`.github/workflows/` | 个人源文件由 `Personal.props` 通配；构建把 `doc/*.ini` 复制为输出目录的 `*-default`；`.gitattributes` 让 rc 以 CRLF 字节原样存储；`scripts/check-upstream-drift.ps1` 核对分支策略与共享文件偏离。 |

## 语法高亮配置

| 相对当前配置目录 | 用途 |
| --- | --- |
| `Syntax/Overrides/Styles.ini` | 按内置语言保留样式覆盖。恢复语言样式只重置该语言的段落。 |
| `Syntax/Overrides/plain-text.ini`、`Syntax/Overrides/txt-syntax.ini` | 旧版管理器保存过的纯文本和 TXT Syntax 规则。 |
| `Syntax/Overrides/Bindings.ini` | 记录用户确认的扩展名绑定。 |
| `Syntax/Custom/<方案 ID>.ini` | 独立文本规则和内置语言配色副本。备份窗口的「语法高亮」可恢复这组文件和以上覆盖。 |

已保存的高亮配置继续按原格式加载。配置没有随管理器移除而删除。

## 本地验收记录

- **标签页。** 用资源管理器打开混合换行符文件，搁置提示后再打开文件，同一窗口继续接收。另验收冷启动多选、并发启动、35 个路径的单次打开、重复文件、显式新窗口、禁用标签、关闭时取消和保存、19 个标签溢出，以及拖动换序。使用独立测试构建模拟 96、144、192 DPI，检查标签和提示栏的尺寸及字体。真实桌面为 144 DPI。
- **紧凑标签栏。** 标签栏高度为 26 个逻辑像素。绘制和点击共用按钮位置。用真实鼠标验收固定、关闭保护、取消固定、关闭非当前标签及有未保存修改时取消关闭。已复测 19 个标签下的滚动、拖动换序和溢出列表。
- **高亮。** 验收 Python 预览并取消、单语言样式恢复、C/C++ 样式保留、配色副本、规则表单、首条命中、主题切换、打开和保存预设 INI、扩展名冲突与自动绑定。通过「语法高亮」恢复范围逐字节恢复样式和方案配置。
- **主题和弹窗。** 验收新增的 10 个预设的行号区宽度、当前行与选区显示、3 个自定义槽位、颜色预览与取消、默认分组菜单。验证简中管理资源、窗口靠边时的位置，以及主题管理、确认、选色和添加规则窗口相对各自所属窗口的居中位置。
- **构建与配置。** Visual Studio Release x64 通过，包含 Notepad4、matepath 和简中语言资源。核对 CodeLite 项目引用与 MinGW 对二开目录的编译规则。当前环境的实际编译验证使用 Visual Studio。测试进程使用独立窗口类和配置目录，正式 Notepad4.ini 的 SHA-256 在验收前后相同。
