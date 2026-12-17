#include "HeroBand.h"

#include "../core/HardwareInfo.h"
#include "../core/PcChecker.h"
#include "../core/Lang.h"
#include "../core/Library.h"
#include "../core/Registry.h"
#include "GameDelegate.h"
#include "Theme.h"

#include <QDateTime>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QRegularExpression>
#include <QToolButton>
#include <QVariantAnimation>

// ===========================================================================
// PlayOrb
// ===========================================================================
PlayOrb::PlayOrb(QWidget* parent) : QAbstractButton(parent) {
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
    setFixedSize(72, 72);
    m_anim = new QVariantAnimation(this);
    m_anim->setDuration(220);
    m_anim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        m_glow = v.toReal();
        update();
    });
}

void PlayOrb::enterEvent(QEnterEvent*) {
    m_anim->stop();
    m_anim->setStartValue(m_glow);
    m_anim->setEndValue(1.0);
    m_anim->start();
}

void PlayOrb::leaveEvent(QEvent*) {
    m_anim->stop();
    m_anim->setStartValue(m_glow);
    m_anim->setEndValue(0.0);
    m_anim->start();
}

void PlayOrb::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QPointF c = QRectF(rect()).center();
    const qreal r = 25 + 2 * m_glow;
    const bool on = isEnabled();
    // Halo : plus large et plus vif au survol.
    QRadialGradient halo(c, r + 11);
    QColor h1 = Theme::Color::aurora1, h2 = Theme::Color::aurora2;
    h1.setAlpha(on ? int(90 + 80 * m_glow) : 0);
    h2.setAlpha(0);
    halo.setColorAt(0.55, h1);
    halo.setColorAt(1, h2);
    p.setPen(Qt::NoPen);
    p.setBrush(halo);
    p.drawEllipse(c, r + 11, r + 11);
    // L'astre : dégradé d'aurore, reflet clair en haut.
    QLinearGradient g(c - QPointF(r, r), c + QPointF(r, r));
    g.setColorAt(0, on ? Theme::Color::aurora1.lighter(isDown() ? 95 : 110) : QColor(255, 255, 255, 30));
    g.setColorAt(1, on ? Theme::Color::aurora2 : QColor(255, 255, 255, 18));
    p.setBrush(g);
    p.drawEllipse(c, r, r);
    QRadialGradient shine(c - QPointF(r * 0.3, r * 0.45), r * 0.9);
    shine.setColorAt(0, QColor(255, 255, 255, 90));
    shine.setColorAt(1, QColor(255, 255, 255, 0));
    p.setBrush(shine);
    p.drawEllipse(c, r, r);
    if (hasFocus()) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(Qt::white, 2));
        p.drawEllipse(c, r + 5, r + 5);
    }
    // Triangle « lecture », légèrement décalé vers la droite pour paraître centré.
    QPainterPath tri;
    const qreal t = r * 0.42;
    tri.moveTo(c.x() - t * 0.62, c.y() - t);
    tri.lineTo(c.x() + t * 1.0, c.y());
    tri.lineTo(c.x() - t * 0.62, c.y() + t);
    tri.closeSubpath();
    p.setPen(QPen(on ? Qt::white : Theme::Color::faint, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(on ? QColor(Qt::white) : Theme::Color::faint);
    p.drawPath(tri);
}

// ===========================================================================
// HeroBand
// ===========================================================================
namespace {
QString whenText(const QDateTime& t) {
    const qint64 days = t.date().daysTo(QDate::currentDate());
    if (days <= 0)
        return QObject::tr("Joué aujourd'hui");
    if (days == 1)
        return QObject::tr("Joué hier");
    if (days < 30)
        return QObject::tr("Joué il y a %1 jours").arg(days);
    return QObject::tr("Joué le %1").arg(Lang::locale().toString(t.date(), QObject::tr("d MMMM yyyy")));
}
QString totalText(qint64 s) {
    if (s < 60)
        return {};
    if (s < 3600)
        return QObject::tr("%1 min au total").arg(s / 60);
    return QObject::tr("%1 h %2 au total").arg(s / 3600).arg((s % 3600) / 60, 2, 10, QLatin1Char('0'));
}
constexpr int kHeight = 262;
constexpr int kLeft = 34;
} // namespace

HeroBand::HeroBand(Library* lib, QWidget* parent) : QWidget(parent), m_lib(lib) {
    setFixedHeight(kHeight);
    m_play = new PlayOrb(this);
    connect(m_play, &PlayOrb::clicked, this, [this] { emit playRequested(m_path); });
    auto mkGhost = [this](const QString& icon, const QString& tip) {
        auto* b = new QToolButton(this);
        b->setIcon(Theme::icon(icon, Theme::Color::text, 19));
        b->setIconSize(QSize(19, 19));
        b->setToolTip(tip);
        b->setCursor(Qt::PointingHandCursor);
        b->setFixedSize(42, 42);
        b->setStyleSheet(Theme::ghostButtonStyle(21));
        return b;
    };
    m_fav = mkGhost(QStringLiteral("star"), tr("Ajouter aux favoris (Ctrl+D)"));
    connect(m_fav, &QToolButton::clicked, this, [this] { emit favoriteRequested(m_path); });
    m_details = mkGhost(QStringLiteral("panel"), tr("Fiche du jeu : émulateur, jaquette, contenus"));
    m_details->setCheckable(true);
    connect(m_details, &QToolButton::clicked, this, [this](bool on) { emit detailsRequested(on); });
    // Pendant une partie : « Arrêter » ferme le jeu sans quitter Hoshi.
    m_stop = new QToolButton(this);
    m_stop->setText(tr("Arrêter le jeu"));
    m_stop->setIcon(Theme::icon(QStringLiteral("stop"), Theme::Color::danger, 16));
    m_stop->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_stop->setCursor(Qt::PointingHandCursor);
    m_stop->setFixedHeight(42);
    m_stop->setStyleSheet(QStringLiteral("QToolButton { background: rgba(255,92,114,0.14); border: 1px solid rgba(255,92,114,0.55); border-radius: 21px;"
                                         " color: %1; padding: 0 16px; font-weight: 700; }"
                                         "QToolButton:hover { background: rgba(255,92,114,0.26); }")
                              .arg(Theme::Color::text.name()));
    m_stop->hide();
    connect(m_stop, &QToolButton::clicked, this, &HeroBand::stopRequested);
    connect(&ImageCache::instance(), &ImageCache::loaded, this, [this] {
        if (m_cacheWaitsArt)
            refreshContent();
    });
}

bool HeroBand::showResume() {
    const Game* best = nullptr;
    for (const Game& g : m_lib->games())
        if (!g.isAddon && !g.missing && g.lastPlayed.isValid() && (!best || g.lastPlayed > best->lastPlayed))
            best = &g;
    m_resume = true;
    m_path = best ? best->path : QString();
    syncState();
    return best;
}

bool HeroBand::showGame(const QString& path) {
    m_resume = false;
    m_path = m_lib->find(path) ? path : QString();
    syncState();
    return !m_path.isEmpty();
}

QString HeroBand::image() const {
    const Game* g = m_lib->find(m_path);
    return g ? g->bestImage() : QString();
}

void HeroBand::syncState() {
    const Game* g = m_lib->find(m_path);
    m_play->setEnabled(g && !g->missing && !m_running);
    m_play->setToolTip(m_resume ? tr("Reprendre (Entrée)") : tr("Jouer (Entrée)"));
    const bool fav = g && g->favorite;
    m_fav->setIcon(Theme::icon(fav ? QStringLiteral("star-filled") : QStringLiteral("star"), fav ? Theme::Color::pink : Theme::Color::text, 19));
    m_fav->setToolTip(fav ? tr("Retirer des favoris (Ctrl+D)") : tr("Ajouter aux favoris (Ctrl+D)"));
    m_fav->setVisible(g && !g->isAddon);
    m_stop->setVisible(m_running);
    layoutButtons();
    refreshContent();
}

void HeroBand::refreshContent() {
    m_cache = QPixmap();
    update();
}

void HeroBand::setRunning(bool running) {
    m_running = running;
    syncState();
}

void HeroBand::setDetailsShown(bool on) { m_details->setChecked(on); }

void HeroBand::resizeEvent(QResizeEvent*) {
    layoutButtons();
    m_cache = QPixmap();
}

QRectF HeroBand::coverRect() const {
    const qreal h = height() - 62; // place pour le reflet sous la jaquette
    return {qreal(kLeft), 16, h * 0.75, h};
}

void HeroBand::layoutButtons() {
    m_textLeft = width() > 760 ? coverRect().right() + 36 : kLeft;
    const int y = height() - m_play->height() - 18;
    m_play->move(int(m_textLeft) - 6, y);
    // « Jouer » s'écrit à côté de l'astre ; favori et fiche viennent après.
    int x = int(playLabelRect().right()) + 18;
    const int cy = y + (m_play->height() - m_fav->height()) / 2;
    if (m_fav->isVisibleTo(this)) {
        m_fav->move(x, cy);
        x += m_fav->width() + 8;
    }
    m_details->move(x, cy);
    x += m_details->width() + 14;
    m_stop->adjustSize();
    m_stop->move(x, cy);
}

QRectF HeroBand::playLabelRect() const {
    const QString label = m_running ? tr("En cours…") : m_resume ? tr("Reprendre") : tr("Jouer");
    const qreal w = QFontMetricsF(Theme::font(22, QFont::Bold, true)).horizontalAdvance(label) + 4;
    const QRectF orb = m_play->geometry();
    return {orb.right() + 8, orb.top() + 10, qMax(w, 60.0), orb.height() - 20};
}

void HeroBand::mousePressEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton || m_path.isEmpty())
        return;
    if (playLabelRect().contains(e->position()) && m_play->isEnabled())
        emit playRequested(m_path);
    else if (m_resume && coverRect().contains(e->position()))
        emit selectRequested(m_path);
}

