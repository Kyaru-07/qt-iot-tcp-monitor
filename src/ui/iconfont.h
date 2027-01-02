#ifndef ICONFONT_H
#define ICONFONT_H

#include <QColor>
#include <QFont>
#include <QIcon>
#include <QPixmap>
#include <QString>

// Codicons 图标字体（VS Code 使用的图标库）的轻量封装。
// 字体文件经 src/codicons.qrc 编进程序资源：:/codicons/codicon.ttf
//
// 用法示例：
//   QListWidgetItem *item = new QListWidgetItem(tr("总览"));
//   item->setIcon(IconFont::icon(QStringLiteral("dashboard"), QColor(0x4a, 0x55, 0x68), 18));
//
//   // 只想要字符，自己给 QLabel / QPushButton 设字体也行：
//   label->setFont(IconFont::font(20));
//   label->setText(IconFont::glyph(QStringLiteral("warning")));
//
// 图标名字来自 Codicons 的 CSS 类名去掉 "codicon-" 前缀，
// 完整对照表在 src/assets/codicons/codicon.csv（short_name,unicode）。
class IconFont
{
public:
    // 字体是否成功加载（第一次调用任何接口时自动加载）。
    static bool ensureLoaded();
    // 某个图标名是否存在。
    static bool hasGlyph(const QString &name);

    // 图标名 → 图标字符（如 "dashboard"），名字不存在时返回空串。
    static QString glyph(const QString &name);
    // 用图标字体写字的 QFont。
    static QFont font(int pixelSize);
    // 把一个图标画成固定颜色的位图 / QIcon（QIcon 同时带 1x、2x 两张图）。
    static QPixmap pixmap(const QString &name, const QColor &color, int size = 16);
    static QIcon icon(const QString &name, const QColor &color, int size = 16);
    // 颜色取界面的文本色（QPalette::WindowText）。
    static QIcon icon(const QString &name, int size = 16);
};

#endif // ICONFONT_H
