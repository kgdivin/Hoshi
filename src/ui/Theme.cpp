#include "Theme.h"

#include "../core/Registry.h"

#include <QApplication>
#include <QFontDatabase>
#include <QPainter>
#include <QRadialGradient>

#include <cmath>
#include <QPainterPath>
#include <QPalette>
#include <QPixmap>
#include <QStyleFactory>
#include <QtMath>

namespace Theme {

namespace {
QString g_display = QStringLiteral("Unbounded");
QString g_text = QStringLiteral("Figtree");

QString hex(const QColor& c) { return c.name(QColor::HexRgb); }
} // namespace

QString displayFamily() { return g_display; }
QString textFamily() { return g_text; }

QFont font(int px, int weight, bool display) {
    QFont f(display ? g_display : g_text);
    if (display && g_display == QLatin1String("Unbounded")) {
        // Unbounded est large : on le dessine un peu plus petit pour garder les mêmes mises en page,
        // et en Medium à la place du SemiBold (graisse absente).
        px = qMax(10, int(px * 0.78 + 0.5));
        if (weight == QFont::DemiBold)
            weight = QFont::Medium;
    }
    f.setPixelSize(px);
    f.setWeight(static_cast<QFont::Weight>(weight));
    f.setHintingPreference(QFont::PreferNoHinting);
    return f;
}

void apply(QApplication& app) {
    // Polices intégrées (SIL Open Font License).
    for (const char* f : {":/fonts/Figtree_400.ttf", ":/fonts/Figtree_500.ttf", ":/fonts/Figtree_600.ttf", ":/fonts/Figtree_700.ttf",
                          ":/fonts/Unbounded_500.ttf", ":/fonts/Unbounded_700.ttf", ":/fonts/Unbounded_800.ttf"}) {
        const int id = QFontDatabase::addApplicationFont(QString::fromLatin1(f));
        if (id < 0)
            qWarning("Police non chargée : %s", f);
    }
    const QStringList fams = QFontDatabase::families();
    if (!fams.contains(g_text))
        g_text = app.font().family();
    if (!fams.contains(g_display))
        g_display = g_text;

    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QPalette pal;
    pal.setColor(QPalette::Window, Color::bg);
    pal.setColor(QPalette::WindowText, Color::text);
    pal.setColor(QPalette::Base, Color::raised);
    pal.setColor(QPalette::AlternateBase, Color::panel);
    pal.setColor(QPalette::Text, Color::text);
    pal.setColor(QPalette::Button, Color::raised);
    pal.setColor(QPalette::ButtonText, Color::text);
    pal.setColor(QPalette::Highlight, Color::aurora1);
    pal.setColor(QPalette::HighlightedText, Color::bg);
    pal.setColor(QPalette::ToolTipBase, Color::raised);
    pal.setColor(QPalette::ToolTipText, Color::text);
    pal.setColor(QPalette::PlaceholderText, Color::faint);
    pal.setColor(QPalette::Link, Color::gold);
    pal.setColor(QPalette::Disabled, QPalette::Text, Color::faint);
    pal.setColor(QPalette::Disabled, QPalette::ButtonText, Color::faint);
    pal.setColor(QPalette::Disabled, QPalette::WindowText, Color::faint);
    app.setPalette(pal);
    app.setFont(font(14));

    const QString qss = QStringLiteral(R"(
QWidget { color: %1; }
QToolTip { background: %3; color: %1; border: 1px solid %4; padding: 6px 8px; }
QLineEdit, QComboBox, QSpinBox, QPlainTextEdit, QTextEdit {
    background: rgba(255,255,255,0.06); border: 1px solid rgba(255,255,255,0.12); border-radius: 10px; padding: 6px 12px;
    selection-background-color: %6; selection-color: %7;
}
QLineEdit:hover, QComboBox:hover { border-color: rgba(255,255,255,0.22); }
QLineEdit:focus, QComboBox:focus, QPlainTextEdit:focus { border-color: %6; }
QComboBox::drop-down { border: none; width: 26px; }
QComboBox::down-arrow { image: url(:/icons/chevron.png); width: 12px; height: 7px; }
QComboBox QAbstractItemView { background: %2; border: 1px solid %4; selection-background-color: %4; outline: 0; padding: 4px; }
QPushButton {
    background: rgba(255,255,255,0.07); border: 1px solid rgba(255,255,255,0.14); border-radius: 10px; padding: 7px 16px; font-weight: 600;
}
QPushButton:hover { background: rgba(255,255,255,0.13); border-color: rgba(255,255,255,0.24); }
QPushButton:pressed { background: %2; }
QPushButton:disabled { color: %5; background: rgba(255,255,255,0.03); border-color: rgba(255,255,255,0.06); }
QPushButton:focus { border-color: %6; }
QToolButton { background: transparent; border: 1px solid transparent; border-radius: 10px; padding: 6px; }
QToolButton:hover { background: rgba(255,255,255,0.09); border-color: rgba(255,255,255,0.14); }
QToolButton:checked { background: rgba(155,107,255,0.18); border-color: rgba(155,107,255,0.7); }
QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar::handle:vertical { background: rgba(255,255,255,0.14); border-radius: 3px; min-height: 40px; }
QScrollBar::handle:vertical:hover { background: rgba(255,255,255,0.28); }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
QScrollBar::handle:horizontal { background: %4; border-radius: 3px; min-width: 40px; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: none; }
QMenu { background: %2; border: 1px solid %4; border-radius: 10px; padding: 6px; }
QMenu::item { padding: 8px 26px 8px 14px; border-radius: 6px; }
QMenu::item:selected { background: %4; }
QMenu::item:disabled { color: %5; }
QMenu::separator { height: 1px; background: %4; margin: 5px 8px; }
QCheckBox { spacing: 10px; }
QCheckBox::indicator { width: 18px; height: 18px; border-radius: 6px; border: 1px solid %5; background: %2; }
QCheckBox::indicator:checked { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 %6, stop:1 %10); border-color: %6; image: url(:/icons/check.png); }
QSlider::groove:horizontal { height: 4px; background: %4; border-radius: 2px; }
QSlider::handle:horizontal { width: 14px; height: 14px; margin: -5px 0; border-radius: 7px; background: %1; }
QTabWidget::pane { border: none; }
QTabBar::tab { background: transparent; color: %8; padding: 9px 16px; border: none; border-bottom: 2px solid transparent; font-weight: 500; }
QTabBar::tab:selected { color: %1; border-bottom-color: %6; }
QTabBar::tab:hover { color: %1; }
QTableWidget, QListWidget, QTreeWidget { background: rgba(20,23,46,0.72); border: 1px solid rgba(255,255,255,0.08); border-radius: 10px; outline: 0; }
QTableWidget::item, QListWidget::item { padding: 6px; }
QListWidget::item:selected, QTableWidget::item:selected { background: %4; color: %1; }
QHeaderView::section { background: transparent; color: %8; border: none; border-bottom: 1px solid %4; padding: 8px; font-weight: 500; }
QProgressBar { background: rgba(255,255,255,0.10); border: none; border-radius: 3px; height: 6px; text-align: center; color: transparent; }
QProgressBar::chunk { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 %6, stop:1 %10); border-radius: 3px; }
QDialog { background: %9; }
QLabel[role="muted"] { color: %8; }
QLabel[role="faint"] { color: %5; }
QFrame[role="separator"] { background: %4; max-height: 1px; min-height: 1px; border: none; }
)")
                            .arg(hex(Color::text), hex(Color::panel), hex(Color::raised), hex(Color::line), hex(Color::faint),
                                 hex(Color::aurora1), hex(Color::bg), hex(Color::muted), hex(Color::bg))
                            .arg(hex(Color::aurora2));
    app.setStyleSheet(qss);
}

