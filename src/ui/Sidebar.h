#pragma once

#include <QListWidget>

class Library;

// Barre des catégories, en haut de la bibliothèque : une pastille par catégorie (tous, favoris,
// récents, contenus additionnels) puis une par console, à sa couleur. L'accueil (« __home ») est
// une catégorie cachée : on y va par l'onglet Accueil de la barre du haut.
class Sidebar : public QListWidget {
    Q_OBJECT
public:
    explicit Sidebar(Library* lib, QWidget* parent = nullptr);

    void rebuild();          // recrée les pastilles (registre modifié)
    void refreshCounts();    // met à jour les compteurs
    QString currentCategory() const;
    void selectCategory(const QString& id);
    void step(int delta);    // catégorie précédente / suivante (manette), sans passer par l'accueil

    QSize sizeHint() const override;

signals:
    void categoryChanged(const QString& id);

protected:
    void wheelEvent(QWheelEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;

private slots:
    void fitHeight();

private:
    Library* m_lib;
};
