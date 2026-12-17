#include "HomePage.h"

#include "../core/Library.h"
#include "../core/Registry.h"
#include "../core/Settings.h"
#include "GameDelegate.h"
#include "Theme.h"

#include <QKeyEvent>
#include <QPaintEvent>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QVariantAnimation>

#include <algorithm>
#include <cmath>

namespace {
constexpr int kMargin = 34;
constexpr int kSkyH = 230;     // hauteur de la constellation des consoles
constexpr int kCoverW = 136;   // jaquettes des rangées
constexpr int kCoverH = 182;
constexpr int kCoverGap = 18;
constexpr int kHeaderH = 44;

QString countText(int n) { return n == 1 ? QObject::tr("%1 jeu").arg(n) : QObject::tr("%1 jeux").arg(n); }
} // namespace

HomePage::HomePage(Library* lib, QWidget* parent) : QWidget(parent), m_lib(lib) {
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    // Une seule animation pour tous les éléments : celui survolé s'allume, les autres s'éteignent.
    m_anim = new QVariantAnimation(this);
    m_anim->setDuration(1000000);
    m_anim->setStartValue(0);
    m_anim->setEndValue(1);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this] {
        // Seules les tuiles qui bougent sont redessinées (pas tout le ciel à chaque image).
        QRegion dirty;
        for (int i = 0; i < m_tiles.size(); ++i) {
            const qreal target = i == m_hover ? 1 : 0;
            if (!qFuzzyCompare(m_tiles[i].lift + 1, target + 1)) {
                m_tiles[i].lift += (target - m_tiles[i].lift) * 0.3;
                if (qAbs(target - m_tiles[i].lift) < 0.02)
                    m_tiles[i].lift = target;
                dirty += tileBounds(i);
            }
        }
        if (dirty.isEmpty())
            m_anim->stop();
        else
            invalidate(dirty);
    });
    connect(&ImageCache::instance(), &ImageCache::loaded, this, [this] {
        if (isVisible())
            invalidate(rect());
    });
    m_intro = new QVariantAnimation(this);
    m_intro->setStartValue(0.0);
    m_intro->setEndValue(1.0);
    m_intro->setDuration(1600);
    m_intro->setEasingCurve(QEasingCurve::InOutCubic);
    connect(m_intro, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        m_introT = v.toReal();
        invalidate(QRect(0, int(m_skyTop) - 110, width(), int(m_skyH) + 220));
    });
    refresh();
}

void HomePage::replayIntro() {
    m_introPlayed = true;
    m_introT = 0.0;
    m_intro->stop();
    m_intro->start();
}

void HomePage::showEvent(QShowEvent*) {
    if (m_introPlayed)
        return;
    m_introPlayed = true;
    m_introT = 0.0;
    m_intro->start();
}

// Avancement de l'apparition de l'étoile n° index (0 → 1) pendant l'ouverture.
qreal HomePage::starReveal(int index, int count) const {
    if (m_introT >= 1.0)
        return 1.0;
    const qreal pos = m_introT * (count + 1);
    return qBound(0.0, pos - index, 1.0);
}

void HomePage::setSkipPath(const QString& path) {
    if (path == m_skip)
        return;
    m_skip = path;
    refresh();
}