QColor categoryColor(const QString& id) {
    if (id == QLatin1String("__home") || id == QLatin1String("__all")) return Color::gold;
    if (id == QLatin1String("__fav")) return Color::pink;
    if (id == QLatin1String("__recent")) return Color::teal;
    if (id == QLatin1String("__addons")) return Color::lavender;
    if (const SystemInfo* s = Registry::instance().system(id))
        return s->color;
    return Color::gold;
}

QColor onColor(const QColor& c) {
    const double l = 0.2126 * c.redF() + 0.7152 * c.greenF() + 0.0722 * c.blueF();
    return l > 0.55 ? QColor(0x1A, 0x1D, 0x2B) : QColor(Qt::white);
}

QString primaryButtonStyle(const QColor& accent, bool compact) {
    if (accent == Color::gold) {
        // Action principale de Hoshi : une aurore violet-cyan, texte blanc, bords tout ronds.
        return QStringLiteral("QPushButton { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 %1, stop:1 %2); color: white; border: none;"
                              " border-radius: %3px; padding: %4; font-family: '%5'; font-size: %6px; font-weight: 700; }"
                              "QPushButton:hover { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 %7, stop:1 %8); }"
                              "QPushButton:pressed { background: %1; }"
                              "QPushButton:disabled { background: rgba(255,255,255,0.08); color: %9; }"
                              "QPushButton:focus { outline: none; border: 2px solid white; }")
            .arg(hex(Color::aurora1), hex(Color::aurora2), compact ? QStringLiteral("16") : QStringLiteral("23"),
                 compact ? QStringLiteral("7px 18px") : QStringLiteral("11px 24px"), g_text,
                 compact ? QStringLiteral("14") : QStringLiteral("16"), hex(Color::aurora1.lighter(115)), hex(Color::aurora2.lighter(112)),
                 hex(Color::faint));
    }
    const QColor fg = onColor(accent);
    return QStringLiteral("QPushButton { background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 %1, stop:1 %8); color: %2; border: none;"
                          " border-radius: %9px; padding: %6; font-family: '%5'; font-size: %7px; font-weight: 700; }"
                          "QPushButton:hover { background: %3; }"
                          "QPushButton:pressed { background: %4; }"
                          "QPushButton:disabled { background: rgba(255,255,255,0.08); color: %10; }"
                          "QPushButton:focus { outline: none; border: 2px solid %11; }")
        .arg(hex(accent.lighter(108)), hex(fg), hex(accent.lighter(116)), hex(accent.darker(112)), g_text,
             compact ? QStringLiteral("7px 16px") : QStringLiteral("11px 22px"), compact ? QStringLiteral("15") : QStringLiteral("18"),
             hex(accent.darker(108)), compact ? QStringLiteral("15") : QStringLiteral("23"))
        .arg(hex(Color::faint), hex(Color::text));
}

