#include "Sidebar.h"

#include "../core/Library.h"
#include "../core/Registry.h"
#include "../core/Settings.h"
#include "Theme.h"

#include <QPainter>
#include <QPixmapCache>
#include <QScrollBar>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QWheelEvent>

namespace {

enum Roles { IdRole = Qt::UserRole + 1, CountRole, IconRole };
constexpr int kChipH = 34;

class ChipDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    static QFont labelFont() { return Theme::font(14, QFont::DemiBold); }
    static QFont countFont() { return Theme::font(12, QFont::DemiBold); }

    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex& idx) const override {
        const int count = idx.data(CountRole).toInt();
        int w = 14 + 14 + QFontMetrics(labelFont()).horizontalAdvance(idx.data(Qt::DisplayRole).toString()) + 14;
        if (count > 0)
            w += 8 + QFontMetrics(countFont()).horizontalAdvance(QString::number(count));
        return {w + 6, kChipH + 8};
    }

    void paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& idx) const override {
        const QString id = idx.data(IdRole).toString();
        const bool sel = opt.state & QStyle::State_Selected;
        const bool hov = opt.state & QStyle::State_MouseOver;
        const int count = idx.data(CountRole).toInt();
        const QString label = idx.data(Qt::DisplayRole).toString();
        const QString icon = idx.data(IconRole).toString();
        const QRectF chip = QRectF(opt.rect).adjusted(3, 4, -3, -4);
        const qreal dpr = p->device() ? p->device()->devicePixelRatioF() : 1.0;
        // Pastille dessinée une fois par état, puis recopiée : la barre se redessine souvent (fond animé).
        const QString key = QStringList{QStringLiteral("chip"), id, label, icon, QString::number(count), QString::number(int(sel) | int(hov) << 1),
                                        QString::number(chip.width()), QString::number(chip.height()), QString::number(dpr)}
                                .join(QLatin1Char('|'));
        QPixmap pm;
        if (!QPixmapCache::find(key, &pm)) {
            pm = QPixmap((chip.size() * dpr).toSize() + QSize(2, 2));
            pm.setDevicePixelRatio(dpr);
            pm.fill(Qt::transparent);
            QPainter cp(&pm);
            paintChip(&cp, QRectF(QPointF(), chip.size()), id, label, icon, count, sel, hov);
            cp.end();
            QPixmapCache::insert(key, pm);
        }
        p->save();
        // Fondu sur les bords quand des pastilles dépassent : on devine qu'il y en a d'autres.
        if (opt.widget) {
            const qreal vw = opt.widget->width();
            qreal a = 1.0;
            if (chip.right() > vw - 2)
                a = qBound(0.12, (vw - chip.left()) / chip.width() * 0.8, 1.0);
            if (chip.left() < 0)
                a = qMin(a, qBound(0.12, chip.right() / chip.width() * 0.8, 1.0));
            p->setOpacity(a);
        }
        p->drawPixmap(QPointF(qRound(chip.left() * dpr) / dpr, qRound(chip.top() * dpr) / dpr), pm);
        p->restore();
    }

    static void paintChip(QPainter* p, const QRectF& chip, const QString& id, const QString& label, const QString& icon, int count, bool sel,
                          bool hov) {
        p->setRenderHint(QPainter::Antialiasing);
        const QColor c = Theme::categoryColor(id);
        const bool empty = !id.startsWith(QLatin1String("__")) && count == 0;
        const qreal rad = chip.height() / 2;
        if (sel) {
            QColor bg = c;
            bg.setAlpha(52);
            p->setBrush(bg);
            QColor border = c;
            border.setAlpha(210);
            p->setPen(QPen(border, 1.4));
        } else {
            p->setBrush(QColor(255, 255, 255, hov ? 22 : 9));
            p->setPen(QPen(QColor(255, 255, 255, hov ? 46 : 20), 1));
        }
        p->drawRoundedRect(chip.adjusted(0.5, 0.5, -0.5, -0.5), rad, rad);

        // Point de couleur (console) ou icône (catégorie).
        const QPointF dot(chip.left() + 15, chip.center().y());
        if (!icon.isEmpty()) {
            Theme::paintIcon(*p, icon, QRectF(dot.x() - 8, dot.y() - 8, 16, 16), sel ? c : Theme::Color::muted);
        } else {
            QColor d = c;
            if (empty)
                d.setAlpha(110);
            if (sel) { // halo autour du point : l'étoile allumée
                QColor glow = c;
                glow.setAlpha(90);
                p->setPen(Qt::NoPen);
                p->setBrush(glow);
                p->drawEllipse(dot, 6.5, 6.5);
            }
            p->setPen(Qt::NoPen);
            p->setBrush(d);
            p->drawEllipse(dot, 3.6, 3.6);
        }
        qreal x = chip.left() + 28;
        p->setFont(labelFont());
        p->setPen(empty ? Theme::Color::faint : sel ? Theme::Color::text : Theme::Color::muted.lighter(112));
        const qreal lw = QFontMetricsF(labelFont()).horizontalAdvance(label);
        p->drawText(QRectF(x, chip.top(), lw + 2, chip.height()), Qt::AlignLeft | Qt::AlignVCenter, label);
        x += lw + 8;
        if (count > 0) {
            p->setFont(countFont());
            p->setPen(sel ? c.lighter(115) : Theme::Color::faint);
            p->drawText(QRectF(x, chip.top(), chip.right() - x, chip.height()), Qt::AlignLeft | Qt::AlignVCenter, QString::number(count));
        }
    }
};

} // namespace