void HomePage::refresh() {
    const bool addons = !Settings::instance().hideAddons();
    m_totalGames = 0;
    m_playSeconds = 0;
    QVector<const Game*> games;
    for (const Game& g : m_lib->games()) {
        m_playSeconds += g.playSeconds;
        if (!g.isAddon && !g.missing)
            games << &g;
    }
    // Rangées : joués récemment, favoris, ajoutés récemment.
    QStringList recent, favs, added;
    QVector<const Game*> byPlayed = games, byAdded = games;
    std::sort(byPlayed.begin(), byPlayed.end(), [](const Game* a, const Game* b) { return a->lastPlayed > b->lastPlayed; });
    std::sort(byAdded.begin(), byAdded.end(), [](const Game* a, const Game* b) { return a->added > b->added; });
    for (const Game* g : byPlayed)
        if (g->lastPlayed.isValid() && g->path != m_skip && recent.size() < 24)
            recent << g->path;
    for (const Game* g : byPlayed)
        if (g->favorite && favs.size() < 24)
            favs << g->path;
    for (const Game* g : byAdded)
        if (added.size() < 24)
            added << g->path;
    m_rows.clear();
    m_rowTitles.clear();
    m_rowLinks.clear();
    auto addRow = [this](const QStringList& paths, const QString& title, const QString& link) {
        if (paths.isEmpty())
            return;
        m_rows << paths;
        m_rowTitles << title;
        m_rowLinks << link;
    };
    addRow(recent, tr("Joués récemment"), QStringLiteral("__recent"));
    addRow(favs, tr("Favoris"), QStringLiteral("__fav"));
    addRow(added, tr("Ajoutés récemment"), QStringLiteral("__all"));

    QVector<Tile> tiles;
    for (const SystemInfo& s : Registry::instance().systems()) {
        Tile t;
        t.kind = Console;
        t.id = s.id;
        t.games = m_lib->countForSystem(s.id, addons);
        m_totalGames += t.games;
        tiles << t;
    }
    Tile add;
    add.kind = Add;
    tiles << add;
    for (int r = 0; r < m_rows.size(); ++r) {
        for (const QString& path : m_rows[r]) {
            Tile t;
            t.kind = Cover;
            t.id = path;
            t.games = r; // rangée
            tiles << t;
        }
        Tile link;
        link.kind = Link;
        link.id = m_rowLinks[r];
        link.games = r;
        tiles << link;
    }
    // Garde l'animation des éléments identiques.
    for (Tile& t : tiles)
        for (const Tile& old : m_tiles)
            if (old.kind == t.kind && old.id == t.id && old.games == t.games) {
                t.lift = old.lift;
                break;
            }
    m_tiles = tiles;
    m_focus = qBound(0, m_focus, int(m_tiles.size()) - 1);
    m_hover = -1;
    layoutTiles();
    invalidate(rect());
}

void HomePage::layoutTiles() {
    const qreal w = width();
    const qreal inner = qMax(320.0, w - 2 * kMargin);
    // 1. La constellation : une étoile par console, sur une ligne qui ondule de gauche à droite.
    m_skyTop = kHeaderH;
    m_skyH = kSkyH;
    int consoles = 0;
    for (const Tile& t : m_tiles)
        if (t.kind == Console)
            ++consoles;
    const qreal step = inner / qMax(1, consoles);
    const qreal mid = m_skyTop + m_skyH / 2.0;
    int ci = 0;
    for (Tile& t : m_tiles) {
        if (t.kind != Console)
            continue;
        const qreal x = kMargin + step * (ci + 0.5);
        const qreal y = mid + std::sin(ci * 1.05 + 0.6) * (m_skyH * 0.24);
        t.star = QPointF(x, y);
        t.rect = QRectF(x - step / 2, y - 40, step, 92);
        ++ci;
    }
    // Lien « Ajouter des jeux », en haut à droite du ciel.
    for (Tile& t : m_tiles)
        if (t.kind == Add)
            t.rect = QRectF(w - kMargin - 190, 6, 190, 32);

    // 2. Les rangées de jaquettes : autant qu'il en tient sur la largeur.
    const int fit = qMax(1, int((inner + kCoverGap) / (kCoverW + kCoverGap)));
    qreal y = m_skyTop + m_skyH + 26;
    m_sections.clear();
    for (int r = 0; r < m_rows.size(); ++r) {
        m_sections << Section{m_rowTitles[r], y};
        const qreal rowTop = y + kHeaderH;
        int col = 0;
        for (Tile& t : m_tiles) {
            if (t.games != r || (t.kind != Cover && t.kind != Link))
                continue;
            if (t.kind == Link) {
                t.rect = QRectF(w - kMargin - 120, y + 4, 120, 30);
                continue;
            }
            if (col < fit)
                t.rect = QRectF(kMargin + col * (kCoverW + kCoverGap), rowTop, kCoverW, kCoverH + 30);
            else
                t.rect = QRectF(); // ne tient pas : visible avec « Tout voir »
            ++col;
        }
        y = rowTop + kCoverH + 30 + 30;
    }
    setMinimumHeight(int(y + 10));
}