QString ghostButtonStyle(int radius) {
    return QStringLiteral("QToolButton, QPushButton { background: rgba(255,255,255,0.07); border: 1px solid rgba(255,255,255,0.14);"
                          " border-radius: %1px; color: %2; padding: 6px 12px; font-weight: 600; }"
                          "QToolButton:hover, QPushButton:hover { background: rgba(255,255,255,0.14); border-color: rgba(255,255,255,0.26); }"
                          "QToolButton:checked { background: rgba(155,107,255,0.20); border-color: %3; }"
                          "QToolButton:pressed, QPushButton:pressed { background: rgba(255,255,255,0.04); }"
                          "QToolButton::menu-indicator { image: none; width: 0; }")
        .arg(radius)
        .arg(hex(Color::text), hex(Color::aurora1));
}

QString glassCardStyle(const QString& objectName, int radius) {
    return QStringLiteral("#%1 { background: rgba(20,23,46,0.72); border: 1px solid rgba(255,255,255,0.08); border-radius: %2px; }")
        .arg(objectName)
        .arg(radius);
}

void paintIcon(QPainter& p, const QString& name, const QRectF& r, const QColor& color) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    const qreal s = qMin(r.width(), r.height());
    const QPointF c = r.center();
    QPen pen(color, qMax<qreal>(1.6, s / 11.0), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    auto R = [&](qreal x, qreal y, qreal w, qreal h) { return QRectF(c.x() + x * s, c.y() + y * s, w * s, h * s); };
    auto P = [&](qreal x, qreal y) { return QPointF(c.x() + x * s, c.y() + y * s); };

    if (name == QLatin1String("search")) {
        p.drawEllipse(R(-0.36, -0.36, 0.56, 0.56));
        p.drawLine(P(0.12, 0.12), P(0.36, 0.36));
    } else if (name == QLatin1String("settings")) {
        QPainterPath gear;
        const int teeth = 8;
        for (int i = 0; i < teeth * 2; ++i) {
            const qreal a = i * M_PI / teeth;
            const qreal rad = (i % 2 == 0 ? 0.40 : 0.30) * s;
            const QPointF pt(c.x() + rad * qCos(a), c.y() + rad * qSin(a));
            i == 0 ? gear.moveTo(pt) : gear.lineTo(pt);
        }
        gear.closeSubpath();
        p.drawPath(gear);
        p.drawEllipse(R(-0.12, -0.12, 0.24, 0.24));
    } else if (name == QLatin1String("plus")) {
        p.drawLine(P(0, -0.32), P(0, 0.32));
        p.drawLine(P(-0.32, 0), P(0.32, 0));
    } else if (name == QLatin1String("refresh")) {
        p.drawArc(R(-0.32, -0.32, 0.64, 0.64), 40 * 16, 290 * 16);
        QPainterPath head;
        head.moveTo(P(0.30, -0.36));
        head.lineTo(P(0.30, -0.12));
        head.lineTo(P(0.06, -0.12));
        p.drawPath(head);
    } else if (name == QLatin1String("star") || name == QLatin1String("star-filled")) {
        QPainterPath star;
        for (int i = 0; i < 10; ++i) {
            const qreal a = -M_PI / 2 + i * M_PI / 5;
            const qreal rad = (i % 2 == 0 ? 0.42 : 0.18) * s;
            const QPointF pt(c.x() + rad * qCos(a), c.y() + 0.04 * s + rad * qSin(a));
            i == 0 ? star.moveTo(pt) : star.lineTo(pt);
        }
        star.closeSubpath();
        if (name == QLatin1String("star-filled"))
            p.setBrush(color);
        p.drawPath(star);
    } else if (name == QLatin1String("play")) {
        QPainterPath tri;
        tri.moveTo(P(-0.22, -0.32));
        tri.lineTo(P(0.34, 0));
        tri.lineTo(P(-0.22, 0.32));
        tri.closeSubpath();
        p.setBrush(color);
        p.drawPath(tri);
    } else if (name == QLatin1String("stop")) {
        p.setBrush(color);
        p.drawRoundedRect(QRectF(P(-0.26, -0.26), P(0.26, 0.26)), r.width() * 0.06, r.width() * 0.06);
    } else if (name == QLatin1String("folder")) {
        QPainterPath f;
        f.moveTo(P(-0.40, -0.24));
        f.lineTo(P(-0.12, -0.24));
        f.lineTo(P(-0.04, -0.14));
        f.lineTo(P(0.40, -0.14));
        f.lineTo(P(0.40, 0.30));
        f.lineTo(P(-0.40, 0.30));
        f.closeSubpath();
        p.drawPath(f);
    } else if (name == QLatin1String("fullscreen")) {
        const qreal a = 0.34, b = 0.14;
        for (int sx : {-1, 1})
            for (int sy : {-1, 1}) {
                p.drawLine(P(sx * a, sy * a), P(sx * (a - b), sy * a));
                p.drawLine(P(sx * a, sy * a), P(sx * a, sy * (a - b)));
            }
    } else if (name == QLatin1String("grid")) {
        for (int i = 0; i < 2; ++i)
            for (int j = 0; j < 2; ++j)
                p.drawRoundedRect(R(-0.34 + i * 0.38, -0.34 + j * 0.38, 0.30, 0.30), 0.04 * s, 0.04 * s);
    } else if (name == QLatin1String("clock")) {
        p.drawEllipse(R(-0.36, -0.36, 0.72, 0.72));
        p.drawLine(P(0, 0), P(0, -0.20));
        p.drawLine(P(0, 0), P(0.14, 0.08));
    } else if (name == QLatin1String("panel")) {
        p.drawRoundedRect(R(-0.38, -0.30, 0.76, 0.60), 0.06 * s, 0.06 * s);
        p.drawLine(P(0.12, -0.30), P(0.12, 0.30));
    } else if (name == QLatin1String("download")) {
        p.drawLine(P(0, -0.34), P(0, 0.14));
        p.drawLine(P(-0.18, -0.04), P(0, 0.14));
        p.drawLine(P(0.18, -0.04), P(0, 0.14));
        p.drawLine(P(-0.32, 0.32), P(0.32, 0.32));
    } else if (name == QLatin1String("gamepad")) {
        p.drawRoundedRect(R(-0.42, -0.20, 0.84, 0.42), 0.18 * s, 0.18 * s);
        p.drawLine(P(-0.24, 0), P(-0.10, 0));
        p.drawLine(P(-0.17, -0.07), P(-0.17, 0.07));
        p.setBrush(color);
        p.drawEllipse(P(0.16, 0.0), 0.03 * s, 0.03 * s);
        p.drawEllipse(P(0.26, -0.02), 0.03 * s, 0.03 * s);
    } else if (name == QLatin1String("layers")) { // contenus additionnels : plaques empilées
        for (int i = 0; i < 3; ++i) {
            const qreal y = -0.22 + i * 0.18;
            QPainterPath d;
            d.moveTo(P(-0.38, y));
            d.lineTo(P(0, y - 0.14));
            d.lineTo(P(0.38, y));
            d.lineTo(P(0, y + 0.14));
            d.closeSubpath();
            if (i == 0)
                p.drawPath(d);
            else {
                p.drawLine(P(-0.38, y), P(0, y + 0.14));
                p.drawLine(P(0, y + 0.14), P(0.38, y));
            }
        }
    } else if (name == QLatin1String("tidy")) { // rangement : trois casiers
        p.drawRoundedRect(R(-0.38, -0.34, 0.76, 0.68), 0.05 * s, 0.05 * s);
        p.drawLine(P(-0.38, -0.11), P(0.38, -0.11));
        p.drawLine(P(-0.38, 0.12), P(0.38, 0.12));
        p.drawLine(P(-0.08, -0.22), P(0.08, -0.22));
        p.drawLine(P(-0.08, 0.01), P(0.08, 0.01));
        p.drawLine(P(-0.08, 0.24), P(0.08, 0.24));
    } else if (name == QLatin1String("save")) { // disquette
        QPainterPath d;
        d.moveTo(P(-0.34, -0.34));
        d.lineTo(P(0.20, -0.34));
        d.lineTo(P(0.34, -0.20));
        d.lineTo(P(0.34, 0.34));
        d.lineTo(P(-0.34, 0.34));
        d.closeSubpath();
        p.drawPath(d);
        p.drawRect(R(-0.18, -0.34, 0.30, 0.20));
        p.drawRect(R(-0.20, 0.06, 0.40, 0.28));
    } else if (name == QLatin1String("tv")) {
        p.drawRoundedRect(R(-0.40, -0.28, 0.80, 0.50), 0.06 * s, 0.06 * s);
        p.drawLine(P(-0.16, 0.36), P(0.16, 0.36));
    } else if (name == QLatin1String("home")) { // maison : toit et murs
        QPainterPath house;
        house.moveTo(P(-0.36, -0.02));
        house.lineTo(P(0, -0.36));
        house.lineTo(P(0.36, -0.02));
        p.drawPath(house);
        QPainterPath walls;
        walls.moveTo(P(-0.26, -0.08));
        walls.lineTo(P(-0.26, 0.34));
        walls.lineTo(P(0.26, 0.34));
        walls.lineTo(P(0.26, -0.08));
        p.drawPath(walls);
        p.drawLine(P(0, 0.34), P(0, 0.12));
    } else if (name == QLatin1String("globe")) { // langue
        p.drawEllipse(R(-0.36, -0.36, 0.72, 0.72));
        p.drawEllipse(R(-0.15, -0.36, 0.30, 0.72));
        p.drawLine(P(-0.36, 0), P(0.36, 0));
    } else if (name == QLatin1String("arrow-left")) {
        p.drawLine(P(0.30, 0), P(-0.30, 0));
        p.drawLine(P(-0.30, 0), P(-0.10, -0.20));
        p.drawLine(P(-0.30, 0), P(-0.10, 0.20));
    }
    p.restore();
}

