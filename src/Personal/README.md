# Personal module map

This directory is the fork's own implementation area. Upstream files should only
contain small integration hooks marked with `// Personal:`.

| Module | Responsibility |
| --- | --- |
| `Tabs/` | Tab workspace, strip layout/painting, owner-drawn UI, tooltip/notice bar, tab session controller, inter-process open routing. |
| `Settings/` | Menu layout, all-settings window, keyboard shortcut overview, Personal.ini schema, window size memory, reset logic. |
| `Theme/` | Theme presets, palette loading, theme editor, import/export, dialog chrome; `ThemeStyles.inl`/`ThemePalette.inl` hold personal default-style and palette-editor logic included by `Styles.cpp`. |
| `Search/` | Global search window, result collection, options and persistence. |
| `Storage/` | Local/WebDAV backup, restore archive, credentials, config manager. |
| `Syntax/` | Legacy syntax override/binding compatibility; `StyleSyntax.inl` holds personal syntax-scheme integration included by `Styles.cpp`. |
| `Resources/` | Personal dialogs, strings, resource IDs; included by the official rc files. |
| `PersonalCommands.inl` | Thin command entry included by `MsgCommand`. |

## Integration hooks in upstream files

- `src/Notepad4.cpp` includes the personal modules and `TabSession.inl` /
  `PersonalCommands.inl`; remaining code is file/message/state integration.
- `src/Notepad4.rc` and `locale/zh-Hans/Notepad4.rc` include the personal
  resource scripts.
- `src/resource.h` includes `Personal/Resources/Personal_res.h`.
- `src/Styles.cpp` still contains personal theme initialization/default-style
  code; this is the largest remaining structural exception.
- `src/Dialogs.cpp` still contains personal keyboard-shortcut/help dialogs.
- `build/Personal.props` owns personal source globs, theme copies and default
  config copies; `Notepad4.vcxproj` only imports it.

## Rules

- New personal source files live under this directory and are picked up by
  `build/Personal.props`.
- Do not add per-file entries to the upstream Visual Studio project.
- Put user-visible strings and dialog templates in `Resources/`, not in the
  upstream rc files.
- Keep `Config/Personal.ini` as the single personal settings file; official
  `Notepad4.ini` must not contain personal keys.