void HeroBand::paintEvent(QPaintEvent* e) {
    if (!m_lib->find(m_path))
        return;
    const qreal dpr = devicePixelRatioF();
    const QSize px = (QSizeF(size()) * dpr).toSize();
    if (m_cache.size() != px) {
        m_cache = QPixmap(px);
        m_cache.setDevicePixelRatio(dpr);
        m_cache.fill(Qt::transparent);
        QPainter cp(&m_cache);
        render(cp);
    }
    QPainter p(this);
    p.drawPixmap(e->rect(), m_cache, QRectF(QPointF(e->rect().topLeft()) * dpr, QSizeF(e->rect().size()) * dpr));
}

void HeroBand::render(QPainter& p) {
    const Game* g = m_lib->find(m_path);
    if (!g)
        return;
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const QColor c = Theme::categoryColor(g->system());
    const qreal dpr = devicePixelRatioF();
    m_cacheWaitsArt = false;

    // Jaquette en grand, à gauche, avec une lueur de la console et son reflet sur le « sol ».
    if (width() > 760) {
        const QRectF cr = coverRect();
        const QString image = g->bestImage();
        const bool isCover = !image.isEmpty() && image != g->iconPath;
        const QString coverFile = isCover ? image : QString();
        // Image pas encore chargée : on redessinera dès qu'elle arrive.
        const QPixmap art = GameDelegate::coverArt(coverFile, g->iconPath, g->system(), g->displayTitle(), cr.size(), dpr, 14, &m_cacheWaitsArt);
        QImage card((cr.size() * dpr).toSize(), QImage::Format_ARGB32_Premultiplied);
        card.setDevicePixelRatio(dpr);
        card.fill(Qt::transparent);
        {
            QPainter cp(&card);
            cp.setRenderHint(QPainter::Antialiasing);
            cp.drawPixmap(QPointF(), art);
            cp.setBrush(Qt::NoBrush);
            cp.setPen(QPen(QColor(255, 255, 255, 50), 1));
            cp.drawRoundedRect(QRectF(QPointF(), cr.size()).adjusted(0.5, 0.5, -0.5, -0.5), 14, 14);
        }
        QColor glow = c;
        p.setPen(Qt::NoPen);
        for (int i = 4; i >= 1; --i) { // halo en couches : pas d'effet graphique coûteux
            glow.setAlpha(9 + 5 * (4 - i));
            p.setBrush(glow);
            p.drawRoundedRect(cr.adjusted(-i * 5, -i * 5 + 4, i * 5, i * 5 + 4), 14 + i * 5, 14 + i * 5);
        }
        p.drawImage(cr.topLeft(), card);
        // Reflet : la carte retournée, qui s'efface vers le bas.
        QImage mirror = card.mirrored(false, true);
        mirror.setDevicePixelRatio(dpr);
        {
            QPainter mp(&mirror);
            mp.setCompositionMode(QPainter::CompositionMode_DestinationIn);
            QLinearGradient fade(0, 0, 0, cr.height());
            fade.setColorAt(0, QColor(0, 0, 0, 120));
            fade.setColorAt(0.30, QColor(0, 0, 0, 0));
            mp.fillRect(QRectF(QPointF(), cr.size()), fade);
        }
        p.drawImage(QPointF(cr.left(), cr.bottom() + 4), mirror);
    }

    // Console : point lumineux à sa couleur, puis son nom.
    const SystemInfo* sys = Registry::instance().system(g->system());
    const qreal left = m_textLeft;
    const qreal textRight = width() - 34;
    qreal y = 26;
    QColor halo = c;
    halo.setAlpha(80);
    p.setPen(Qt::NoPen);
    p.setBrush(halo);
    p.drawEllipse(QPointF(left + 5, y + 11), 7, 7);
    p.setBrush(c.lighter(110));
    p.drawEllipse(QPointF(left + 5, y + 11), 3.5, 3.5);
    p.setFont(Theme::font(15, QFont::DemiBold));
    p.setPen(c.lighter(130));
    QString sysName = sys ? sys->name : g->system();
    if (g->isAddon)
        sysName = tr("%1, %2").arg(sysName, g->addonKind == QLatin1String("update") ? tr("mise à jour") : tr("DLC"));
    if (m_resume)
        sysName = tr("%1, là où tu t'es arrêté").arg(sysName);
    p.drawText(QRectF(left + 20, y, textRight - left - 20, 22), Qt::AlignLeft | Qt::AlignVCenter, sysName);

    // Titre : grand, sur deux lignes au plus.
    y += 32;
    const QString title = g->isAddon && !g->addonName.isEmpty() ? g->addonName : g->displayTitle();
    const qreal maxW = textRight - left;
    int px = width() > 1200 ? 56 : 46;
    QFont tf = Theme::font(px, QFont::ExtraBold, true);
    while (px > 32 && QFontMetricsF(tf).horizontalAdvance(title) > maxW * 1.7) { // titres longs : un peu plus petit
        px -= 4;
        tf = Theme::font(px, QFont::ExtraBold, true);
    }
    p.setFont(tf);
    const qreal lh = QFontMetricsF(tf).lineSpacing();
    const QRectF titleBox(left, y, maxW, lh * 2);
    const QRectF bound = p.boundingRect(titleBox, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, title);
    const QString shown = bound.height() > lh * 2.2 ? QFontMetrics(tf).elidedText(title, Qt::ElideRight, int(maxW * 1.85)) : title;
    // Titre en lumière d'étoile, avec un léger dégradé vers le bas.
    QLinearGradient ink(0, y, 0, y + qMin(bound.height(), lh * 2));
    ink.setColorAt(0, Qt::white);
    ink.setColorAt(1, Theme::Color::text.darker(112));
    p.setPen(QPen(QBrush(ink), 1));
    p.drawText(titleBox, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, shown);
    y += qMin(bound.height(), lh * 2) + 6;

    // Temps de jeu et contenus rattachés.
    QStringList meta;
    if (g->lastPlayed.isValid())
        meta << whenText(g->lastPlayed);
    else if (!g->isAddon)
        meta << tr("Jamais lancé");
    if (const QString t = totalText(g->playSeconds); !t.isEmpty())
        meta << t;
    if (g->missing)
        meta = QStringList{tr("Fichier introuvable")};
    const QFont mf = Theme::font(15, QFont::Medium);
    p.setFont(mf);
    p.setPen(g->missing ? Theme::Color::danger : Theme::Color::muted);
    const QString metaText = meta.join(QStringLiteral(", "));
    p.drawText(QRectF(left, y, maxW, 22), Qt::AlignLeft | Qt::AlignVCenter, metaText);
    qreal x = left + QFontMetricsF(mf).horizontalAdvance(metaText) + 14;
    if (!g->isAddon) {
        const Library::AddonStats st = m_lib->addonStats(*g);
        QStringList chips;
        if (st.updates > 0) {
            static const QRegularExpression ver(QStringLiteral("(\\d+(?:\\.\\d+)+|n°\\d+|v\\d+)"));
            const auto m = ver.match(st.latestUpdate);
            chips << (m.hasMatch() ? tr("MàJ %1").arg(m.captured(1)) : tr("MàJ"));
        }
        if (st.dlcs > 0)
            chips << tr("%n DLC", nullptr, st.dlcs);
        QVector<QColor> colors;
        for (int i = 0; i < chips.size(); ++i)
            colors << (i == 0 && st.updates > 0 ? Theme::Color::teal : Theme::Color::lavender);
        // FPS moyen mesuré sur les parties précédentes.
        if (g->fpsSeconds > 0) {
            chips << tr("%1 FPS en moyenne").arg(qRound(g->fpsAvg));
            colors << Theme::Color::aurora2;
        }
        // Avis de « Mon PC » sur cette console.
        HardwareInfo::Check hc = HardwareInfo::instance().check(g->system());
        if (g->system() == QLatin1String("pc")) // jeu PC : vérificateur de Hoshi (page Steam du jeu)
            hc.verdict = PcChecker::instance().verdictForTitle(g->displayTitle());
        if (hc.verdict != HardwareInfo::Unknown) {
            chips << tr("Ton PC : %1").arg(HardwareInfo::verdictText(hc.verdict).toLower());
            colors << (hc.verdict == HardwareInfo::Great ? Theme::Color::teal
                       : hc.verdict == HardwareInfo::Playable ? Theme::Color::gold : Theme::Color::danger);
        }
        const QFont cf = Theme::font(13, QFont::DemiBold);
        p.setFont(cf);
        for (int i = 0; i < chips.size(); ++i) {
            const qreal w = QFontMetricsF(cf).horizontalAdvance(chips[i]) + 22;
            if (x + w > textRight)
                break;
            const QRectF chip(x, y, w, 22);
            const QColor accent = colors[i];
            QColor bg = accent;
            bg.setAlpha(36);
            p.setPen(Qt::NoPen);
            p.setBrush(bg);
            p.drawRoundedRect(chip, 11, 11);
            p.setPen(accent);
            p.drawText(chip, Qt::AlignCenter, chips[i]);
            x += w + 6;
        }
    }

    // « Jouer » à côté de l'astre.
    const QRectF lr = playLabelRect();
    p.setFont(Theme::font(22, QFont::Bold, true));
    p.setPen(m_play->isEnabled() ? Theme::Color::text : Theme::Color::faint);
    const QString label = m_running ? tr("En cours…") : m_resume ? tr("Reprendre") : tr("Jouer");
    p.drawText(lr, Qt::AlignLeft | Qt::AlignVCenter, label);
}