// Étoile à quatre branches aux flancs incurvés, centrée en c, de rayon r (pointes) et de taille de cœur k (0..1).
QPainterPath starPath(const QPointF& c, qreal r, qreal k) {
    QPainterPath path;
    const qreal w = r * k; // rayon du « cœur » : plus il est grand, plus l'étoile est dodue
    path.moveTo(c.x(), c.y() - r);
    path.quadTo(c.x() + w * 0.32, c.y() - w * 0.32, c.x() + r, c.y());
    path.quadTo(c.x() + w * 0.32, c.y() + w * 0.32, c.x(), c.y() + r);
    path.quadTo(c.x() - w * 0.32, c.y() + w * 0.32, c.x() - r, c.y());
    path.quadTo(c.x() - w * 0.32, c.y() - w * 0.32, c.x(), c.y() - r);
    path.closeSubpath();
    return path;
}

void paintLogo(QPainter& p, const QRectF& r) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    // Une étoile d'or sur un morceau de ciel de nuit, et une orbite où brillent les couleurs des consoles.
    const qreal s = qMin(r.width(), r.height());
    const QRectF tile(r.center().x() - s / 2, r.center().y() - s / 2, s, s);
    const bool tiny = s < 28;
    QLinearGradient bg(tile.topLeft(), tile.bottomRight());
    bg.setColorAt(0, QColor(0x2A, 0x23, 0x5E));
    bg.setColorAt(0.55, QColor(0x14, 0x16, 0x34));
    bg.setColorAt(1, QColor(0x0A, 0x0B, 0x1A));
    p.setPen(Qt::NoPen);
    p.setBrush(bg);
    p.drawRoundedRect(tile, s * 0.24, s * 0.24);
    const QPointF c = tile.center();
    // Halo doré derrière l'étoile.
    QRadialGradient halo(c, s * 0.46);
    halo.setColorAt(0, QColor(0xFF, 0xC8, 0x5A, 120));
    halo.setColorAt(0.45, QColor(0xFF, 0xA8, 0x40, 36));
    halo.setColorAt(1, QColor(0xFF, 0xA8, 0x40, 0));
    p.setBrush(halo);
    p.drawRoundedRect(tile, s * 0.24, s * 0.24);

    // Orbite inclinée autour de l'étoile, comme un anneau : la moitié arrière passe derrière l'étoile,
    // la moitié avant devant. Chaque console y brille à sa couleur.
    const auto& systems = Registry::instance().systems();
    const int n = qMax(1, int(systems.size()));
    const QRectF orbit(-s * 0.42, -s * 0.14, s * 0.84, s * 0.28);
    auto drawOrbit = [&](bool front) {
        p.save();
        p.translate(c);
        p.rotate(-20);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(255, 255, 255, front ? 70 : 40), qMax(1.0, s * 0.012), Qt::SolidLine, Qt::RoundCap));
        // drawArc compte en 1/16 de degré, dans le sens trigonométrique : 0..180 = moitié haute (arrière).
        p.drawArc(orbit, front ? 180 * 16 : 0, 180 * 16);
        for (int i = 0; i < n; ++i) {
            const qreal a = (2.0 * M_PI * i / n) + 0.35;
            const qreal sy = std::sin(a);
            if ((sy > 0) != front) // y > 0 : moitié basse, devant l'étoile
                continue;
            const QPointF d(orbit.width() / 2 * std::cos(a), orbit.height() / 2 * sy);
            const QColor col = systems.isEmpty() ? Color::gold : systems[i].color;
            p.setPen(Qt::NoPen);
            QColor glow = col;
            glow.setAlpha(front ? 80 : 50);
            p.setBrush(glow);
            p.drawEllipse(d, s * 0.036, s * 0.036);
            p.setBrush(front ? col.lighter(120) : col);
            p.drawEllipse(d, s * 0.019, s * 0.019);
        }
        p.restore();
    };
    if (!tiny)
        drawOrbit(false);

    // L'étoile : or clair en haut, ambre en bas, avec un reflet doux.
    const qreal rad = s * (tiny ? 0.40 : 0.35);
    const QPainterPath star = starPath(c, rad, 0.62);
    QLinearGradient gold(QPointF(c.x(), c.y() - rad), QPointF(c.x(), c.y() + rad));
    gold.setColorAt(0, QColor(0xFF, 0xF2, 0xC6));
    gold.setColorAt(0.45, QColor(0xFF, 0xCF, 0x6A));
    gold.setColorAt(1, QColor(0xF0, 0x8A, 0x2A));
    p.setPen(Qt::NoPen);
    p.setBrush(gold);
    p.drawPath(star);
    if (!tiny) {
        p.save();
        p.setClipPath(star);
        QRadialGradient gloss(QPointF(c.x() - rad * 0.18, c.y() - rad * 0.22), rad * 0.55);
        gloss.setColorAt(0, QColor(255, 255, 255, 150));
        gloss.setColorAt(1, QColor(255, 255, 255, 0));
        p.setBrush(gloss);
        p.drawRect(tile);
        p.restore();
        drawOrbit(true);
        // Petite étoile compagne, en haut à droite.
        p.setBrush(QColor(0xFF, 0xF4, 0xD6, 230));
        p.drawPath(starPath(QPointF(tile.left() + s * 0.79, tile.top() + s * 0.21), s * 0.06, 0.55));
        p.setBrush(QColor(0xFF, 0xF4, 0xD6, 140));
        p.drawPath(starPath(QPointF(tile.left() + s * 0.22, tile.top() + s * 0.80), s * 0.035, 0.55));
    }
    p.restore();
}

QPixmap logoPixmap(int size, qreal dpr) {
    QPixmap pm(int(size * dpr), int(size * dpr));
    pm.fill(Qt::transparent);
    pm.setDevicePixelRatio(dpr);
    QPainter p(&pm);
    paintLogo(p, QRectF(0, 0, size, size));
    p.end();
    return pm;
}

QIcon icon(const QString& name, const QColor& color, int size) {
    QIcon ic;
    for (int scale : {1, 2}) {
        QPixmap pm(size * scale, size * scale);
        pm.fill(Qt::transparent);
        pm.setDevicePixelRatio(scale);
        QPainter p(&pm);
        paintIcon(p, name, QRectF(0, 0, size, size), color);
        p.end();
        ic.addPixmap(pm);
    }
    return ic;
}

} // namespace Theme
