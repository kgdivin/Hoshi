#pragma once

#include <QElapsedTimer>
#include <QWidget>

#include "../core/GameBoost.h"

class QTimer;

// Afficheur de performance : une petite fenêtre de verre, toujours au premier plan et traversée par la
// souris, posée dans un coin de l'écran pendant la partie (FPS si l'émulateur le donne, processeur,
// carte graphique, mémoire, temps de jeu).
class PerfOverlay : public QWidget {
    Q_OBJECT
public:
    explicit PerfOverlay(QWidget* parent = nullptr);
    void start(qint64 pid, const QString& title);
    void stop();
    void toggle(); // raccourci pendant la partie
    bool active() const { return m_pid > 0; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    void place();
    void tick();
    qint64 m_pid = 0;
    QString m_title;
    GameBoost::Sample m_s;
    QElapsedTimer m_clock;
    QTimer* m_timer;
    bool m_sampling = false; // mesure en cours dans un fil de travail (PDH peut prendre du temps)
    int m_session = 0;       // une mesure d'une partie précédente est ignorée
};
