#pragma once

#include <QElapsedTimer>
#include <QFile>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QVector>

class QProcess;
class QTimer;

// Compteur de FPS pour tous les jeux (Windows) : PresentMon, l'outil officiel et open source d'Intel,
// lit les images présentées par n'importe quel jeu (DirectX, Vulkan, OpenGL) sans rien injecter.
// Hoshi le télécharge depuis sa page GitHub et lit ses mesures en direct.
//
// Windows réserve cette mesure aux administrateurs et au groupe « Utilisateurs du journal de performances ».
// Deux façons d'y avoir droit :
//   - une fois pour toutes : Hoshi ajoute la session au groupe (fenêtre d'autorisation de Windows, puis
//     fermer et rouvrir la session) ;
//   - à chaque partie : Hoshi lance PresentMon avec les droits d'administrateur (Windows demande à chaque fois).
// Sans l'un ou l'autre, Hoshi se rabat sur le FPS écrit dans le titre de l'émulateur.
class FpsMonitor : public QObject {
    Q_OBJECT
public:
    struct Stats {
        double current = -1;   // FPS de la dernière seconde
        double min = -1, max = -1;
        double avg = -1;       // moyenne de la partie
        double low1 = -1;      // « 1 % bas » : FPS des images les plus lentes
        int seconds = 0;       // secondes mesurées
        bool universal = false; // mesure PresentMon (sinon titre de la fenêtre)
    };

    // Droit de mesurer : accordé, accordé mais la session doit être rouverte, ou pas encore demandé.
    enum class Access { Granted, NeedsLogoff, Missing };

    static FpsMonitor& instance();

    void start(qint64 rootPid);
    void stop();
    Stats stats() const { return m_stats; }
    // FPS lu ailleurs (titre de la fenêtre) quand PresentMon n'est pas disponible.
    void feedTitleFps(double fps);

    // --- Installation et autorisation ---------------------------------------------------------
    static QString presentMonPath();      // exécutable installé, vide sinon
    static Access access();               // rapide : aucun programme lancé
    bool installing() const { return m_installing; }
    bool requesting() const { return m_requesting; }
    void installPresentMon();             // télécharge la dernière version officielle
    void requestAccess();                 // fenêtre d'autorisation de Windows, puis accessFinished()

    // Petits programmes lancés avec les droits d'administrateur (Hoshi.exe relancé avec ces options,
    // avant toute fenêtre). Renvoient le code de sortie du processus.
    static int helperMain(int argc, char* argv[], bool* handled);

signals:
    void installFinished(bool ok, const QString& message);
    void accessFinished(int code);        // 0 : c'est fait ; 1223 : refusé dans la fenêtre de Windows ; sinon erreur
    void notice(const QString& text, bool error); // message à montrer (mode administrateur refusé…)
    void updated();

private:
    FpsMonitor() = default;
    void onOutput();
    void parse();
    void tick();
    void push(double fps, const QVector<double>& frameTimes);
    QSet<qint64> processTree() const;
    bool startElevated(const QString& exe);
    void stopElevated();

    QProcess* m_proc = nullptr;
    QTimer* m_timer = nullptr;
    QByteArray m_buffer;
    int m_colPid = -1, m_colApp = -1, m_colMs = -1;
    qint64 m_root = 0;
    QSet<qint64> m_tree;
    QElapsedTimer m_treeAge;
    QHash<qint64, QVector<double>> m_window; // temps entre images de la dernière seconde, par processus
    QHash<qint64, QString> m_apps;
    qint64 m_gamePid = 0;
    // Temps par image de toute la partie, en histogramme (0,05 ms par case) : le « 1 % bas » se lit
    // sans trier des centaines de milliers de valeurs, et la mémoire reste fixe.
    QVector<quint32> m_hist;
    double m_totalFrames = 0, m_totalMs = 0;
    QElapsedTimer m_clock;
    Stats m_stats;
    bool m_installing = false;
    bool m_requesting = false;
    bool m_retried = false;
    // Mode administrateur : PresentMon tourne dans un processus élevé qui écrit ses mesures dans un fichier.
    bool m_elevated = false;
    QString m_elevatedFile;
    QFile m_tail;
};
