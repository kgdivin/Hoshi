#include "FullscreenHint.h"

#include "Theme.h"

#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QScreen>
#include <QTimer>

namespace {
constexpr int kH = 56;      // hauteur de la bulle
constexpr int kCapH = 32;   // hauteur d'une touche
constexpr int kPad = 22;
constexpr int kGap = 8;

QFont labelFont() { return Theme::font(16, QFont::DemiBold); }
QFont capFont() { return Theme::font(15, QFont::Bold, true); }

int capWidth(const QString& k) { return qMax(kCapH + 6, int(QFontMetricsF(capFont()).horizontalAdvance(k)) + 24); }
} // namespace

FullscreenHint::FullscreenHint()
    : QWidget(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::WindowTransparentForInput |
                           Qt::WindowDoesNotAcceptFocus) {
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    m_delay = new QTimer(this);
    m_delay->setSingleShot(true);
    connect(m_delay, &QTimer::timeout, this, &FullscreenHint::appear);
    m_life = new QTimer(this);
    m_life->setSingleShot(true);
    connect(m_life, &QTimer::timeout, this, &FullscreenHint::fadeOut);
    m_fade = new QPropertyAnimation(this, "windowOpacity", this);
    connect(m_fade, &QPropertyAnimation::finished, this, [this] {
        if (windowOpacity() < 0.01)
            hide();
    });
}

void FullscreenHint::showKey(const QString& key, int delayMs, int durationMs) {
    dismiss();
    if (key.trimmed().isEmpty())
        return;
    m_label = tr("Pour quitter le plein écran");
    m_keys.clear();
    for (const QString& k : key.split(QLatin1Char('+'), Qt::SkipEmptyParts))
        m_keys << k.trimmed();
    m_duration = durationMs;
    // Taille : texte, puis les touches séparées par « + ».
    int w = kPad + int(QFontMetricsF(labelFont()).horizontalAdvance(m_label)) + 16;
    for (int i = 0; i < m_keys.size(); ++i)
        w += capWidth(m_keys[i]) + (i ? 2 * kGap + int(QFontMetricsF(capFont()).horizontalAdvance(QStringLiteral("+"))) : 0);
    setFixedSize(w + kPad, kH);
    m_delay->start(qMax(0, delayMs));
}

void FullscreenHint::dismiss() {
    m_delay->stop();
    m_life->stop();
    m_fade->stop();
    hide();
}

void FullscreenHint::appear() {
    // En haut, au centre de l'écran principal : là où les émulateurs ouvrent leur plein écran.
    if (const QScreen* screen = QGuiApplication::primaryScreen()) {
        const QRect a = screen->geometry();
        move(a.center().x() - width() / 2, a.top() + qMax(24, a.height() / 14));
    }
    setWindowOpacity(0.0);
    show();
    raise();
    m_fade->stop();
    m_fade->setDuration(260);
    m_fade->setStartValue(0.0);
    m_fade->setEndValue(1.0);
    m_fade->start();
    m_life->start(m_duration);
}

void FullscreenHint::fadeOut() {
    m_fade->stop();
    m_fade->setDuration(600);
    m_fade->setStartValue(windowOpacity());
    m_fade->setEndValue(0.0);
    m_fade->start();
}

void FullscreenHint::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
    // Verre sombre de Hoshi, liseré en dégradé d'aurore.
    QLinearGradient rim(r.topLeft(), r.topRight());
    QColor a1 = Theme::Color::aurora1, a2 = Theme::Color::aurora2;
    a1.setAlpha(170);
    a2.setAlpha(170);
    rim.setColorAt(0, a1);
    rim.setColorAt(1, a2);
    p.setPen(QPen(QBrush(rim), 1.5));
    p.setBrush(QColor(12, 9, 28, 232));
    p.drawRoundedRect(r, r.height() / 2, r.height() / 2);

    qreal x = r.left() + kPad;
    p.setFont(labelFont());
    p.setPen(Theme::Color::text);
    const qreal lw = QFontMetricsF(p.font()).horizontalAdvance(m_label);
    p.drawText(QRectF(x, r.top(), lw + 2, r.height()), Qt::AlignLeft | Qt::AlignVCenter, m_label);
    x += lw + 16;

    const qreal capTop = r.center().y() - kCapH / 2.0;
    for (int i = 0; i < m_keys.size(); ++i) {
        if (i) { // « + » entre deux touches
            p.setFont(capFont());
            p.setPen(Theme::Color::muted);
            const qreal pw = QFontMetricsF(p.font()).horizontalAdvance(QStringLiteral("+"));
            x += kGap;
            p.drawText(QRectF(x, r.top(), pw, r.height()), Qt::AlignCenter, QStringLiteral("+"));
            x += pw + kGap;
        }
        const qreal cw = capWidth(m_keys[i]);
        const QRectF cap(x, capTop, cw, kCapH);
        // Touche de clavier : dessus clair, tranche plus sombre dessous.
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 30));
        p.drawRoundedRect(cap.translated(0, 3), 8, 8);
        QLinearGradient top(cap.topLeft(), cap.bottomLeft());
        top.setColorAt(0, QColor(255, 255, 255, 64));
        top.setColorAt(1, QColor(255, 255, 255, 36));
        p.setBrush(top);
        p.setPen(QPen(QColor(255, 255, 255, 90), 1));
        p.drawRoundedRect(cap, 8, 8);
        p.setFont(capFont());
        p.setPen(Qt::white);
        p.drawText(cap, Qt::AlignCenter, m_keys[i]);
        x += cw;
    }
}
