#pragma once

#include <QWidget>

class Library;
class QLabel;
class QPushButton;
class GaugeCard;
class RequirementsTable;
class BoostPanel;

// « Mon PC » : les composants de l'ordinateur, et pour chaque console s'il la fait tourner
// (minimum et recommandé). Pour les jeux PC : Can You Run It et 7-Zip, sur leurs sites officiels.
class SystemPage : public QWidget {
    Q_OBJECT
public:
    explicit SystemPage(Library* lib, QWidget* parent = nullptr);
    void activate(); // à l'ouverture : lance l'analyse si elle n'a pas encore eu lieu

signals:
    void message(const QString& text, bool error);

private:
    void refresh();
    Library* m_lib;
    QLabel* m_summary;
    QPushButton* m_rescan;
    GaugeCard* m_cpu;
    GaugeCard* m_ram;
    GaugeCard* m_gpu;
    GaugeCard* m_api;
    RequirementsTable* m_table;
    BoostPanel* m_boost;
    QLabel* m_zipStatus;
    QPushButton* m_zipButton;
};
