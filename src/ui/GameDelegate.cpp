#include "GameDelegate.h"

#include "../core/Library.h"
#include "../core/Registry.h"
#include "Theme.h"

#include <QAbstractItemView>
#include <QDateTime>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QImageReader>
#include <QPainter>
#include <QLinearGradient>
#include <QPainterPath>
#include <QRadialGradient>
#include <QPixmapCache>
#include <QtMath>
#include <QPointer>
#include <QTextLayout>
#include <QTimer>
#include <QMouseEvent>
#include <QVariantAnimation>
#include <QtConcurrent/QtConcurrentRun>

// ===========================================================================
// ImageCache
// ===========================================================================
ImageCache& ImageCache::instance() {
    static ImageCache c;
    return c;
}

ImageCache::ImageCache() {
    QPixmapCache::setCacheLimit(256 * 1024);
    // Plusieurs jaquettes arrivent souvent ensemble : un seul rafraîchissement pour toutes.
    m_notify = new QTimer(this);
    m_notify->setSingleShot(true);
    m_notify->setInterval(16);
    connect(m_notify, &QTimer::timeout, this, &ImageCache::loaded);
}

QString ImageCache::key(const QString& file, const QSize& box, qreal dpr) const {
    return QStringLiteral("%1|%2x%3|%4|%5").arg(file).arg(box.width()).arg(box.height()).arg(dpr).arg(m_stamp.value(file));
}

void ImageCache::invalidate(const QString& file) {
    m_stamp[file] = QDateTime::currentMSecsSinceEpoch();
    m_failed.remove(file);
}

QPixmap ImageCache::get(const QString& file, const QSize& box, qreal dpr, bool pixelArt) { return fetch(file, box, dpr, pixelArt ? 1 : 0); }
QPixmap ImageCache::getAuto(const QString& file, const QSize& box, qreal dpr) { return fetch(file, box, dpr, 2); }

// mode : 0 = lissé, 1 = pixel art, 2 = selon la taille de l'image.
QPixmap ImageCache::fetch(const QString& file, const QSize& box, qreal dpr, int mode) {
    if (file.isEmpty() || m_failed.contains(file))
        return {};
    const QString k = key(file, box, dpr) + QLatin1Char('|') + QString::number(mode);
    QPixmap pm;
    if (QPixmapCache::find(k, &pm))
        return pm;
    if (m_pending.contains(k))
        return {};
    m_pending.insert(k);
    const QSize target = box * dpr;
    auto future = QtConcurrent::run([file, target, mode]() -> QImage {
        QImageReader r(file);
        r.setAutoTransform(true);
        const QSize full = r.size();
        const bool pixel = mode == 1 || (mode == 2 && full.isValid() && full.width() <= 48);
        // Grande image : décodage directement à la bonne taille (JPEG surtout), bien plus rapide.
        if (!pixel && full.isValid() && (full.width() > target.width() * 2 || full.height() > target.height() * 2))
            r.setScaledSize(full.scaled(target * 2, Qt::KeepAspectRatio));
        QImage img = r.read();
        if (img.isNull())
            return img;
        if (pixel) {
            // Agrandissement entier sans lissage (icônes DS 32×32).
            const int factor = qMax(1, qMin(target.width() / img.width(), target.height() / img.height()));
            return img.scaled(img.size() * factor, Qt::KeepAspectRatio, Qt::FastTransformation);
        }
        return img.scaled(target, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    });
    auto* watcher = new QFutureWatcher<QImage>(this);
    connect(watcher, &QFutureWatcher<QImage>::finished, this, [this, watcher, k, file, dpr] {
        const QImage img = watcher->result();
        watcher->deleteLater();
        m_pending.remove(k);
        if (img.isNull()) {
            m_failed.insert(file);
            return;
        }
        QPixmap pm = QPixmap::fromImage(img);
        pm.setDevicePixelRatio(dpr);
        QPixmapCache::insert(k, pm);
        if (!m_notify->isActive())
            m_notify->start();
    });
    watcher->setFuture(future);
    return {};
}

// ===========================================================================
// GameDelegate
// ===========================================================================
namespace {

QStringList wrapLinesUncached(const QString& text, const QFont& font, qreal width, int maxLines) {
    QStringList out;
    QTextLayout layout(text, font);
    layout.beginLayout();
    while (true) {
        QTextLine line = layout.createLine();
        if (!line.isValid())
            break;
        line.setLineWidth(width);
        if (out.size() == maxLines - 1) {
            const QString rest = text.mid(line.textStart());
            out << QFontMetrics(font).elidedText(rest.simplified(), Qt::ElideRight, int(width));
            break;
        }
        out << text.mid(line.textStart(), line.textLength()).trimmed();
    }
    layout.endLayout();
    return out;
}

// Le découpage des titres coûte cher (QTextLayout) et se refait à chaque image : on le garde en mémoire.
QStringList wrapLines(const QString& text, const QFont& font, qreal width, int maxLines) {
    static QHash<QString, QStringList> cache;
    const QString key = QStringLiteral("%1|%2|%3|%4|%5").arg(text).arg(font.pixelSize()).arg(font.weight()).arg(int(width)).arg(maxLines);
    auto it = cache.constFind(key);
    if (it != cache.constEnd())
        return it.value();
    if (cache.size() > 4000)
        cache.clear();
    return cache.insert(key, wrapLinesUncached(text, font, width, maxLines)).value();
}

QString formatPlaytime(qint64 secs) {
    if (secs < 60)
        return {};
    if (secs < 3600)
        return QObject::tr("%1 min").arg(secs / 60);
    return QObject::tr("%1 h %2").arg(secs / 3600).arg((secs % 3600) / 60, 2, 10, QLatin1Char('0'));
}

} // namespace

GameDelegate::GameDelegate(QObject* parent) : QStyledItemDelegate(parent) {
    m_hoverAnim = new QVariantAnimation(this);
    m_hoverAnim->setStartValue(0.0);
    m_hoverAnim->setEndValue(1.0);
    m_hoverAnim->setDuration(160);
    m_hoverAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_hoverAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        m_hoverT = v.toReal();
        m_leaveT = m_leaveFrom * (1.0 - m_hoverT);
        if (!m_view)
            return;
        for (const QPersistentModelIndex& i : {m_hover, m_leave})
            if (i.isValid())
                m_view->viewport()->update(m_view->visualRect(i));
    });
}