void HomePage::resizeEvent(QResizeEvent*) { layoutTiles(); }

int HomePage::tileAt(const QPointF& pos) const {
    for (int i = 0; i < m_tiles.size(); ++i)
        if (!m_tiles[i].rect.isEmpty() && m_tiles[i].rect.contains(pos))
            return i;
    return -1;
}

// Navigation au clavier et à la manette : l'élément visible le plus proche dans la direction voulue.
int HomePage::neighbor(int from, int dx, int dy) const {
    if (from < 0 || from >= m_tiles.size())
        return 0;
    const QPointF c0 = m_tiles[from].kind == Console ? m_tiles[from].star : m_tiles[from].rect.center();
    int best = from;
    qreal bestScore = 1e18;
    for (int i = 0; i < m_tiles.size(); ++i) {
        if (i == from || m_tiles[i].rect.isEmpty())
            continue;
        const QPointF c = m_tiles[i].kind == Console ? m_tiles[i].star : m_tiles[i].rect.center();
        const qreal ax = c.x() - c0.x(), ay = c.y() - c0.y();
        const qreal along = dx ? ax * dx : ay * dy;      // distance dans la direction
        const qreal across = dx ? std::abs(ay) : std::abs(ax);
        if (along <= 4)
            continue;
        // Gauche/droite dans le ciel : on suit la ligne même si elle monte ou descend.
        const bool sameSky = m_tiles[i].kind == Console && m_tiles[from].kind == Console;
        const qreal score = along + across * (sameSky ? 0.2 : 2.5);
        if (score < bestScore) {
            bestScore = score;
            best = i;
        }
    }
    return best;
}

void HomePage::setHover(int index) {
    if (index == m_hover)
        return;
    m_hover = index;
    setCursor(index >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
    if (m_anim->state() != QAbstractAnimation::Running)
        m_anim->start();
}

void HomePage::mouseMoveEvent(QMouseEvent* e) { setHover(tileAt(e->position())); }
void HomePage::leaveEvent(QEvent*) { setHover(-1); }
void HomePage::mousePressEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton)
        m_pressed = tileAt(e->position());
}
void HomePage::mouseReleaseEvent(QMouseEvent* e) {
    const int at = tileAt(e->position());
    if (e->button() == Qt::LeftButton && at >= 0 && at == m_pressed) {
        m_focus = at;
        activate(at);
    }
    m_pressed = -1;
}

void HomePage::activate(int index) {
    if (index < 0 || index >= m_tiles.size())
        return;
    const Tile& t = m_tiles[index];
    switch (t.kind) {
    case Console: emit consoleChosen(t.id); break;
    case Cover: emit gameChosen(t.id); break;
    case Link: emit consoleChosen(t.id); break;
    case Add: emit addGamesRequested(); break;
    }
}

void HomePage::keyPressEvent(QKeyEvent* e) {
    int f = m_focus;
    switch (e->key()) {
    case Qt::Key_Left: f = neighbor(f, -1, 0); break;
    case Qt::Key_Right: f = neighbor(f, 1, 0); break;
    case Qt::Key_Up: f = neighbor(f, 0, -1); break;
    case Qt::Key_Down: f = neighbor(f, 0, 1); break;
    case Qt::Key_Home: f = 0; break;
    case Qt::Key_Return:
    case Qt::Key_Enter:
    case Qt::Key_Space: activate(m_focus); return;
    default: QWidget::keyPressEvent(e); return;
    }
    if (f != m_focus) {
        invalidate(tileBounds(m_focus));
        invalidate(tileBounds(f));
    }
    m_focus = f;
}

QRect HomePage::tileBounds(int index) const {
    if (index < 0 || index >= m_tiles.size())
        return {};
    const Tile& t = m_tiles[index];
    switch (t.kind) {
    case Console: // halo de l'étoile, anneau de sélection et nom au-dessus ou au-dessous
        return (t.rect.adjusted(-26, -96, 26, 96) | QRectF(t.star - QPointF(84, 84), QSizeF(168, 168))).toAlignedRect();
    case Cover:
        return t.rect.adjusted(-12, -14, 12, 12).toAlignedRect();
    case Link:
    case Add:
        return t.rect.adjusted(-6, -6, 6, 6).toAlignedRect();
    }
    return {};
}