Sidebar::Sidebar(Library* lib, QWidget* parent) : QListWidget(parent), m_lib(lib) {
    setItemDelegate(new ChipDelegate(this));
    setFrameShape(QFrame::NoFrame);
    setMouseTracking(true);
    // Toutes les catégories et toutes les consoles restent visibles : les pastilles passent à la ligne.
    setFlow(QListView::LeftToRight);
    setWrapping(true);
    setResizeMode(QListView::Adjust);
    setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setFocusPolicy(Qt::NoFocus);
    setFixedHeight(kChipH + 10);
    setMinimumWidth(200);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setStyleSheet(QStringLiteral("QListWidget { background: transparent; border: none; } QListWidget::item { border: none; padding: 0; }"));
    rebuild();
    connect(this, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* cur) {
        if (!cur)
            return;
        setRowHidden(row(cur), cur->data(IdRole).toString() == QLatin1String("__home"));
        scrollToItem(cur);
        emit categoryChanged(cur->data(IdRole).toString());
    });
}

QSize Sidebar::sizeHint() const { return {600, height()}; }

void Sidebar::wheelEvent(QWheelEvent* e) { e->ignore(); } // la molette fait défiler la page, pas les pastilles

void Sidebar::resizeEvent(QResizeEvent* e) {
    QListWidget::resizeEvent(e);
    QTimer::singleShot(0, this, &Sidebar::fitHeight);
}

// Hauteur ajustée au nombre de lignes de pastilles.
void Sidebar::fitHeight() {
    doItemsLayout();
    int bottom = 0;
    for (int i = 0; i < count(); ++i)
        if (!isRowHidden(i))
            bottom = qMax(bottom, visualRect(model()->index(i, 0)).bottom() + verticalOffset());
    const int h = qMax(kChipH + 10, bottom + 4);
    if (h != height())
        setFixedHeight(h);
}

void Sidebar::rebuild() {
    const QString keep = currentCategory();
    blockSignals(true);
    clear();
    auto add = [this](const QString& id, const QString& label, const QString& icon, const QString& tip = QString()) {
        auto* it = new QListWidgetItem(label, this);
        it->setData(IdRole, id);
        it->setData(IconRole, icon);
        it->setToolTip(tip);
    };
    add(QStringLiteral("__home"), tr("Accueil"), QStringLiteral("home"));
    add(QStringLiteral("__all"), tr("Tous"), QStringLiteral("grid"), tr("Tous les jeux"));
    add(QStringLiteral("__fav"), tr("Favoris"), QStringLiteral("star"));
    add(QStringLiteral("__recent"), tr("Récents"), QStringLiteral("clock"), tr("Joués récemment"));
    add(QStringLiteral("__addons"), tr("DLC et MàJ"), QStringLiteral("layers"), tr("DLC et mises à jour"));
    for (const auto& s : Registry::instance().systems())
        add(s.id, s.shortName.isEmpty() ? s.name : s.shortName, QString(), s.name);
    setRowHidden(0, true);
    blockSignals(false);
    refreshCounts();
    selectCategory(keep.isEmpty() ? QStringLiteral("__home") : keep); // on démarre toujours sur l'accueil
}

void Sidebar::refreshCounts() {
    const bool addons = !Settings::instance().hideAddons();
    const QString cur = currentCategory();
    for (int i = 0; i < count(); ++i) {
        QListWidgetItem* it = item(i);
        const QString id = it->data(IdRole).toString();
        const int n = id == QLatin1String("__home") ? 0 : id == QLatin1String("__addons") ? m_lib->addonCount() : m_lib->countForSystem(id, addons);
        it->setData(CountRole, n);
        setRowHidden(i, id == QLatin1String("__home")); // toutes les consoles, même sans jeu (éteintes)
    }
    Q_UNUSED(cur);
    fitHeight();
    viewport()->update();
}

QString Sidebar::currentCategory() const {
    const QListWidgetItem* it = currentItem();
    return it ? it->data(IdRole).toString() : QString();
}

void Sidebar::selectCategory(const QString& id) {
    for (int i = 0; i < count(); ++i) {
        if (item(i)->data(IdRole).toString() == id) {
            if (id != QLatin1String("__home"))
                setRowHidden(i, false);
            setCurrentRow(i);
            return;
        }
    }
    setCurrentRow(1);
}

void Sidebar::step(int delta) {
    int r = currentRow();
    for (int n = 0; n < count(); ++n) {
        r = (r + delta + count()) % count();
        QListWidgetItem* it = item(r);
        const QString id = it->data(IdRole).toString();
        // On saute l'accueil et les consoles sans jeu pour une navigation rapide à la manette.
        if (id == QLatin1String("__home") || (!id.startsWith(QLatin1String("__")) && it->data(CountRole).toInt() == 0))
            continue;
        setCurrentRow(r);
        return;
    }
}
