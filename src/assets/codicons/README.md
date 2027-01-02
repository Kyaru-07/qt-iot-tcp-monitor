# Codicons 图标字体

本目录是 VS Code 图标库 **Codicons** 的字体与逐图标 SVG，用于本项目界面的图标。

- 来源：<https://github.com/microsoft/vscode-codicons>（npm 包 `@vscode/codicons`，版本 `0.0.46-24`，字体版本 1.15）
- 内容（按本项目需要精简过，只保留下面 62 个图标）：
  - `codicon.ttf`：图标字体，经 `src/codicons.qrc` 编进程序资源，路径 `:/codicons/codicon.ttf`
  - `icons/*.svg`：62 个逐图标 SVG（取自包的 `src/icons`，把 `currentColor` 换成固定色 `#4a5568`），
    资源路径 `:/icons/<图标名>.svg`
  - `codicon.csv`：保留图标的名称 → 码点对照表（列：`short_name, character, unicode`）
  - `LICENSE`：图标字体的 CC-BY-4.0 许可；`LICENSE-CODE`：生成代码的 MIT 许可

保留的 62 个图标（按用途）：

- 导航：`dashboard` `device-desktop` `output` `history`
- 监听 / 连接：`play` `debug-stop` `debug-pause` `radio-tower` `plug` `debug-disconnect` `refresh`
- 状态 / 告警 / 反馈：`circle-filled` `circle-outline` `pass-filled` `circle-slash` `warning` `bell`
  `bell-dot` `error` `error-small` `info` `check` `check-all` `close`
- 设备与控制 / 遥测：`record-keys` `arrow-up` `arrow-down` `arrow-swap` `pulse` `graph` `clock`
  `calendar` `sync`
- 日志 / 搜索 / 筛选：`search` `filter` `list-filter` `eye` `eye-closed` `trash` `copy` `export`
  `table` `list-unordered` `list-tree` `debug-console` `terminal` `sort-precedence` `ellipsis`
- 存储 / 文件 / 编辑：`database` `save` `folder` `file` `add` `edit`
- 设置 / 其他：`settings-gear` `question` `key` `lock` `link` `loading` `chevron-right` `chevron-down`

其余 684 个 Codicons 图片已从仓库删掉（需要时再从原包 `实验2\codicons\codicons-0.0.46-24` 拷回并补进 `src/codicons.qrc`）。
`codicon.ttf` 字体本身仍是完整版（746 个字形），`IconFont` 的理论可用名不限于这 62 个。
- 许可要求：图标使用 CC-BY-4.0，需保留出处与许可说明（即本文件与两个 LICENSE 文件，随仓库和发行包一起保留）。

## 在 Qt Designer 里用（不需要写代码）

1. 打开 `.ui` 文件，选中要加图标的控件（或打开列表控件的「编辑列表窗口部件」，选中某个条目）；
2. 属性面板里找到 `icon`，点右侧下拉箭头 → **选择资源…**（Choose Resource…）；
3. 在资源树的 **/icons** 下选一个 `.svg`（如 `dashboard.svg`）；
4. 确定后，`.ui` 里会存成 `:/icons/dashboard.svg`。

> 注意：Qt Creator 20.0.1 内置的 Designer 组件（Qt6DesignerComponents 6.11.1）在「编辑列表窗口部件」
> 对话框里选图标时会访问违例闪退。侧栏条目现在由 `mainwindow.cpp` 的 `setupNavigation()` 用代码重建并设图标，
> 不要在 Designer 里给列表条目设 icon；其他控件的图标也建议在 `ui->setupUi(this)` 之后用代码
> `setIcon(QIcon(":/icons/xxx.svg"))` 设置。

不要点「从主题设置图标」（Set Icon From Theme）：那是系统图标主题（`QIcon::fromTheme`），不是 Codicons。

## 在代码里用

```cpp
item->setIcon(QIcon(QStringLiteral(":/icons/dashboard.svg")));   // 直接用 qrc 里的 SVG（需链接 Qt6::Svg）

// 需要按颜色/字号动态出图时，用字体渲染（封装类在 src/ui/iconfont.h/.cpp）：
item->setIcon(IconFont::icon(QStringLiteral("dashboard"), QColor(0x4a, 0x55, 0x68), 18));
label->setFont(IconFont::font(20));
label->setText(IconFont::glyph(QStringLiteral("warning")));
```

图标名 = Codicon 的 CSS 类名 `codicon-xxx` 去掉前缀的 `xxx`，例如 `dashboard`、`device-desktop`、`output`、
`history`、`warning`、`play`、`debug-stop`、`bell`。名字是否存在可用 `IconFont::hasGlyph(name)` 查，或查 `codicon.csv`。
