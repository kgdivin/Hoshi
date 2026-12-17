#pragma once

#include <QHash>
#include <QImage>
#include <QObject>
#include <QPixmap>
#include <QSet>
#include <QSize>
#include <QStyledItemDelegate>

// Chargement asynchrone et cache des images (jaquettes, icônes).
class ImageCache : public QObject {
    Q_OBJECT
public:
    static ImageCache& instance();
    // Renvoie l'image redimensionnée si elle est en cache, sinon lance son chargement.
    QPixmap get(const QString& file, const QSize& box, qreal dpr, bool pixelArt);
    // Comme get(), mais décide dans le fil de chargement si l'image est du pixel art (icône ≤ 48 px,
    // agrandie sans lissage) : aucune lecture de fichier pendant le dessin.
    QPixmap getAuto(const QString& file, const QSize& box, qreal dpr);
    void invalidate(const QString& file);
    bool failed(const QString& file) const { return m_failed.contains(file); }

signals:
    void loaded(); // regroupé : au plus un signal par image affichée (≈ 60 par seconde)

private:
    ImageCache();
    QPixmap fetch(const QString& file, const QSize& box, qreal dpr, int mode);
    QString key(const QString& file, const QSize& box, qreal dpr) const;
    class QTimer* m_notify = nullptr;
    QSet<QString> m_pending;
    QSet<QString> m_failed;
    QHash<QString, qint64> m_stamp;
};

// Dessine une carte de jeu : la jaquette (ou une étiquette générée) remplit la carte, le titre et la
// console sont posés dessus ; la carte choisie s'entoure d'un anneau d'aurore.
class GameDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    explicit GameDelegate(QObject* parent = nullptr);

    void setCardWidth(int w) { m_cardWidth = w; }
    int cardWidth() const { return m_cardWidth; }
    QSize cardSize() const;
    static constexpr int kSpacing = 24;
    void setShowSystem(bool on) { m_showSystem = on; }
    void setRunningPath(const QString& p) { m_running = p; }
    // Animation de survol : la carte sous la souris se soulève, celle qu'on quitte redescend.
    void attach(class QAbstractItemView* view);
    bool eventFilter(QObject* obj, QEvent* e) override;

    void paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& idx) const override;
    QSize sizeHint(const QStyleOptionViewItem& opt, const QModelIndex& idx) const override;

    // Étiquette générée quand aucune jaquette n'est disponible (réutilisée par le panneau de détails).
    static void paintLabel(QPainter* p, const QRectF& r, const QString& systemId, const QString& title,
                           const QPixmap& icon, bool large);

    // Jaquette aux coins arrondis, prête à poser : l'image remplit la carte, ou l'étiquette générée
    // (avec l'icône du jeu) tant qu'elle n'est pas chargée ou s'il n'y en a pas. Gardée en cache : la
    // dessiner revient à copier une image, au lieu de refaire découpe, mise à l'échelle et dégradés.
    static QPixmap coverArt(const QString& coverFile, const QString& iconFile, const QString& systemId, const QString& title,
                            const QSizeF& size, qreal dpr, qreal radius, bool* pending = nullptr);

private:
    void hoverIndex(const QModelIndex& idx);
    QPixmap cardPixmap(const QModelIndex& idx, const QSizeF& size, qreal dpr) const;
    qreal liftOf(const QModelIndex& idx) const;
    class QAbstractItemView* m_view = nullptr;
    class QVariantAnimation* m_hoverAnim = nullptr;
    QPersistentModelIndex m_hover, m_leave;
    qreal m_hoverT = 0, m_leaveT = 0, m_leaveFrom = 0;
    int m_cardWidth = 170;
    bool m_showSystem = true;
    QString m_running;
};