void GameDelegate::attach(QAbstractItemView* view) {
    m_view = view;
    view->viewport()->installEventFilter(this);
}

bool GameDelegate::eventFilter(QObject* obj, QEvent* e) {
    if (m_view && obj == m_view->viewport()) {
        if (e->type() == QEvent::MouseMove)
            hoverIndex(m_view->indexAt(static_cast<QMouseEvent*>(e)->position().toPoint()));
        else if (e->type() == QEvent::Leave)
            hoverIndex(QModelIndex());
    }
    return QStyledItemDelegate::eventFilter(obj, e);
}

void GameDelegate::hoverIndex(const QModelIndex& idx) {
    if (QPersistentModelIndex(idx) == m_hover)
        return;
    if (m_leave.isValid() && m_view)
        m_view->viewport()->update(m_view->visualRect(m_leave));
    m_leave = m_hover;
    m_leaveFrom = m_hoverT;
    m_leaveT = m_hoverT;
    m_hover = idx;
    m_hoverT = 0;
    m_hoverAnim->stop();
    m_hoverAnim->start();
}

qreal GameDelegate::liftOf(const QModelIndex& idx) const {
    if (m_hover.isValid() && idx == m_hover)
        return m_hoverT;
    if (m_leave.isValid() && idx == m_leave)
        return m_leaveT;
    return 0;
}

QSize GameDelegate::cardSize() const {
    const int coverH = int(m_cardWidth * 4.0 / 3.0);
    return {m_cardWidth + kSpacing, coverH + kSpacing};
}

QSize GameDelegate::sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const { return cardSize(); }

