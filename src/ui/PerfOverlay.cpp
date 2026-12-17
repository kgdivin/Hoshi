#include "PerfOverlay.h"

#include "../core/FpsMonitor.h"
#include "../core/HardwareInfo.h"
#include "../core/Lang.h"
#include "Theme.h"

#include <QGuiApplication>
#include <QLinearGradient>
#include <QPainter>
#include <QScreen>
#include <QFutureWatcher>
#include <QTimer>
#include <QtConcurrent/QtConcurrentRun>

PerfOverlay::PerfOverlay(QWidget* parent) : QWidget(parent, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint |
                                                                 Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus) {
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setFixedSize(272, 226);
    m_timer = new QTimer(this);
    m_timer->setInterval(1000);
    connect(m_timer, &QTimer::timeout, this, &PerfOverlay::tick);
}

void PerfOverlay::start(qint64 pid, const QString& title) {
    m_pid = pid;
    m_title = title;
    m_clock.start();
    ++m_session;
    m_s = GameBoost::Sample();
    tick(); // première mesure : référence pour le processeur
    place();
    show();
    m_timer->start();
}

void PerfOverlay::stop() {
    m_pid = 0;
    ++m_session;
    m_timer->stop();
    hide();
}

void PerfOverlay::toggle() {
    if (!m_pid)
        return;
    setVisible(!isVisible());
}

void PerfOverlay::place() {
    const QScreen* screen = QGuiApplication::primaryScreen();
    if (!screen)
        return;
    const QRect a = screen->geometry();
    const int c = GameBoost::overlayCorner(), m = 18;
    const int x = (c == 0 || c == 2) ? a.left() + m : a.right() - width() - m;
    const int y = (c == 0 || c == 1) ? a.top() + m : a.bottom() - height() - m;
    move(x, y);
}

void PerfOverlay::tick() {
    // Processeur, carte graphique, températures : mesurés hors du fil de l'interface, pour que Hoshi
    // reste fluide même quand Windows met du temps à répondre.
    if (m_sampling || !m_pid)
        return;
    m_sampling = true;
    const qint64 pid = m_pid;
    const int session = m_session;
    auto* w = new QFutureWatcher<GameBoost::Sample>(this);
    connect(w, &QFutureWatcher<GameBoost::Sample>::finished, this, [this, w, session] {
        const GameBoost::Sample s = w->result();
        w->deleteLater();
        m_sampling = false;
        if (session != m_session)
            return;
        m_s = s;
        FpsMonitor::instance().feedTitleFps(m_s.fps); // sans PresentMon : FPS du titre de la fenêtre
        if (isVisible())
            update();
    });
    w->setFuture(QtConcurrent::run([pid] { return GameBoost::sample(pid); }));
}

