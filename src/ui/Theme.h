#pragma once

#include <QColor>
#include <QFont>
#include <QIcon>
#include <QPainterPath>
#include <QPixmap>
#include <QString>

class QApplication;

// Identité visuelle de Hoshi (« étoile » en japonais) : une nuit violette étoilée, une aurore violet-cyan
// pour la sélection, et l'or d'une étoile pour l'action principale. Chaque console garde sa couleur, comme une étoile de constellation.
namespace Theme {

namespace Color {
inline const QColor bg{0x0A, 0x08, 0x18};      // nuit violette
inline const QColor panel{0x15, 0x11, 0x2B};   // panneaux
inline const QColor raised{0x20, 0x1A, 0x3D};  // éléments en relief
inline const QColor line{0x2E, 0x27, 0x53};    // traits
inline const QColor text{0xF3, 0xF0, 0xFF};    // lumière d'étoile
inline const QColor muted{0xA8, 0xA2, 0xCC};
inline const QColor faint{0x6C, 0x66, 0x94};
inline const QColor gold{0xFF, 0xC8, 0x5C};    // l'étoile : bouton Jouer, « Tous les jeux »
inline const QColor pink{0xFF, 0x78, 0xB4};    // Favoris
inline const QColor teal{0x4F, 0xE3, 0xC8};    // Récents
inline const QColor lavender{0xA9, 0x8B, 0xFF}; // DLC et mises à jour
inline const QColor danger{0xFF, 0x5C, 0x72};
inline const QColor aurora1{0x9B, 0x6B, 0xFF};  // aurore : sélection, onglet actif (violet…
inline const QColor aurora2{0x4F, 0xD8, 0xFF};  // …vers cyan)
} // namespace Color

void apply(QApplication& app);

QString displayFamily(); // Unbounded (titres)
QString textFamily();    // Figtree (texte)
QFont font(int pixelSize, int weight = QFont::Normal, bool display = false);

// Couleur d'une catégorie (système ou catégorie spéciale).
QColor categoryColor(const QString& categoryId);
// Texte lisible (noir ou blanc) sur une couleur de fond.
QColor onColor(const QColor& c);

// Icônes vectorielles dessinées à la volée.
QIcon icon(const QString& name, const QColor& color = Color::text, int size = 20);
void paintIcon(class QPainter& p, const QString& name, const QRectF& r, const QColor& color);

// Logo : une étoile dorée à quatre branches, entourée d'une orbite où brillent les couleurs des consoles.
void paintLogo(class QPainter& p, const QRectF& r);
// Étoile à quatre branches (logo, tuiles des consoles).
QPainterPath starPath(const QPointF& c, qreal r, qreal k = 0.62);
QPixmap logoPixmap(int size, qreal dpr = 1.0);

// Style d'un bouton principal teinté par la couleur d'accent.
QString primaryButtonStyle(const QColor& accent, bool compact = false);
// Bouton « verre » : translucide sur le fond étoilé (barre du haut, projecteur).
QString ghostButtonStyle(int radius = 10);
// Carte « verre » : panneau translucide pour un widget nommé (#objectName).
QString glassCardStyle(const QString& objectName, int radius = 14);

} // namespace Theme
