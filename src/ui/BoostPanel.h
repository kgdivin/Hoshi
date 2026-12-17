#pragma once

#include <QAbstractButton>
#include <QWidget>

class QVariantAnimation;

// Interrupteur rond, à l'aurore quand il est allumé.
class Switch : public QAbstractButton {
    Q_OBJECT
public:
    explicit Switch(QWidget* parent = nullptr);
    QSize sizeHint() const override { return {46, 26}; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    qreal m_pos = 0;
    QVariantAnimation* m_anim;
};

// « Réglages de jeu » : afficheur de performance, FPS, DLSS, FSR, HDR, carte graphique et processeur.
class BoostPanel : public QWidget {
    Q_OBJECT
public:
    explicit BoostPanel(QWidget* parent = nullptr);
    void refresh(); // état de Windows (HDR, Mode Jeu…) et carte graphique détectée

signals:
    void message(const QString& text, bool error);

private:
    QWidget* card(const QString& name, const QString& title);
    QWidget* buildAllGames();
    Switch* m_magpie = nullptr;
    Switch* m_lossless = nullptr;
    class QLabel* m_magpieStatus = nullptr;
    class QLabel* m_losslessStatus = nullptr;
    class QLabel* m_driverStatus = nullptr;
    class QLabel* m_driverHelp = nullptr;
    class QPushButton* m_magpieGet = nullptr;
    class QPushButton* m_losslessGet = nullptr;
    class QPushButton* m_driverButton = nullptr;
    class QPushButton* m_fpsButton = nullptr;
    class QLabel* m_fpsHelp = nullptr;
    QWidget* m_fpsAdminRow = nullptr;
    class QLabel* addRow(QWidget* card, const QString& title, const QString& help, QWidget* control);
    class QLabel* m_dlssHelp = nullptr;
    Switch* m_hdr = nullptr;
    Switch* m_autoHdr = nullptr;
    Switch* m_windowed = nullptr;
    Switch* m_gameMode = nullptr;
    QLabel* m_hdrHelp = nullptr;
};