void PerfOverlay::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
    p.setPen(QPen(QColor(255, 255, 255, 34), 1));
    p.setBrush(QColor(12, 9, 28, 218));
    p.drawRoundedRect(r, 16, 16);
    const qreal left = r.left() + 16, w = r.width() - 32;
    const FpsMonitor::Stats st = FpsMonitor::instance().stats();
    const QString dash = QStringLiteral("–");
    auto num = [&](double v) { return v > 0 ? QString::number(qRound(v)) : dash; };

    // FPS en grand, avec la couleur de l'aurore ; temps de jeu à droite.
    QLinearGradient ink(r.topLeft(), QPointF(r.left() + 140, r.top()));
    ink.setColorAt(0, Theme::Color::aurora1.lighter(135));
    ink.setColorAt(1, Theme::Color::aurora2);
    p.setPen(QPen(QBrush(ink), 1));
    p.setFont(Theme::font(38, QFont::ExtraBold, true));
    const QString fps = num(st.current);
    p.drawText(QRectF(left, r.top() + 8, w, 42), Qt::AlignLeft | Qt::AlignVCenter, fps);
    const qreal fw = QFontMetricsF(p.font()).horizontalAdvance(fps);
    p.setPen(Theme::Color::muted);
    p.setFont(Theme::font(13, QFont::Bold));
    p.drawText(QRectF(left + fw + 6, r.top() + 24, 40, 20), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("FPS"));
    const qint64 secs = m_clock.isValid() ? m_clock.elapsed() / 1000 : 0;
    p.setPen(Theme::Color::faint);
    p.setFont(Theme::font(12, QFont::DemiBold));
    p.drawText(QRectF(left, r.top() + 12, w, 18), Qt::AlignRight | Qt::AlignVCenter,
               QStringLiteral("%1:%2:%3").arg(secs / 3600).arg((secs % 3600) / 60, 2, 10, QLatin1Char('0')).arg(secs % 60, 2, 10, QLatin1Char('0')));
    p.drawText(QRectF(left, r.top() + 30, w, 18), Qt::AlignRight | Qt::AlignVCenter,
               st.universal ? tr("tous les jeux") : st.current > 0 ? tr("titre de l'émulateur") : tr("FPS : voir Mon PC"));

    // Min, moyenne, max et 1 % bas de la partie.
    const qreal sy = r.top() + 54;
    const QStringList labels{tr("MIN"), tr("MOY"), tr("MAX"), tr("1 %")};
    const QStringList values{num(st.min), num(st.avg), num(st.max), num(st.low1)};
    const qreal cw = w / 4;
    for (int i = 0; i < 4; ++i) {
        p.setPen(Theme::Color::faint);
        p.setFont(Theme::font(10, QFont::Bold));
        p.drawText(QRectF(left + i * cw, sy, cw, 14), Qt::AlignLeft | Qt::AlignVCenter, labels[i]);
        p.setPen(Theme::Color::text);
        p.setFont(Theme::font(15, QFont::Bold));
        p.drawText(QRectF(left + i * cw, sy + 13, cw, 20), Qt::AlignLeft | Qt::AlignVCenter, values[i]);
    }
    p.setPen(QPen(QColor(255, 255, 255, 22), 1));
    p.drawLine(QPointF(left, sy + 40), QPointF(left + w, sy + 40));

    // Jauges : processeur et carte graphique (avec leur température), mémoire, mémoire vidéo.
    auto temp = [](double c) { return c > 0 ? QStringLiteral("%1 °C").arg(qRound(c)) : QString(); };
    auto tempColor = [](double c) { return c >= 88 ? Theme::Color::danger : c >= 78 ? Theme::Color::gold : Theme::Color::muted; };
    auto row = [&](qreal y, const QString& label, double ratio, const QString& value, double tempC) {
        p.setPen(Theme::Color::muted);
        p.setFont(Theme::font(12, QFont::Bold));
        p.drawText(QRectF(left, y, 44, 18), Qt::AlignLeft | Qt::AlignVCenter, label);
        const QRectF bar(left + 46, y + 7, w - 46 - 112, 5);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 26));
        p.drawRoundedRect(bar, 2.5, 2.5);
        if (ratio > 0) {
            QLinearGradient g(bar.topLeft(), bar.topRight());
            g.setColorAt(0, Theme::Color::aurora1);
            g.setColorAt(1, ratio > 0.92 ? Theme::Color::danger : Theme::Color::aurora2);
            p.setBrush(g);
            p.drawRoundedRect(QRectF(bar.left(), bar.top(), bar.width() * qMin(1.0, ratio), bar.height()), 2.5, 2.5);
        }
        p.setPen(Theme::Color::text);
        p.drawText(QRectF(bar.right() + 8, y, 54, 18), Qt::AlignRight | Qt::AlignVCenter, value);
        if (tempC > 0) {
            p.setPen(tempColor(tempC));
            p.drawText(QRectF(left, y, w, 18), Qt::AlignRight | Qt::AlignVCenter, temp(tempC));
        }
    };
    qreal y = sy + 50;
    row(y, tr("CPU"), m_s.cpu / 100.0, m_s.cpu >= 0 ? QStringLiteral("%1 %").arg(qRound(m_s.cpu)) : dash, m_s.cpuTemp);
    y += 24;
    row(y, tr("GPU"), m_s.gpu / 100.0, m_s.gpu >= 0 ? QStringLiteral("%1 %").arg(qRound(m_s.gpu)) : dash, m_s.gpuTemp);
    y += 24;
    row(y, tr("RAM"), m_s.ramTotalGb > 0 ? m_s.ramUsedGb / m_s.ramTotalGb : 0,
        m_s.ramUsedGb >= 0 ? tr("%1 Go").arg(Lang::locale().toString(m_s.ramUsedGb, 'f', 1)) : dash, -1);
    y += 24;
    const double vramTotal = HardwareInfo::instance().spec().vramGb();
    row(y, tr("VRAM"), vramTotal > 0 && m_s.vramUsedGb > 0 ? m_s.vramUsedGb / vramTotal : 0,
        m_s.vramUsedGb >= 0 ? tr("%1 Go").arg(Lang::locale().toString(m_s.vramUsedGb, 'f', 1)) : dash, -1);

    // Jeu en cours, en bas, en petit.
    p.setPen(Theme::Color::faint);
    p.setFont(Theme::font(11, QFont::DemiBold));
    p.drawText(QRectF(left, r.bottom() - 22, w, 16), Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(p.font()).elidedText(m_title, Qt::ElideRight, int(w)));
}
