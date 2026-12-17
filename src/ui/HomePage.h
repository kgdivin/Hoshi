#pragma once

#include <QPixmap>
#include <QRegion>
#include <QVector>
#include <QWidget>

class Library;
class QVariantAnimation;

// Accueil : les jeux joués récemment, puis le ciel des consoles, de la NES (1983) à la Switch 2 (2025).
// Chaque console est une constellation à sa couleur : plus elle a de jeux, plus elle a d'étoiles.
class HomePage : public QWidget {
    Q_OBJECT
public:
    explicit HomePage(Library* lib, QWidget* parent = nullptr);

    void refresh(); // compteurs, temps de jeu, jeux récents
    void setSkipPath(const QString& path);
    void replayIntro(); // retrace la constellation (après l'ouverture de Hoshi) // jeu déjà montré en grand au-dessus (pas répété dans « récents »)

signals:
    void consoleChosen(const QString& systemId);
    void gameChosen(const QString& path);
    void addGamesRequested();

protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void leaveEvent(QEvent*) override;
    void keyPressEvent(QKeyEvent* e) override;
    void focusInEvent(QFocusEvent*) override { invalidate(rect()); }
    void focusOutEvent(QFocusEvent*) override { invalidate(rect()); }
    void showEvent(QShowEvent*) override;

private:
    enum Kind { Console, Cover, Link, Add };
    struct Tile {
        Kind kind = Console;
        QString id;    // console, chemin du jeu (Cover) ou catégorie (Link « Tout voir »)
        QRectF rect;   // zone cliquable
        QPointF star;  // centre de l'étoile (Console)
        int games = 0;
        qreal lift = 0; // 0 → 1 au survol
    };
    struct Section {
        QString title;
        qreal top = 0;
    };
    void layoutTiles();
    // Le contenu est dessiné dans m_cache ; seules les zones qui changent (survol, focus, ouverture) y
    // sont redessinées. Le fondu du fond de la fenêtre ne fait que recopier l'image.
    void invalidate(const QRegion& region);
    void renderContent(class QPainter& p, const QRect& dirty);
    int tileAt(const QPointF& pos) const;
    QRect tileBounds(int index) const; // zone à redessiner quand la tuile s'anime
    int neighbor(int from, int dx, int dy) const;
    void activate(int index);
    void setHover(int index);
    void paintSky(class QPainter& p) const;
    void paintStar(class QPainter& p, const Tile& t, bool focused) const;
    void paintCover(class QPainter& p, const Tile& t, bool focused) const;
    void paintLink(class QPainter& p, const Tile& t, bool focused) const;

    Library* m_lib;
    QVector<Tile> m_tiles;
    QString m_skip;
    QVector<Section> m_sections;
    QVector<QStringList> m_rows;     // jeux de chaque rangée (récents, favoris, ajoutés)
    QVector<QString> m_rowTitles;
    QVector<QString> m_rowLinks;
    qreal m_skyTop = 0, m_skyH = 0;
    int m_hover = -1;
    int m_pressed = -1;
    int m_focus = 0;
    qint64 m_playSeconds = 0;
    int m_totalGames = 0;
    QVariantAnimation* m_anim;
    QPixmap m_cache;
    QRegion m_cacheDirty;
    // Ouverture : la constellation se trace de gauche à droite (une seule fois par lancement).
    QVariantAnimation* m_intro = nullptr;
    qreal m_introT = 1.0;
    bool m_introPlayed = false;
    qreal starReveal(int index, int count) const;
};
