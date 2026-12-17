#include "Backdrop.h"

#include "Theme.h"

#include <QFutureWatcher>
#include <QImageReader>
#include <QLinearGradient>
#include <QPainter>
#include <QPaintEvent>
#include <QPointer>
#include <QRadialGradient>
#include <QRandomGenerator>
#include <QTimer>
#include <QVariantAnimation>
#include <QtConcurrent/QtConcurrentRun>

namespace {

// Flou de boîte séparable, trois passes (proche d'un flou gaussien), sur une petite image.
void boxBlur(QImage& img, int radius) {
    if (img.isNull() || radius < 1)
        return;
    img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const int w = img.width(), h = img.height();
    QVector<QRgb> line(qMax(w, h));
    for (int pass = 0; pass < 3; ++pass) {
        for (int y = 0; y < h; ++y) { // horizontal
            auto* row = reinterpret_cast<QRgb*>(img.scanLine(y));
            std::copy(row, row + w, line.begin());
            for (int x = 0; x < w; ++x) {
                int r = 0, g = 0, b = 0, a = 0, n = 0;
                for (int k = qMax(0, x - radius); k <= qMin(w - 1, x + radius); ++k, ++n) {
                    r += qRed(line[k]); g += qGreen(line[k]); b += qBlue(line[k]); a += qAlpha(line[k]);
                }
                row[x] = qRgba(r / n, g / n, b / n, a / n);
            }
        }
        for (int x = 0; x < w; ++x) { // vertical
            for (int y = 0; y < h; ++y)
                line[y] = reinterpret_cast<const QRgb*>(img.constScanLine(y))[x];
            for (int y = 0; y < h; ++y) {
                int r = 0, g = 0, b = 0, a = 0, n = 0;
                for (int k = qMax(0, y - radius); k <= qMin(h - 1, y + radius); ++k, ++n) {
                    r += qRed(line[k]); g += qGreen(line[k]); b += qBlue(line[k]); a += qAlpha(line[k]);
                }
                reinterpret_cast<QRgb*>(img.scanLine(y))[x] = qRgba(r / n, g / n, b / n, a / n);
            }
        }
    }
}

QImage blurredArt(const QString& file) {
    QImageReader r(file);
    r.setAutoTransform(true);
    const QSize full = r.size();
    if (full.isValid()) // décodage directement en petit : rapide, même pour une grande jaquette
        r.setScaledSize(full.scaled(QSize(72, 72), Qt::KeepAspectRatioByExpanding));
    QImage img = r.read();
    if (img.isNull())
        return img;
    if (img.width() > 96 || img.height() > 96)
        img = img.scaled(72, 72, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    boxBlur(img, 3);
    return img;
}


// Champ d'étoiles (transparent) : le même ciel à chaque lancement.
QImage makeStars(const QSize& px, qreal dpr) {
    QImage img(px, QImage::Format_ARGB32_Premultiplied);
    img.setDevicePixelRatio(dpr);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    QRandomGenerator rng(1977);
    const int w = qRound(px.width() / dpr), h = qRound(px.height() / dpr);
    const int count = w * h / 4200;
    for (int i = 0; i < count; ++i) {
        const qreal x = rng.bounded(qMax(1, w)), y = rng.bounded(qMax(1, h));
        const qreal depth = 1.0 - 0.55 * (y / qMax(1, h)); // un peu plus dense et vif en haut
        const qreal r = 0.45 + rng.bounded(1.0) * rng.bounded(1.0) * 1.1;
        const int a = int((35 + rng.bounded(150)) * depth);
        const bool warm = rng.bounded(5) == 0;
        p.setBrush(warm ? QColor(255, 226, 170, a) : QColor(214, 222, 255, a));
        p.drawEllipse(QPointF(x, y), r, r);
    }
    // Quelques étoiles plus brillantes, à quatre branches, comme dans le logo.
    const int bright = qMax(3, w * h / 110000);
    for (int i = 0; i < bright; ++i) {
        const QPointF c(rng.bounded(qMax(1, w)), rng.bounded(qMax(1.0, h * 0.75)));
        const qreal r = 3.0 + rng.bounded(3.5);
        QRadialGradient glow(c, r * 3.2);
        glow.setColorAt(0, QColor(255, 236, 190, 70));
        glow.setColorAt(1, QColor(255, 236, 190, 0));
        p.setBrush(glow);
        p.drawEllipse(c, r * 3.2, r * 3.2);
        p.setBrush(QColor(255, 244, 214, 150 + int(rng.bounded(80))));
        p.drawPath(Theme::starPath(c, r, 0.5));
    }
    return img;
}

// Ciel, nébuleuse et étoiles : tout ce qui ne dépend pas du jeu ni de la console.
QImage makeBase(const QSize& px, qreal dpr, const QImage& stars) {
    QImage img(px, QImage::Format_RGB32);
    img.setDevicePixelRatio(dpr);
    QPainter p(&img);
    const qreal w = px.width() / dpr, h = px.height() / dpr;
    const QRectF all(0, 0, w, h);
    // Ciel : un peu plus clair en haut, nuit profonde en bas.
    QLinearGradient sky(0, 0, 0, h);
    sky.setColorAt(0, QColor(0x17, 0x10, 0x36));
    sky.setColorAt(0.55, Theme::Color::bg);
    sky.setColorAt(1, QColor(0x06, 0x05, 0x10));
    p.fillRect(all, sky);
    // Nébuleuse : de grands nuages de couleur, très doux (aurore violette, cyan, une touche de rose).
    auto cloud = [&](QPointF c, qreal r, QColor col, int alpha) {
        QRadialGradient g(c, r);
        col.setAlpha(alpha);
        g.setColorAt(0, col);
        col.setAlpha(alpha / 3);
        g.setColorAt(0.5, col);
        col.setAlpha(0);
        g.setColorAt(1, col);
        p.fillRect(QRectF(c.x() - r, c.y() - r, 2 * r, 2 * r).intersected(all), g);
    };
    const qreal big = qMax(w, h);
    cloud(QPointF(w * 0.88, h * 0.10), big * 0.55, QColor(0x7B, 0x4D, 0xFF), 46);
    cloud(QPointF(w * 0.12, h * 0.98), big * 0.60, QColor(0x2F, 0xC8, 0xFF), 26);
    cloud(QPointF(w * 0.58, h * 0.62), big * 0.38, QColor(0xFF, 0x5F, 0xB0), 14);
    p.drawImage(QPointF(0, 0), stars);
    return img;
}

struct SceneIn {
    QSize px;
    qreal dpr = 1;
    QColor accent;
    QString file;
    QString blurredFor;
    QImage blur, base, stars;
};
struct SceneOut {
    QImage scene, base, stars, blur;
    QString blurredFor;
};

// Composition complète, hors du fil de l'interface.
SceneOut buildScene(SceneIn in) {
    SceneOut out;
    if (in.stars.size() != in.px)
        in.stars = makeStars(in.px, in.dpr);
    if (in.base.size() != in.px)
        in.base = makeBase(in.px, in.dpr, in.stars);
    if (in.file.isEmpty()) {
        in.blur = QImage();
        in.blurredFor.clear();
    } else if (in.file != in.blurredFor) {
        in.blur = blurredArt(in.file);
        in.blurredFor = in.file;
    }
    QImage img = in.base.copy();
    img.setDevicePixelRatio(in.dpr);
    {
        QPainter p(&img);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const qreal w = in.px.width() / in.dpr, h = in.px.height() / in.dpr;
        // Lueur de la console ouverte, depuis le coin haut gauche.
        {
            const QPointF c(w * 0.10, -h * 0.12);
            const qreal r = qMax(w, h) * 0.75;
            QRadialGradient g(c, r);
            QColor col = in.accent;
            col.setAlpha(52);
            g.setColorAt(0, col);
            col.setAlpha(14);
            g.setColorAt(0.55, col);
            col.setAlpha(0);
            g.setColorAt(1, col);
            p.fillRect(QRectF(0, 0, qMin(w, c.x() + r), qMin(h, c.y() + r)), g);
        }
        // Image du jeu, floutée, en haut. Composée à part, en petit (elle est floue de toute façon), puis
        // agrandie : elle s'efface vers le bas sans limite visible avec le ciel.
        if (!in.blur.isNull()) {
            const qreal artH = qMin(h, qMax(460.0, h * 0.70));
            const qreal k = 0.33;
            QImage layer(QSize(qMax(1, qRound(w * k)), qMax(1, qRound(artH * k))), QImage::Format_ARGB32_Premultiplied);
            layer.fill(Qt::transparent);
            {
                QPainter lp(&layer);
                lp.setRenderHint(QPainter::SmoothPixmapTransform);
                lp.scale(layer.width() / w, layer.height() / artH);
                const QRectF art(0, 0, w, artH);
                const QSizeF s = QSizeF(in.blur.size()).scaled(art.size(), Qt::KeepAspectRatioByExpanding);
                // Cadrage sur le haut de l'image (le titre et le héros de la jaquette y sont souvent).
                lp.drawImage(QRectF(art.center().x() - s.width() / 2, art.top() - (s.height() - art.height()) * 0.25, s.width(), s.height()), in.blur);
                // Plus sombre à gauche, là où s'écrit le titre.
                QColor night = Theme::Color::bg;
                QLinearGradient side(0, 0, w, 0);
                night.setAlpha(200);
                side.setColorAt(0, night);
                night.setAlpha(120);
                side.setColorAt(0.45, night);
                night.setAlpha(40);
                side.setColorAt(1, night);
                lp.fillRect(art, side);
                // Fondu vers le bas, en courbe douce.
                lp.setCompositionMode(QPainter::CompositionMode_DestinationIn);
                QLinearGradient down(0, 0, 0, artH);
                down.setColorAt(0, QColor(0, 0, 0, 200));
                down.setColorAt(0.35, QColor(0, 0, 0, 170));
                down.setColorAt(0.7, QColor(0, 0, 0, 60));
                down.setColorAt(1, QColor(0, 0, 0, 0));
                lp.fillRect(art, down);
            }
            p.drawImage(QRectF(0, 0, w, artH), layer);
            // Les étoiles restent visibles par-dessus l'image, plus discrètes.
            p.setOpacity(0.45);
            p.drawImage(QRectF(0, 0, w, artH), in.stars, QRectF(0, 0, w * in.dpr, artH * in.dpr));
            p.setOpacity(1.0);
        }
    }
    out.scene = img;
    out.base = in.base;
    out.stars = in.stars;
    out.blur = in.blur;
    out.blurredFor = in.blurredFor;
    return out;
}

} // namespace

Backdrop::Backdrop(QWidget* parent) : QWidget(parent), m_accent(Theme::Color::gold) {
    setAttribute(Qt::WA_OpaquePaintEvent);
    // Défilement au clavier : on attend que la sélection se pose avant de recomposer le fond.
    m_debounce = new QTimer(this);
    m_debounce->setSingleShot(true);
    m_debounce->setInterval(320);
    connect(m_debounce, &QTimer::timeout, this, [this] { compose(true); });
    m_resizeTimer = new QTimer(this);
    m_resizeTimer->setSingleShot(true);
    m_resizeTimer->setInterval(150);
    connect(m_resizeTimer, &QTimer::timeout, this, [this] { compose(false); });
    // Fondu en six étapes (240 ms) : assez pour l'œil, sans occuper l'interface à chaque image.
    m_fadeTimer = new QTimer(this);
    m_fadeTimer->setInterval(40);
    connect(m_fadeTimer, &QTimer::timeout, this, [this] {
        ++m_fadeStep;
        const qreal t = qMin(1.0, m_fadeStep / 6.0);
        m_fade = t * t * (3 - 2 * t);
        if (m_fadeStep >= 6) {
            m_fadeTimer->stop();
            m_previous = QPixmap();
            m_fade = 1.0;
        }
        update();
    });
}

void Backdrop::setScene(const QString& image, const QColor& accent) {
    if (image == m_image && accent == m_accent)
        return;
    m_image = image;
    m_accent = accent;
    m_debounce->start();
}

void Backdrop::compose(bool animate) {
    if (width() <= 0 || height() <= 0)
        return;
    const int gen = ++m_generation;
    SceneIn in;
    in.dpr = devicePixelRatioF();
    in.px = (QSizeF(size()) * in.dpr).toSize();
    in.accent = m_accent;
    in.file = m_image;
    in.blurredFor = m_blurredFor;
    in.blur = m_blur;
    in.base = m_base;
    in.stars = m_stars;
    auto apply = [this](const SceneOut& out, bool animate) {
        m_base = out.base;
        m_stars = out.stars;
        m_blur = out.blur;
        m_blurredFor = out.blurredFor;
        present(QPixmap::fromImage(out.scene), animate);
    };
    if (m_current.isNull()) { // tout premier affichage : pas d'attente sur un fond uni
        apply(buildScene(in), false);
        return;
    }
    auto* watcher = new QFutureWatcher<SceneOut>(this);
    connect(watcher, &QFutureWatcher<SceneOut>::finished, this, [this, watcher, gen, animate, apply] {
        watcher->deleteLater();
        if (gen != m_generation)
            return; // un autre jeu a été choisi entre-temps
        apply(watcher->result(), animate);
    });
    watcher->setFuture(QtConcurrent::run(buildScene, in));
}

void Backdrop::present(const QPixmap& pm, bool animate) {
    const bool canFade = animate && !m_current.isNull() && m_current.size() == pm.size() && isVisible() && !window()->isMinimized();
    if (canFade) {
        m_previous = m_fadeTimer->isActive() ? m_previous : m_current;
        m_current = pm;
        m_fadeStep = 0;
        m_fade = 0.0;
        m_fadeTimer->start();
    } else {
        m_fadeTimer->stop();
        m_current = pm;
        m_previous = QPixmap();
        m_fade = 1.0;
        update();
    }
}

void Backdrop::resizeEvent(QResizeEvent*) {
    if (m_current.isNull())
        compose(false);
    else
        m_resizeTimer->start(); // pendant le redimensionnement, l'ancienne image est étirée
}

void Backdrop::paintEvent(QPaintEvent* e) {
    QPainter p(this);
    if (m_current.isNull()) {
        p.fillRect(e->rect(), Theme::Color::bg);
        return;
    }
    const bool exact = m_current.size() == (QSizeF(size()) * devicePixelRatioF()).toSize();
    auto draw = [&](const QPixmap& pm) {
        if (exact)
            p.drawPixmap(e->rect(), pm, QRectF(QPointF(e->rect().topLeft()) * pm.devicePixelRatio(), QSizeF(e->rect().size()) * pm.devicePixelRatio()));
        else
            p.drawPixmap(rect(), pm);
    };
    if (!m_previous.isNull() && m_fade < 1.0) {
        draw(m_previous);
        p.setOpacity(m_fade);
    }
    draw(m_current);
}
