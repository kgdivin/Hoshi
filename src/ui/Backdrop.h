#pragma once

#include <QColor>
#include <QImage>
#include <QPixmap>
#include <QWidget>

class QTimer;

// Fond de toute la fenêtre : un ciel de nuit étoilé, éclairé par l'image floutée du jeu mis en avant
// et par la couleur de la console ouverte. L'image change en fondu quand on passe d'un jeu à l'autre.
//
// Coût : tout le travail (flou, ciel, nébuleuse, étoiles, image du jeu) se fait hors du fil de
// l'interface, dans une image de la taille de la fenêtre. Le fil de l'interface ne fait que la poser ;
// le fondu se fait en quelques étapes seulement, parce que chaque étape redessine toute la fenêtre.
class Backdrop : public QWidget {
    Q_OBJECT
public:
    explicit Backdrop(QWidget* parent = nullptr);

    // Image floutée en haut de la fenêtre (vide : pas d'image), et couleur d'ambiance.
    // Les changements rapprochés (défilement au clavier) sont regroupés.
    void setScene(const QString& image, const QColor& accent);

protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;

private:
    void compose(bool animate);   // lance la composition en arrière-plan
    void present(const QPixmap& pm, bool animate);

    QString m_image;              // image demandée
    QColor m_accent;
    QImage m_base;                // ciel + nébuleuse + étoiles (refait seulement si la taille change)
    QImage m_stars;               // étoiles seules, reposées en transparence sur l'image du jeu
    QString m_blurredFor;
    QImage m_blur;                // jaquette floutée (petite)
    QPixmap m_current;            // image affichée
    QPixmap m_previous;           // image qui s'efface pendant le fondu
    qreal m_fade = 1.0;
    int m_fadeStep = 0;
    QTimer* m_debounce;
    QTimer* m_resizeTimer;
    QTimer* m_fadeTimer;
    int m_generation = 0;
};