// --- Dessin ---------------------------------------------------------------------------------

void HomePage::paintSky(QPainter& p) const {
    // Traits entre étoiles voisines : lumineux entre deux consoles qui ont des jeux, sinon à peine visibles.
    const Tile* prev = nullptr;
    int count = 0;
    for (const Tile& t : m_tiles)
        count += t.kind == Console;
    int index = 0;
    for (const Tile& t : m_tiles) {
        if (t.kind != Console)
            continue;
        const qreal reveal = starReveal(index++, count); // le trait vers cette étoile se trace avec elle
        if (prev && reveal > 0) {
            const QPointF end = prev->star + (t.star - prev->star) * reveal;
            const bool lit = prev->games > 0 && t.games > 0;
            if (lit) {
                QLinearGradient g(prev->star, t.star);
                QColor a = Theme::categoryColor(prev->id), b = Theme::categoryColor(t.id);
                a.setAlpha(150);
                b.setAlpha(150);
                g.setColorAt(0, a);
                g.setColorAt(1, b);
                p.setPen(QPen(QBrush(g), 1.6));
            } else {
                p.setPen(QPen(QColor(255, 255, 255, 34), 1, Qt::DashLine));
            }
            p.drawLine(prev->star, end);
        }
        prev = &t;
    }
}

void HomePage::paintStar(QPainter& p, const Tile& t, bool focused) const {
    const SystemInfo* sys = Registry::instance().system(t.id);
    if (!sys)
        return;
    const QColor c = sys->color;
    const QPointF s = t.star;
    const bool lit = t.games > 0;
    // Taille de l'étoile : plus la console a de jeux, plus elle brille.
    const qreal core = lit ? 5.0 + qMin(9.0, std::sqrt(qreal(t.games)) * 2.6) : 3.2;
    const qreal r = core * (1.0 + 0.25 * t.lift);
    p.setPen(Qt::NoPen);
    if (lit) {
        QRadialGradient glow(s, r * 4.2);
        QColor g = c;
        g.setAlpha(int(110 + 70 * t.lift));
        glow.setColorAt(0, g);
        g.setAlpha(0);
        glow.setColorAt(1, g);
        p.setBrush(glow);
        p.drawEllipse(s, r * 4.2, r * 4.2);
        // Étoile à quatre branches, cœur blanc.
        p.setBrush(c.lighter(130));
        p.drawPath(Theme::starPath(s, r * 1.9, 0.55));
        p.setBrush(QColor(255, 255, 255, 235));
        p.drawEllipse(s, r * 0.45, r * 0.45);
    } else {
        QColor d = c;
        d.setAlpha(int(90 + 120 * t.lift));
        p.setBrush(d);
        p.drawEllipse(s, r, r);
    }
    if (focused) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(Theme::Color::text, 2));
        p.drawEllipse(s, r * 2.6 + 6, r * 2.6 + 6);
    }
    // Nom de la console, au-dessus ou au-dessous selon que l'étoile est en haut ou en bas de la ligne.
    const bool above = s.y() < m_skyTop + m_skyH / 2.0;
    const qreal gap = lit ? r * 2.2 + 10 : 14;
    const QFont nf = Theme::font(15, QFont::Bold, true);
    const QFont sf = Theme::font(12, QFont::DemiBold);
    const QString name = sys->shortName.isEmpty() ? sys->name : sys->shortName;
    const QString sub = lit ? countText(t.games) : (sys->year ? QString::number(sys->year) : QString());
    const qreal nh = QFontMetricsF(nf).height(), sh = QFontMetricsF(sf).height();
    const qreal blockH = nh + sh;
    const qreal top = above ? s.y() - gap - blockH : s.y() + gap;
    const QRectF nameRect(t.rect.left() - 20, top, t.rect.width() + 40, nh);
    p.setFont(nf);
    QColor nc = lit ? Theme::Color::text : c;
    if (!lit)
        nc.setAlpha(int(130 + 110 * t.lift));
    p.setPen(nc);
    p.drawText(nameRect, Qt::AlignHCenter | Qt::AlignVCenter, name);
    p.setFont(sf);
    p.setPen(lit ? c.lighter(120) : Theme::Color::faint);
    p.drawText(QRectF(nameRect.left(), top + nh, nameRect.width(), sh), Qt::AlignHCenter | Qt::AlignVCenter, sub);
}