void GameDelegate::paintLabel(QPainter* p, const QRectF& r, const QString& systemId, const QString& title,
                              const QPixmap& icon, bool large) {
    // Étiquette générée : un coin de ciel à la couleur de la console, quelques étoiles propres au jeu,
    // et son icône ou son initiale.
    const QColor base = Theme::categoryColor(systemId);
    QLinearGradient g(r.topLeft(), r.bottomLeft());
    g.setColorAt(0, base.darker(165));
    g.setColorAt(0.6, base.darker(380));
    g.setColorAt(1, Theme::Color::bg);
    p->fillRect(r, g);
    QRadialGradient glow(QPointF(r.right(), r.top()), r.width() * 0.95);
    QColor gc = base;
    gc.setAlpha(110);
    glow.setColorAt(0, gc);
    gc.setAlpha(0);
    glow.setColorAt(1, gc);
    p->fillRect(r, glow);
    // Étoiles : toujours les mêmes pour un même jeu.
    quint32 seed = qHash(title) ^ 0x9e3779b9u;
    auto next = [&seed]() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0; };
    p->setPen(Qt::NoPen);
    const int n = int(r.width() * r.height() / 1100);
    for (int i = 0; i < n; ++i) {
        const QPointF c(r.left() + next() * r.width(), r.top() + next() * r.height() * 0.8);
        const qreal rr = 0.5 + next() * 1.1;
        p->setBrush(QColor(255, 255, 255, int(40 + next() * 130)));
        p->drawEllipse(c, rr, rr);
    }

    const SystemInfo* sys = Registry::instance().system(systemId);
    const qreal pad = large ? 22 : 12;
    p->setPen(QColor(255, 255, 255, 170));
    p->setFont(Theme::font(large ? 17 : 13, QFont::Bold, true));
    p->drawText(QRectF(r.left() + pad, r.top() + pad * 0.8, r.width() - 2 * pad, 20), Qt::AlignLeft | Qt::AlignTop,
                sys ? (large ? sys->name : sys->shortName) : systemId);

    if (!icon.isNull()) {
        // Icône sur une tuile arrondie, légèrement ombrée.
        const QSizeF isz = icon.deviceIndependentSize();
        const QRectF tile(r.center().x() - isz.width() / 2, r.top() + r.height() * 0.48 - isz.height() / 2, isz.width(), isz.height());
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(0, 0, 0, 70));
        p->drawRoundedRect(tile.adjusted(-2, 4, 2, 8), 14, 14);
        QPainterPath clip;
        clip.addRoundedRect(tile, isz.width() * 0.12, isz.width() * 0.12);
        p->save();
        p->setClipPath(clip, Qt::IntersectClip);
        p->drawPixmap(tile.topLeft(), icon);
        p->restore();
    } else {
        // Initiale du titre, en dégradé de la couleur de la console vers la nuit.
        QString mono;
        for (const QChar c : title)
            if (c.isLetterOrNumber()) {
                mono = c.toUpper();
                break;
            }
        const QRectF mr(r.left(), r.top() + r.height() * 0.12, r.width(), r.height() * 0.52);
        QLinearGradient ink(mr.topLeft(), mr.bottomLeft());
        QColor top = base.lighter(160);
        top.setAlpha(150);
        QColor bottom = base;
        bottom.setAlpha(20);
        ink.setColorAt(0, top);
        ink.setColorAt(1, bottom);
        p->setPen(QPen(QBrush(ink), 1));
        p->setFont(Theme::font(int(r.height() * 0.5), QFont::ExtraBold, true));
        p->drawText(mr, Qt::AlignCenter, mono);
    }
    if (large) { // grande étiquette (panneau de détails) : le titre y figure aussi
        const QFont tf = Theme::font(28, QFont::Bold, true);
        const QStringList lines = wrapLines(title, tf, r.width() - 2 * pad, 3);
        const qreal lh = QFontMetricsF(tf).height() * 0.98;
        qreal y = r.bottom() - pad - lh * lines.size();
        p->setFont(tf);
        p->setPen(Qt::white);
        for (const auto& l : lines) {
            p->drawText(QRectF(r.left() + pad, y, r.width() - 2 * pad, lh), Qt::AlignLeft | Qt::AlignVCenter, l);
            y += lh;
        }
    }
}

