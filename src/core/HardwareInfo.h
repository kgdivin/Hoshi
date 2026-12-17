#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>

// Composants de l'ordinateur, lus une fois au démarrage (en arrière-plan) : processeur, mémoire,
// carte graphique, DirectX 12 (Shader Model, mesh shaders), Vulkan, système et espace libre.
struct HardwareSpec {
    QString cpuName;
    int cores = 0;       // cœurs physiques
    int threads = 0;     // cœurs logiques
    double cpuGhz = 0;
    qint64 ramBytes = 0;
    QString gpuName;
    qint64 vramBytes = 0;
    int gpuTier = 0;     // 1 (graphique intégré ancien) à 5 (haut de gamme récent), 0 = inconnu
    bool d3d12 = false;
    int shaderModel = 0; // 0x66 = 6.6
    bool meshShaders = false;
    bool vulkan = false;
    QString os;
    bool windows = false;
    qint64 diskFreeBytes = 0;
    QString diskPath;

    double ramGb() const { return ramBytes / 1073741824.0; }
    double vramGb() const { return vramBytes / 1073741824.0; }
};

// Ce que demande une console (minimum ou recommandé). Valeurs indicatives tirées des recommandations
// des équipes des émulateurs ; modifiables avec un requirements.json dans le dossier de données.
struct Requirement {
    int cores = 0;
    double ramGb = 0;
    int gpuTier = 0;
    double vramGb = 0;
    bool vulkan = false;
    bool dx12Mesh = false; // DirectX 12, Shader Model 6.6 et mesh shaders (XSEmu)
    bool windowsOnly = false;
    QString gpuExample;    // carte graphique d'exemple, pour l'affichage
};

struct SystemRequirements {
    Requirement min;
    Requirement rec;
    QString note;
    bool valid = false;
};

class HardwareInfo : public QObject {
    Q_OBJECT
public:
    enum Verdict { Unknown, Insufficient, Playable, Great };
    struct Check {
        Verdict verdict = Unknown;
        QStringList missing;   // composants sous le minimum (ou sous le recommandé si jouable)
    };

    static HardwareInfo& instance();
    void detectAsync();
    bool ready() const { return m_ready; }
    const HardwareSpec& spec() const { return m_spec; }

    SystemRequirements requirements(const QString& systemId) const;
    Check check(const QString& systemId) const;
    static QString verdictText(Verdict v);
    static int tierForGpu(const QString& name, qint64 vramBytes);

signals:
    void detected();

private:
    HardwareInfo() = default;
    void loadRequirements();
    static HardwareSpec detectNow();
    QStringList shortfalls(const Requirement& r) const;

    HardwareSpec m_spec;
    bool m_ready = false;
    bool m_running = false;
    QHash<QString, SystemRequirements> m_reqs;
};