void HomePage::paintCover(QPainter& p, const Tile& t, bool focused) const {
    const Game* g = m_lib->find(t.id);
    if (!g || t.rect.isEmpty())
        return;
    const QColor c = Theme::categoryColor(g->system());
    QRectF cover(t.rect.left(), t.rect.top(), kCoverW, kCoverH);
    cover.translate(0, -5 * t.lift);
    const qreal dpr = devicePixelRatioF();
    // Ombre et lueur de la console au survol.
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 90));
    p.drawRoundedRect(cover.adjusted(3, 8, -3, 8), 14, 14);
    if (t.lift > 0.01) {
        QColor gl = c;
        gl.setAlpha(int(70 * t.lift));
        p.setBrush(gl);
        p.drawRoundedRect(cover.adjusted(-6, -6, 6, 6), 18, 18);
    }
    // Jaquette prête à poser (cache partagé avec la grille), calée sur les pixels de l'écran.
    const QString image = g->bestImage();
    const bool isCover = !image.isEmpty() && image != g->iconPath;
    cover.moveTopLeft(QPointF(qRound(cover.left() * dpr) / dpr, qRound(cover.top() * dpr) / dpr));
    p.drawPixmap(cover.topLeft(), GameDelegate::coverArt(isCover ? image : QString(), g->iconPath, g->system(), g->displayTitle(), cover.size(), dpr, 12));
    p.setBrush(Qt::NoBrush);
    if (focused) {
        QLinearGradient ring(cover.topLeft(), cover.bottomRight());
        ring.setColorAt(0, Theme::Color::aurora1);
        ring.setColorAt(1, Theme::Color::aurora2);
        p.setPen(QPen(QBrush(ring), 3));
        p.drawRoundedRect(cover.adjusted(-4, -4, 4, 4), 15, 15);
    } else {
        p.setPen(QPen(QColor(255, 255, 255, int(28 + 60 * t.lift)), 1));
        p.drawRoundedRect(cover.adjusted(0.5, 0.5, -0.5, -0.5), 12, 12);
    }
    // Titre sous la jaquette, avec le point de la console.
    p.setPen(Qt::NoPen);
    p.setBrush(c);
    p.drawEllipse(QPointF(cover.left() + 4, cover.bottom() + 19), 3, 3);
    p.setFont(Theme::font(13, QFont::DemiBold));
    p.setPen(t.lift > 0.5 ? Theme::Color::text : Theme::Color::muted.lighter(115));
    p.drawText(QRectF(cover.left() + 12, cover.bottom() + 8, kCoverW - 12, 22), Qt::AlignLeft | Qt::AlignVCenter,
               QFontMetrics(p.font()).elidedText(g->displayTitle(), Qt::ElideRight, kCoverW - 12));
}

void HomePage::paintLink(QPainter& p, const Tile& t, bool focused) const {
    if (t.rect.isEmpty())
        return;
    const QString text = t.kind == Add ? tr("Ajouter des jeux") : tr("Tout voir");
    const QFont f = Theme::font(13, QFont::DemiBold);
    const qreal w = QFontMetricsF(f).horizontalAdvance(text) + (t.kind == Add ? 46 : 30);
    const QRectF pill(t.rect.right() - w, t.rect.center().y() - 15, w, 30);
    p.setPen(QPen(focused ? Theme::Color::text : QColor(255, 255, 255, int(30 + 70 * t.lift)), focused ? 2 : 1));
    p.setBrush(QColor(255, 255, 255, int(8 + 20 * t.lift)));
    p.drawRoundedRect(pill, 15, 15);
    qreal x = pill.left() + 15;
    if (t.kind == Add) {
        Theme::paintIcon(p, QStringLiteral("plus"), QRectF(x - 2, pill.center().y() - 8, 16, 16), Theme::Color::gold);
        x += 18;
    }
    p.setFont(f);
    p.setPen(t.kind == Add ? Theme::Color::gold : Theme::Color::text);
    p.drawText(QRectF(x, pill.top(), pill.right() - x - 10, pill.height()), Qt::AlignLeft | Qt::AlignVCenter, text);
}