namespace {
constexpr qreal kCardPad = 12; // marge transparente autour de la carte en cache : place pour l'ombre
// Petite pastille sur la jaquette.
qreal drawChip(QPainter* p, qreal x, qreal top, const QString& text, const QColor& accent) {
    const QFont f = Theme::font(12, QFont::DemiBold);
    const qreal w = QFontMetricsF(f).horizontalAdvance(text) + 24;
    const QRectF chip(x, top, w, 22);
    p->setPen(Qt::NoPen);
    p->setBrush(QColor(10, 8, 24, 210));
    p->drawRoundedRect(chip, 11, 11);
    p->setBrush(accent);
    p->drawEllipse(QPointF(chip.left() + 10, chip.center().y()), 3, 3);
    p->setFont(f);
    p->setPen(Theme::Color::text);
    p->drawText(chip.adjusted(17, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, text);
    return w;
}
} // namespace

QPixmap GameDelegate::coverArt(const QString& coverFile, const QString& iconFile, const QString& systemId, const QString& title,
                               const QSizeF& size, qreal dpr, qreal radius, bool* pending) {
    const QSize px(qCeil(size.width() * dpr), qCeil(size.height() * dpr));
    if (pending)
        *pending = false;
    if (px.isEmpty())
        return {};
    QPixmap pm;
    if (!coverFile.isEmpty())
        pm = ImageCache::instance().get(coverFile, size.toSize(), dpr, false);
    QPixmap icon;
    if (pm.isNull() && !iconFile.isEmpty()) {
        const int box = int(size.width() * 0.56);
        icon = ImageCache::instance().getAuto(iconFile, QSize(box, box), dpr);
    }
    if (pending) // une image attendue n'est pas encore chargée (ni introuvable) : l'appelant redessinera
        *pending = (!coverFile.isEmpty() && pm.isNull() && !ImageCache::instance().failed(coverFile)) ||
                   (pm.isNull() && !iconFile.isEmpty() && icon.isNull() && !ImageCache::instance().failed(iconFile));
    // cacheKey() change dès que l'image source change (nouvelle jaquette) : la clé suit toute seule.
    const QString key = QStringList{QStringLiteral("art"), QString::number(pm.cacheKey()), QString::number(icon.cacheKey()),
                                    pm.isNull() ? systemId : QString(), pm.isNull() ? title : QString(), QString::number(px.width()),
                                    QString::number(px.height()), QString::number(dpr), QString::number(radius)}
                            .join(QLatin1Char('|'));
    QPixmap out;
    if (QPixmapCache::find(key, &out))
        return out;
    out = QPixmap(px);
    out.setDevicePixelRatio(dpr);
    out.fill(Qt::transparent);
    {
        QPainter p(&out);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const QRectF local(QPointF(), size);
        QPainterPath clip;
        clip.addRoundedRect(local, radius, radius);
        p.setClipPath(clip);
        if (!pm.isNull()) {
            const QSizeF s = pm.deviceIndependentSize();
            const qreal k = qMax(local.width() / s.width(), local.height() / s.height());
            const QSizeF d = s * k; // remplit la carte
            p.fillRect(local, Theme::categoryColor(systemId).darker(400));
            p.drawPixmap(QRectF(local.center().x() - d.width() / 2, local.center().y() - d.height() / 2, d.width(), d.height()), pm,
                         QRectF(QPointF(), QSizeF(pm.size())));
        } else {
            paintLabel(&p, local, systemId, title, icon, false);
        }
    }
    QPixmapCache::insert(key, out);
    return out;
}

void GameDelegate::paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& idx) const {
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    p->setRenderHint(QPainter::SmoothPixmapTransform);

    const QString sysId = idx.data(LibraryModel::SystemRole).toString();
    const QColor sysColor = Theme::categoryColor(sysId);
    const bool selected = opt.state & QStyle::State_Selected;
    const bool hover = opt.state & QStyle::State_MouseOver;

    // La cellule peut être plus large que la carte (grille justifiée) : on centre la carte.
    const QRectF r = opt.rect;
    const qreal coverH = m_cardWidth * 4.0 / 3.0;
    const qreal lift = liftOf(idx);
    const qreal dpr = p->device() ? p->device()->devicePixelRatioF() : 1.0;
    // Carte calée sur les pixels de l'écran : elle se copie telle quelle, sans être rééchantillonnée.
    const QPointF topLeft(qRound((r.center().x() - m_cardWidth / 2.0) * dpr) / dpr, qRound((r.top() + kSpacing / 2.0 - 4 * lift) * dpr) / dpr);
    const QRectF cover(topLeft, QSizeF(m_cardWidth, coverH));
    const qreal rad = 14;

    // Lueur de la console sous la carte choisie ou survolée (l'ombre portée est dans l'image de la carte).
    p->setPen(Qt::NoPen);
    if (selected || lift > 0.01) {
        QColor glow = sysColor;
        for (int i = 2; i >= 1; --i) { // reste dans la cellule : rien à effacer chez les voisines
            glow.setAlpha(int((selected ? 34 : 18 * lift) + 10 * (2 - i) * (selected ? 1.0 : lift)));
            p->setBrush(glow);
            p->drawRoundedRect(cover.adjusted(-i * 4, -i * 4, i * 4, i * 4), rad + i * 4, rad + i * 4);
        }
    }

    // Carte complète (ombre, jaquette, titre, liseré) : une seule copie d'image pour les cartes au repos.
    p->drawPixmap(cover.topLeft() - QPointF(kCardPad, kCardPad), cardPixmap(idx, cover.size(), dpr));

    // Contour : anneau d'aurore autour de la carte choisie, liseré plus clair au survol.
    p->setBrush(Qt::NoBrush);
    if (selected) {
        QLinearGradient ring(cover.topLeft(), cover.bottomRight());
        ring.setColorAt(0, Theme::Color::aurora1);
        ring.setColorAt(1, Theme::Color::aurora2);
        p->setPen(QPen(QBrush(ring), 3));
        p->drawRoundedRect(cover.adjusted(-4.5, -4.5, 4.5, 4.5), rad + 4, rad + 4);
    } else if (hover || lift > 0.01) {
        p->setPen(QPen(QColor(255, 255, 255, int(70 * qMax<qreal>(lift, hover ? 0.6 : 0))), 1));
        p->drawRoundedRect(cover.adjusted(0.5, 0.5, -0.5, -0.5), rad, rad);
    }
    p->restore();
}

