#pragma once

#include <QElapsedTimer>
#include <QWidget>

class QTimer;

// Ouverture de Hoshi : l'étoile naît dans la nuit, son orbite se trace et s'allume des couleurs des
// consoles, le nom apparaît lettre par lettre, puis le ciel s'ouvre sur l'application.
// Un clic ou une touche la passe.
class IntroOverlay : public QWidget {
    Q_OBJECT
public:
    explicit IntroOverlay(QWidget* parent);
    void start();

signals:
    void finished();

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override { skip(); }
    void keyPressEvent(QKeyEvent*) override { skip(); }

private:
    void skip();
    qreal t() const; // millisecondes écoulées (accélérées après un « passer »)
    QElapsedTimer m_clock;
    QTimer* m_timer;
    qint64 m_skipAt = -1;
    struct Spark {
        QPointF pos; // 0..1
        qreal size, delay;
    };
    QVector<Spark> m_sparks;
};
