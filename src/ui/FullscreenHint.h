#pragma once

#include <QStringList>
#include <QWidget>

class QPropertyAnimation;
class QTimer;

// Bulle affichée par-dessus le jeu qui démarre en plein écran : « Pour quitter le plein écran  [F11] ».
// Elle ne prend ni le clavier ni la souris, et disparaît d'elle-même après quelques secondes.
class FullscreenHint : public QWidget {
    Q_OBJECT
public:
    FullscreenHint();
    // key : « F11 », « Alt+Entrée »… ; la bulle apparaît après delayMs (le temps que le jeu s'ouvre).
    void showKey(const QString& key, int delayMs = 1800, int durationMs = 7000);
    void dismiss();

protected:
    void paintEvent(QPaintEvent*) override;

private:
    void appear();
    void fadeOut();
    QStringList m_keys;
    QString m_label;
    int m_duration = 7000;
    QTimer* m_delay;
    QTimer* m_life;
    QPropertyAnimation* m_fade;
};