// Contenu de la carte (jaquette, titre, pastilles, favori), dessiné une fois puis gardé en cache :
// au survol, à la sélection et au défilement, seule l'image prête est recopiée.
QPixmap GameDelegate::cardPixmap(const QModelIndex& idx, const QSizeF& size, qreal dpr) const {
    const QString sysId = idx.data(LibraryModel::SystemRole).toString();
    const QColor sysColor = Theme::categoryColor(sysId);
    const QString title = idx.data(LibraryModel::TitleRole).toString();
    const QString image = idx.data(LibraryModel::ImageRole).toString();
    const QString path = idx.data(LibraryModel::PathRole).toString();
    const bool missing = idx.data(LibraryModel::MissingRole).toBool();
    const bool addon = idx.data(LibraryModel::AddonRole).toBool();
    const bool update = idx.data(LibraryModel::AddonKindRole).toString() == QLatin1String("update");
    const bool favorite = idx.data(LibraryModel::FavoriteRole).toBool();
    const bool running = !m_running.isEmpty() && path == m_running;
    const QString shownTitle = addon ? idx.data(LibraryModel::AddonLabelRole).toString() : title;
    const QStringList chips = (!missing && !addon && m_cardWidth >= 140) ? idx.data(LibraryModel::ChipsRole).toStringList() : QStringList();
    QString sub;
    QColor subColor = Theme::Color::muted;
    if (addon) {
        sub = idx.data(LibraryModel::SubtitleRole).toString();
    } else if (m_showSystem) {
        const SystemInfo* s = Registry::instance().system(sysId);
        sub = s ? s->shortName : sysId;
        subColor = sysColor.lighter(115);
    } else {
        sub = formatPlaytime(idx.data(LibraryModel::PlaySecondsRole).toLongLong());
    }

    const bool isCover = !image.isEmpty() && !image.contains(QLatin1String("/icons/"));
    const QString labelTitle = addon ? idx.data(LibraryModel::BaseTitleRole).toString() + title : title;
    const QPixmap art = coverArt(isCover ? image : QString(), isCover ? QString() : image, sysId, labelTitle, size, dpr, 14);

    const int flags = int(missing) | int(addon) << 1 | int(update) << 2 | int(favorite) << 3 | int(running) << 4 | int(m_showSystem) << 5;
    const QString key = QStringList{QStringLiteral("card"), QString::number(art.cacheKey()), shownTitle, sub, chips.join(QLatin1Char(';')),
                                    QString::number(flags), QString::number(m_cardWidth), QString::number(dpr), QString::number(subColor.rgba())}
                            .join(QLatin1Char('|'));
    QPixmap out;
    if (QPixmapCache::find(key, &out))
        return out;

    out = QPixmap(art.size() + QSize(qCeil(2 * kCardPad * dpr), qCeil(2 * kCardPad * dpr)));
    out.setDevicePixelRatio(dpr);
    out.fill(Qt::transparent);
    QPainter pp(&out);
    QPainter* p = &pp;
    p->setRenderHint(QPainter::Antialiasing);
    p->setRenderHint(QPainter::SmoothPixmapTransform);
    p->translate(kCardPad, kCardPad);
    const QRectF cover(QPointF(), size);
    // Ombre portée douce.
    p->setPen(Qt::NoPen);
    p->setBrush(QColor(0, 0, 0, 80));
    p->drawRoundedRect(cover.adjusted(4, 10, -4, 10), 14, 14);
    p->drawPixmap(QPointF(), art);
    QPainterPath clip;
    clip.addRoundedRect(cover, 14, 14);
    p->setClipPath(clip);
    if (addon)
        p->fillRect(cover, QColor(10, 8, 24, 110));

    // Titre posé sur la jaquette, sur un dégradé de nuit.
    const QFont tf = Theme::font(m_cardWidth >= 170 ? 15 : 14, QFont::Bold);
    const qreal pad = 12;
    const QStringList lines = wrapLines(shownTitle, tf, cover.width() - 2 * pad, 2);
    const qreal lh = QFontMetricsF(tf).height();
    const qreal textH = lh * lines.size() + (sub.isEmpty() ? 0 : 19);
    const qreal shadeTop = cover.bottom() - textH - pad - 34;
    QLinearGradient shade(0, shadeTop, 0, cover.bottom());
    shade.setColorAt(0, QColor(8, 6, 20, 0));
    shade.setColorAt(0.45, QColor(8, 6, 20, 170));
    shade.setColorAt(1, QColor(8, 6, 20, 238));
    p->fillRect(QRectF(cover.left(), shadeTop, cover.width(), cover.bottom() - shadeTop), shade);
    qreal y = cover.bottom() - pad - textH;
    p->setFont(tf);
    p->setPen(Theme::Color::text);
    for (const auto& l : lines) {
        p->drawText(QRectF(cover.left() + pad, y, cover.width() - 2 * pad, lh), Qt::AlignLeft | Qt::AlignVCenter, l);
        y += lh;
    }
    if (!sub.isEmpty()) {
        qreal sx = cover.left() + pad;
        if (m_showSystem && !addon) {
            p->setPen(Qt::NoPen);
            p->setBrush(sysColor);
            p->drawEllipse(QPointF(sx + 3, y + 10), 3, 3);
            sx += 11;
        }
        p->setFont(Theme::font(12, QFont::DemiBold));
        p->setPen(subColor);
        p->drawText(QRectF(sx, y + 1, cover.right() - pad - sx, 18), Qt::AlignLeft | Qt::AlignVCenter,
                    QFontMetrics(p->font()).elidedText(sub, Qt::ElideRight, int(cover.right() - pad - sx)));
    }

    // Pastilles en haut : contenu additionnel, mise à jour et DLC rattachés, ou « En cours ».
    qreal x = cover.left() + 10;
    const qreal top = cover.top() + 10;
    if (running) {
        x += drawChip(p, x, top, QObject::tr("En cours"), Theme::Color::teal) + 5;
    } else if (addon) {
        drawChip(p, x, top, update ? QObject::tr("Mise à jour") : QObject::tr("DLC"), update ? Theme::Color::teal : Theme::Color::lavender);
    } else {
        for (const QString& chip : chips) {
            const QString v = chip.mid(2);
            if (chip.startsWith(QLatin1String("u:")))
                x += drawChip(p, x, top, v.isEmpty() ? QObject::tr("MàJ") : QObject::tr("MàJ %1").arg(v), Theme::Color::teal) + 5;
            else if (chip.startsWith(QLatin1String("d:")))
                x += drawChip(p, x, top, QObject::tr("+%1 DLC").arg(v), Theme::Color::lavender) + 5;
        }
    }

    if (missing) {
        p->fillRect(cover, QColor(10, 8, 20, 170));
        p->setPen(Theme::Color::muted);
        p->setFont(Theme::font(13, QFont::DemiBold));
        p->drawText(cover.adjusted(0, -30, 0, -30), Qt::AlignCenter, QObject::tr("Fichier introuvable"));
    }
    p->setClipping(false);

    if (favorite) {
        const QRectF star(cover.right() - 32, cover.top() + 9, 22, 22);
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(10, 8, 24, 200));
        p->drawEllipse(star.adjusted(-3, -3, 3, 3));
        Theme::paintIcon(*p, QStringLiteral("star-filled"), star, Theme::Color::pink);
    }
    // Liseré clair des cartes au repos.
    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(QColor(255, 255, 255, 24), 1));
    p->drawRoundedRect(cover.adjusted(0.5, 0.5, -0.5, -0.5), 14, 14);
    pp.end();
    QPixmapCache::insert(key, out);
    return out;
}