void HomePage::invalidate(const QRegion& region) {
    m_cacheDirty += region;
    update(region);
}

void HomePage::paintEvent(QPaintEvent* e) {
    const qreal dpr = devicePixelRatioF();
    const QSize px = (QSizeF(size()) * dpr).toSize();
    if (m_cache.size() != px) {
        m_cache = QPixmap(px);
        m_cache.setDevicePixelRatio(dpr);
        m_cache.fill(Qt::transparent); // avec canal alpha : le ciel de la fenêtre reste visible derrière
        m_cacheDirty = rect();
    }
    if (!m_cacheDirty.isEmpty()) {
        const QRegion dirty = m_cacheDirty & rect();
        m_cacheDirty = QRegion();
        QPainter cp(&m_cache);
        cp.setClipRegion(dirty);
        cp.setCompositionMode(QPainter::CompositionMode_Source);
        for (const QRect& r : dirty)
            cp.fillRect(r, Qt::transparent);
        cp.setCompositionMode(QPainter::CompositionMode_SourceOver);
        renderContent(cp, dirty.boundingRect());
    }
    QPainter p(this);
    for (const QRect& r : e->region())
        p.drawPixmap(r, m_cache, QRectF(QPointF(r.topLeft()) * dpr, QSizeF(r.size()) * dpr));
}

void HomePage::renderContent(QPainter& p, const QRect& dirty) {
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    // En-tête du ciel : titre et ce que contient la bibliothèque.
    p.setPen(Theme::Color::text);
    const QFont hf = Theme::font(24, QFont::Bold, true);
    p.setFont(hf);
    const QString head = tr("Tes consoles");
    p.drawText(QRectF(kMargin, 4, width() - 2 * kMargin, 36), Qt::AlignLeft | Qt::AlignVCenter, head);
    QString summary = countText(m_totalGames);
    if (m_playSeconds >= 3600)
        summary = tr("%1, %2 h de jeu").arg(summary).arg(m_playSeconds / 3600);
    else if (m_playSeconds >= 60)
        summary = tr("%1, %2 min de jeu").arg(summary).arg(m_playSeconds / 60);
    p.setPen(Theme::Color::muted);
    p.setFont(Theme::font(15, QFont::Medium));
    p.drawText(QRectF(kMargin + QFontMetricsF(hf).horizontalAdvance(head) + 18, 6, 400, 34), Qt::AlignLeft | Qt::AlignVCenter, summary);

    paintSky(p);
    for (int i = 0; i < m_tiles.size(); ++i) {
        const Tile& t = m_tiles[i];
        if (!tileBounds(i).intersects(dirty)) // hors de la zone à redessiner (survol, focus)
            continue;
        const bool focused = hasFocus() && i == m_focus;
        switch (t.kind) {
        case Console: {
            int index = 0, count = 0;
            for (int k = 0; k < m_tiles.size(); ++k)
                if (m_tiles[k].kind == Console) {
                    if (k < i)
                        ++index;
                    ++count;
                }
            const qreal a = starReveal(index, count);
            if (a <= 0)
                break;
            p.setOpacity(a);
            paintStar(p, t, focused);
            p.setOpacity(1.0);
            break;
        }
        case Cover: if (i != m_hover) paintCover(p, t, focused); break;
        case Link:
        case Add: paintLink(p, t, focused); break;
        }
    }
    if (m_hover >= 0 && m_hover < m_tiles.size() && m_tiles[m_hover].kind == Cover) // la jaquette survolée passe au-dessus
        paintCover(p, m_tiles[m_hover], hasFocus() && m_hover == m_focus);

    // Titres des rangées.
    p.setFont(Theme::font(19, QFont::Bold, true));
    p.setPen(Theme::Color::text);
    for (const Section& s : m_sections)
        p.drawText(QRectF(kMargin, s.top, width() - 2 * kMargin, 38), Qt::AlignLeft | Qt::AlignVCenter, s.title);
}
