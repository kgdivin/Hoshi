#pragma once

#include <QProcessEnvironment>
#include <QSet>
#include <QVariant>
#include <QString>
#include <QStringList>

// Réglages de jeu : ce que Hoshi règle autour d'une partie, pour la carte graphique et le processeur.
//  - avant le lancement : arguments et variables des émulateurs (compteur de FPS de Dolphin, DLSS et
//    génération d'images de VIctory, FSR et résolution de Ryujinx) ;
//  - pendant la partie (Windows) : priorité de l'émulateur, mode d'alimentation « hautes performances »,
//    HDR, pas de mise en veille ; tout est remis comme avant à la fin ;
//  - à tout moment (Windows) : HDR, Auto HDR, optimisations des jeux en fenêtre, Mode Jeu, carte graphique
//    la plus puissante pour chaque émulateur.
namespace GameBoost {

// --- Réglages enregistrés ---------------------------------------------------------------------
bool overlay();            // afficheur de performance pendant le jeu
int overlayCorner();       // 0 haut gauche, 1 haut droite, 2 bas gauche, 3 bas droite
bool fpsCounter();         // compteur de FPS des émulateurs (Dolphin, VIctory ; MangoHud sous Linux)
bool fpsAdmin();           // FPS de tous les jeux sans le groupe Windows : accès administrateur demandé à chaque partie
QString dlssMode();        // VIctory : quality, balanced, performance, dlaa, off ; vide = réglage de VIctory
QString frameGen();        // VIctory : 0, 2, 3, 4 ; vide = réglage de VIctory
QString frameGenType();    // VIctory : auto, dlss, fsr
bool fsr();                // Ryujinx : mise à l'échelle AMD FSR
int fsrSharpness();        // 0 à 100
int resolutionScale();     // 1 (native) à 4, Dolphin et Ryujinx ; 0 = réglage de l'émulateur
bool hdrDuringPlay();
bool highPerfGpu();
int priority();            // 0 normale, 1 supérieure à la normale, 2 haute
bool powerPlan();
bool noSleep();
void set(const QString& key, const QVariant& value);

// --- Pour tous les jeux : outils qui travaillent sur l'image finale (Windows) ------------------------
// Magpie (gratuit, open source) : agrandissement FSR / NIS de n'importe quelle fenêtre de jeu.
// Lossless Scaling (payant, Steam) : génération d'images et agrandissement pour n'importe quel jeu.
QString magpiePath();          // exécutable trouvé (réglage, dossiers habituels), vide sinon
QString losslessPath();
bool magpieWithGames();
bool losslessWithGames();
bool losslessAutoConfig();      // Hoshi règle Lossless Scaling (génération d'images, échelle du flux, compteur de FPS)
bool losslessAutoActivate();    // Hoshi appuie sur le raccourci de Lossless Scaling quand le jeu est à l'écran
int losslessMultiplier();       // 0 = selon la carte graphique, sinon 2, 3 ou 4
QString losslessSettingsFile();
// Écrit les réglages dans le profil « Default » ; renvoie un résumé ou la raison d'un échec.
QString configureLossless(int gpuTier, int screenHeight, bool hdr);
// Lance les outils pour tous les jeux (avant le jeu, pour qu'il garde le premier plan).
void startTools(int gpuTier, int screenHeight);
enum class GpuVendor { Unknown, Nvidia, Amd, Intel };
GpuVendor vendorOf(const QString& gpuName);
// Application du pilote graphique (application NVIDIA, logiciel AMD), vide si introuvable.
QString driverAppPath(GpuVendor v);

// --- Avant le lancement -------------------------------------------------------------------------
QStringList extraArgs(const QString& emuId);
void extraEnv(const QString& emuId, QProcessEnvironment& env);
void prepareEmulator(const QString& emuId, const QString& exePath, const QString& dataDir);
// Touche qui fait vraiment quitter le plein écran à cet émulateur, si Hoshi la connaît par son fichier de réglages.
// melonDS : aucune touche n'est réglée au départ, Hoshi y règle F11 (« Toggle fullscreen ») si elle est libre.
// Vide : Hoshi s'en tient à la touche par défaut de l'émulateur (emulators.json).
QString fullscreenHotkey(const QString& emuId, const QString& exePath, const QString& dataDir);
// Juste avant une partie : indique le dossier du jeu aux lanceurs qui le gardent dans leurs réglages
// (VODKA : « gameDir » de launcher-config.json, qui passe avant la variable LARP_GAME_DIR).
void prepareGame(const QString& emuId, const QString& exePath, const QString& gameDir);
// Linux : programme à lancer à la place (MangoHud) ; vide = lancer l'émulateur directement.
QString wrapper(const QString& exePath);

// --- Pendant la partie ------------------------------------------------------------------------
void beginSession(qint64 pid);
QSet<qint64> processTree(qint64 root); // processus lancé et ses descendants (Windows)
void endSession();

// --- Réglages de Windows -------------------------------------------------------------------------
bool isWindows();
bool hdrSupported();
bool hdrEnabled();
bool setHdr(bool on);
bool autoHdr();
bool setAutoHdr(bool on);
bool windowedOptimizations();
bool setWindowedOptimizations(bool on);
bool gameMode();
bool setGameMode(bool on);

// --- Mesures pour l'afficheur ---------------------------------------------------------------------
struct Sample {
    double cpu = -1;       // %
    double gpu = -1;       // %
    double ramUsedGb = -1, ramTotalGb = -1;
    double vramUsedGb = -1;
    double fps = -1;       // lu dans le titre de la fenêtre de l'émulateur, s'il l'affiche
    double cpuTemp = -1;   // °C (zones thermiques de Windows, si le PC les fournit)
    double gpuTemp = -1;   // °C (pilote NVIDIA ou AMD)
};
Sample sample(qint64 pid);

} // namespace GameBoost
