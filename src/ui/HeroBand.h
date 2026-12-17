#pragma once

#include <QAbstractButton>
#include <QImage>
#include <QPixmap>
#include <QWidget>

class QToolButton;
class QVariantAnimation;
class Library;
struct Game;

// Bouton « Jouer » de Hoshi : un astre rond en dégradé d'aurore, qui s'illumine au survol.
class PlayOrb : public QAbstractButton {
    Q_OBJECT
public:
    explicit PlayOrb(QWidget* parent = nullptr);
    QSize sizeHint() const override { return {64, 64}; }

protected:
    void paintEvent(QPaintEvent*) override;
    void enterEvent(QEnterEvent*) override;
    void leaveEvent(QEvent*) override;

private:
    qreal m_glow = 0;
    QVariantAnimation* m_anim;
};

// Affiche du jeu mis en avant, en haut de la bibliothèque, posée sur le fond de la fenêtre (qui reprend
// son image floutée) : la jaquette en grand à gauche avec son reflet, le titre et l'astre « Jouer » à côté.
// Sur l'accueil, c'est le dernier jeu lancé (« Reprendre ») ; dans la bibliothèque, le jeu sélectionné.
class HeroBand : public QWidget {
    Q_OBJECT
public:
    explicit HeroBand(Library* lib, QWidget* parent = nullptr);
    // Accueil : choisit le jeu le plus récemment joué ; renvoie false s'il n'y en a aucun.
    bool showResume();
    // Bibliothèque : montre ce jeu (vide : rien à montrer).
    bool showGame(const QString& path);
    QString path() const { return m_path; }
    QString image() const; // image à flouter pour le fond de la fenêtre
    void setRunning(bool running);
    void setDetailsShown(bool on);
    void syncState(); // favori, fichier manquant… après une modification du jeu
    void refreshContent(); // avis « Ton PC », FPS… : redessine le contenu gardé en cache

signals:
    void playRequested(const QString& path);
    void selectRequested(const QString& path);
    void favoriteRequested(const QString& path);
    void detailsRequested(bool show);
    void stopRequested();

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;
    void resizeEvent(QResizeEvent*) override;

private:
    void layoutButtons();
    void render(class QPainter& p); // tout le contenu, dessiné une fois dans m_cache
    QRectF coverRect() const;
    QRectF playLabelRect() const;
    Library* m_lib;
    QString m_path;
    bool m_resume = false;
    bool m_running = false;
    qreal m_textLeft = 0;
    // Contenu dessiné une fois (jaquette, reflet, titre, pastilles) : l'animation du bouton « Jouer » et
    // le fondu du fond ne font que recopier cette image.
    QPixmap m_cache;
    bool m_cacheWaitsArt = false; // jaquette pas encore chargée au moment du dessin
    PlayOrb* m_play;
    QToolButton* m_fav;
    QToolButton* m_details;
    QToolButton* m_stop;
};
