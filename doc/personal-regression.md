# Personal regression checklist

Run from the repository root after a Release x64 build:

```powershell
build\VisualStudio\build.bat Build x64 Release 1
locale\build.bat Build x64 Release 1
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\check-upstream-drift.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\check-commit-language.ps1 -Count 1
```

## Dialog smoke test

Launch the app from Explorer (not an elevated shell) and open each window:

| Command | Window | Key control |
| --- | --- | --- |
| `40818` | WebDAV | 203 URL |
| `40824` | All Settings | 229 query |
| `40822` | Backup and Restore | 234 version list |
| `40910` | Manage Themes | theme editor |
| `40827` | Keyboard Shortcuts | 232 query |
| `40815` | Global Search | 201 query |

Last result: all six windows open with the expected controls.

## Manual checks

- Settings: resize window, restart, size is restored; inline tab width / autosave
  interval / long-line column / column-wrap values accept 1..limit and reject
  invalid values.
- WebDAV: URL presets, password show/hide, optional proxy field, inline test
  status.
- Backup: version size, archive file count; double-click a version (or use
  Preview) to open the line-level diff. Text files show `+` / `-` lines and
  line numbers, binary syntax bundles show a binary notice, and large files
  fall back to a line-count summary.
- Tabs: middle-click close, `Ctrl+Shift+T`, context menu, restart restores tabs.
- Menus: grouped-menu and tabs switches keep the dropdown open; the change is
  applied after the dropdown closes, and is not lost if the menu is dismissed.
- Search: scope, history, regex options and title result count. A query with
  `|` or `\` must survive a restart through the escaped `SearchHistory` value.
- WebDAV: a connection test against an unreachable URL must return an error
  (it may take the network timeout) instead of crashing the process.

## Known limits

- The harness cannot inject keyboard input into the elevated app process, so
  search snippet/regex visual typing still needs a manual pass.
- 200% display scaling is not available in this environment; 144% has been
  checked. Review `Settings_Layout` and dialog templates on a 200% machine.
- Personal CI is configured but has not yet run on GitHub.
