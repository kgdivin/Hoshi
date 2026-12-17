#include "IntroOverlay.h"

#include "../core/Registry.h"
#include "Theme.h"

#include <QEasingCurve>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QRandomGenerator>
#include <QTimer>

#include <cmath>

namespace {
constexpr qreal kTotal = 2600;   // durée de l'ouverture (ms)
constexpr qreal kFadeStart = 1950;
qreal phase(qreal t, qreal from, qreal to) { return qBound(0.0, (t - from) / (to - from), 1.0); }
qreal ease(qreal x, QEasingCurve::Type type) { return QEasingCurve(type).valueForProgress(x); }
} // namespace

IntroOverlay::IntroOverlay(QWidget* parent) : QWidget(parent) {
    setAttribute(Qt::WA_OpaquePaintEvent, false);
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::PointingHandCursor);
    m_timer = new QTimer(this);
    m_timer->setInterval(15);
    connect(m_timer, &QTimer::timeout, this, [this] {
        if (t() >= kTotal) {
            m_timer->stop();
            emit finished();
            return;
        }
        update();
    });
    QRandomGenerator rng(2026);
    for (int i = 0; i < 70; ++i)
        m_sparks << Spark{QPointF(rng.bounded(1.0), rng.bounded(1.0)), 0.6 + rng.bounded(1.8), rng.bounded(700.0)};
}

void IntroOverlay::start() {
    m_clock.start();
    m_timer->start();
    setFocus();
    show();
    raise();
}

void IntroOverlay::skip() {
    if (m_skipAt < 0 && t() < kFadeStart)
        m_skipAt = m_clock.elapsed();
}

qreal IntroOverlay::t() const {
    const qreal e = m_clock.isValid() ? m_clock.elapsed() : 0;
    if (m_skipAt < 0)
        return e;
    // Passée : on saute directement au fondu final.
    return kFadeStart + (e - m_skipAt) * 1.6;
}

