#pragma once

#include <QHash>
#include <QObject>
#include <QStringList>
#include <QVector>

#include "HardwareInfo.h"

// Vérificateur de Hoshi pour les jeux PC : il lit les exigences minimales et recommandées publiées sur la
// page Steam du jeu, puis les compare composant par composant à ce PC (processeur, mémoire, carte
// graphique, mémoire vidéo, DirectX, espace disque).
class PcChecker : public QObject {
    Q_OBJECT
public:
    struct Spec {
        QString cpu, gpu, ram, storage, directx, os; // textes de la page
        double cpuScore = 0;   // indice de performance estimé (0 = inconnu)
        int gpuTier = 0;       // 1 à 5 (0 = inconnu)
        double vramGb = 0, ramGb = 0, storageGb = 0;
        int dx = 0;
        bool valid = false;
    };
    struct Line {
        QString component;  // « Processeur », « Mémoire »…
        QString minText, recText, mine;
        int minOk = -1, recOk = -1; // 1 oui, 0 non, -1 inconnu
    };
    struct Result {
        int appId = 0;
        QString name, image;
        Spec min, rec;
        QVector<Line> lines;
        HardwareInfo::Verdict verdict = HardwareInfo::Unknown;
        QString error;
    };
    struct Match {
        int appId;
        QString name;
    };

    static PcChecker& instance();
    void search(const QString& query);
    void check(int appId);
    // Jeux PC de la bibliothèque : verdict d'après le titre (recherche Steam, gardé en mémoire).
    HardwareInfo::Verdict verdictForTitle(const QString& title);

    static double cpuScore(const QString& name);
    static Spec parse(const QString& html);
    Result compare(const Result& r) const;

signals:
    void searchFinished(const QVector<PcChecker::Match>& matches, const QString& error);
    void checkFinished(const PcChecker::Result& result);
    void titleVerdictReady(const QString& title);

private:
    PcChecker() = default;
    QHash<QString, int> m_titleVerdicts; // titre normalisé → verdict (-1 en cours, -2 introuvable)
};