void IntroOverlay::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal T = t();
    const qreal w = width(), h = height();
    const QPointF c(w / 2, h / 2 - 30);
    const qreal fade = 1.0 - ease(phase(T, kFadeStart, kTotal), QEasingCurve::InOutCubic);
    p.setOpacity(fade);

    // Nuit profonde, avec un halo violet qui monte au centre.
    p.fillRect(rect(), Theme::Color::bg);
    {
        QRadialGradient g(c, qMax(w, h) * 0.7);
        QColor a = Theme::Color::aurora1;
        a.setAlpha(int(70 * ease(phase(T, 0, 1100), QEasingCurve::OutCubic)));
        g.setColorAt(0, a);
        a.setAlpha(0);
        g.setColorAt(1, a);
        p.fillRect(rect(), g);
    }
    // Étoiles qui s'allument une à une.
    p.setPen(Qt::NoPen);
    for (const Spark& s : m_sparks) {
        const qreal a = ease(phase(T, s.delay, s.delay + 500), QEasingCurve::OutCubic);
        if (a <= 0)
            continue;
        p.setBrush(QColor(225, 228, 255, int(170 * a)));
        p.drawEllipse(QPointF(s.pos.x() * w, s.pos.y() * h), s.size, s.size);
    }

    // Zoom d'ensemble pendant le fondu : on « traverse » l'étoile.
    p.save();
    const qreal zoom = 1.0 + 0.35 * ease(phase(T, kFadeStart, kTotal), QEasingCurve::InCubic);
    p.translate(c);
    p.scale(zoom, zoom);
    p.translate(-c);

    // Onde lumineuse à la naissance de l'étoile.
    const qreal burst = phase(T, 250, 1150);
    if (burst > 0 && burst < 1) {
        const qreal rr = 40 + 420 * ease(burst, QEasingCurve::OutCubic);
        QColor ring = Theme::Color::gold;
        ring.setAlpha(int(150 * (1 - burst)));
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(ring, 2.5));
        p.drawEllipse(c, rr, rr);
    }
    // Orbite qui se trace, puis les couleurs des consoles qui s'allument dessus.
    const qreal orbitP = ease(phase(T, 650, 1450), QEasingCurve::InOutCubic);
    const QRectF orbit(-170, -54, 340, 108);
    if (orbitP > 0) {
        p.save();
        p.translate(c);
        p.rotate(-18);
        p.setBrush(Qt::NoBrush);
        QColor oc(255, 255, 255, 90);
        p.setPen(QPen(oc, 1.6, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(orbit, 200 * 16, -int(360 * 16 * orbitP));
        const auto& systems = Registry::instance().systems();
        const int n = int(systems.size());
        for (int i = 0; i < n; ++i) {
            const qreal appear = phase(T, 900 + i * 45, 1150 + i * 45);
            if (appear <= 0)
                continue;
            const qreal a = 2 * M_PI * i / n + 0.35;
            const QPointF d(orbit.width() / 2 * std::cos(a), orbit.height() / 2 * std::sin(a));
            QColor col = systems[i].color;
            QColor glow = col;
            glow.setAlpha(int(90 * appear));
            p.setPen(Qt::NoPen);
            p.setBrush(glow);
            p.drawEllipse(d, 9 * appear, 9 * appear);
            col.setAlpha(int(255 * appear));
            p.setBrush(col.lighter(120));
            p.drawEllipse(d, 4 * appear, 4 * appear);
        }
        p.restore();
    }
    // L'étoile : elle grandit avec un léger rebond et tourne un peu.
    const qreal grow = ease(phase(T, 200, 950), QEasingCurve::OutBack);
    if (grow > 0) {
        const qreal r = 78 * grow;
        QRadialGradient halo(c, r * 2.6);
        halo.setColorAt(0, QColor(255, 210, 120, 150));
        halo.setColorAt(0.4, QColor(255, 170, 70, 50));
        halo.setColorAt(1, QColor(255, 170, 70, 0));
        p.setPen(Qt::NoPen);
        p.setBrush(halo);
        p.drawEllipse(c, r * 2.6, r * 2.6);
        p.save();
        p.translate(c);
        p.rotate((1 - grow) * -40);
        const QPainterPath star = Theme::starPath(QPointF(0, 0), r, 0.62);
        QLinearGradient gold(QPointF(0, -r), QPointF(0, r));
        gold.setColorAt(0, QColor(0xFF, 0xF2, 0xC6));
        gold.setColorAt(0.45, QColor(0xFF, 0xCF, 0x6A));
        gold.setColorAt(1, QColor(0xF0, 0x8A, 0x2A));
        p.setBrush(gold);
        p.drawPath(star);
        p.restore();
    }
    // Le nom, lettre par lettre, puis la phrase.
    const QString name = QStringLiteral("Hoshi");
    QFont nf = Theme::font(84, QFont::ExtraBold, true);
    p.setFont(nf);
    const QFontMetricsF fm(nf);
    qreal x = c.x() - fm.horizontalAdvance(name) / 2;
    const qreal baseY = c.y() + 150;
    for (int i = 0; i < name.size(); ++i) {
        const qreal a = ease(phase(T, 1050 + i * 70, 1450 + i * 70), QEasingCurve::OutCubic);
        const QString ch = name.mid(i, 1);
        if (a > 0) {
            QColor col = Theme::Color::text;
            col.setAlphaF(a);
            p.setPen(col);
            p.drawText(QPointF(x, baseY + (1 - a) * 26), ch);
        }
        x += fm.horizontalAdvance(ch);
    }
    const qreal tag = ease(phase(T, 1450, 1850), QEasingCurve::OutCubic);
    if (tag > 0) {
        QColor col = Theme::Color::muted;
        col.setAlphaF(tag);
        p.setPen(col);
        p.setFont(Theme::font(17, QFont::Medium));
        p.drawText(QRectF(0, baseY + 22, w, 30), Qt::AlignHCenter | Qt::AlignVCenter, tr("Tous tes jeux, une seule étoile"));
    }
    p.restore();
}
