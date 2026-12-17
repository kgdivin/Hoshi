#include "HardwareInfo.h"

#include "Lang.h"
#include "Paths.h"
#include "Settings.h"

#include <QDir>
#include <QFile>
#include <QFutureWatcher>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QStorageInfo>
#include <QSysInfo>
#include <QThread>
#include <QtConcurrent/QtConcurrentRun>

#ifdef Q_OS_WIN
#include <windows.h>
#include <dxgi.h>
#include <d3d12.h>
#endif

HardwareInfo& HardwareInfo::instance() {
    static HardwareInfo h;
    return h;
}

void HardwareInfo::detectAsync() {
    if (m_running)
        return;
    m_running = true;
    if (m_reqs.isEmpty())
        loadRequirements();
    auto* w = new QFutureWatcher<HardwareSpec>(this);
    connect(w, &QFutureWatcher<HardwareSpec>::finished, this, [this, w] {
        m_spec = w->result();
        w->deleteLater();
        m_ready = true;
        m_running = false;
        qInfo("Matériel : %s (%d cœurs, %d threads), %.1f Go de RAM, %s (%.1f Go, niveau %d), DX12 %d SM %X mesh %d",
              qUtf8Printable(m_spec.cpuName), m_spec.cores, m_spec.threads, m_spec.ramGb(), qUtf8Printable(m_spec.gpuName),
              m_spec.vramGb(), m_spec.gpuTier, m_spec.d3d12, m_spec.shaderModel, m_spec.meshShaders);
        emit detected();
    });
    w->setFuture(QtConcurrent::run(&HardwareInfo::detectNow));
}

// --- Niveau de la carte graphique ------------------------------------------------------------
// Repère grossier, d'après le nom : 5 = haut de gamme récent, 1 = graphique intégré ancien.
int HardwareInfo::tierForGpu(const QString& raw, qint64 vramBytes) {
    const QString n = raw.toLower();
    if (n.isEmpty())
        return 0;
    QRegularExpressionMatch m;
    auto num = [&](const char* re) -> int {
        m = QRegularExpression(QString::fromLatin1(re)).match(n);
        return m.hasMatch() ? m.captured(1).toInt() : -1;
    };
    // Cartes de portable : environ un cran sous la version de bureau du même nom.
    const bool laptop = n.contains(QLatin1String("laptop")) || n.contains(QLatin1String("mobile")) || n.contains(QLatin1String("max-q"));
    auto adjust = [laptop](int t) { return laptop ? qMax(1, t - 1) : t; };
    if (int v = num("rtx\\s*a?(\\d{4})"); v > 0) { // RTX 2060 … 5090
        const int gen = v / 1000, model = v % 1000; // 4070 → génération 4, modèle 70
        if (model >= 80 || (gen >= 4 && model >= 70))
            return adjust(5);
        if (model >= 60)
            return adjust(gen >= 3 ? 4 : (model >= 70 ? 4 : 3));
        return adjust(3); // RTX 3050, 4050…
    }
    if (int v = num("gtx\\s*(\\d{3,4})"); v > 0) {
        if (v >= 1600)
            return adjust(3); // GTX 1650/1660
        if (v >= 1070)
            return adjust(3);
        if (v >= 1050 || v >= 960)
            return adjust(2);
        return 1;
    }
    if (int v = num("rx\\s*(\\d{3,4})"); v > 0) {
        if (v >= 6000) {
            const int model = (v % 1000) / 100;
            return adjust(model >= 8 ? 5 : model >= 6 ? 4 : 3);
        }
        if (v >= 5000)
            return adjust((v % 1000) >= 600 ? 3 : 2);
        if (v >= 470)
            return adjust(2);
        return 1;
    }
    if (n.contains(QLatin1String("arc")))
        return n.contains(QLatin1String("a7")) || n.contains(QLatin1String("b5")) ? 4 : 3;
    if (n.contains(QLatin1String("780m")) || n.contains(QLatin1String("880m")) || n.contains(QLatin1String("890m")))
        return 3;
    if (n.contains(QLatin1String("680m")) || n.contains(QLatin1String("760m")) || n.contains(QLatin1String("iris xe")) ||
        n.contains(QLatin1String("radeon graphics")) || n.contains(QLatin1String("vega")))
        return 2;
    if (n.contains(QLatin1String("apple m")))
        return n.contains(QLatin1String("max")) || n.contains(QLatin1String("ultra")) ? 4 : n.contains(QLatin1String("pro")) ? 3 : 2;
    if (n.contains(QLatin1String("uhd")) || n.contains(QLatin1String("hd graphics")) || n.contains(QLatin1String("intel")))
        return 1;
    // Inconnue : on se fie à la mémoire vidéo.
    const double gb = vramBytes / 1073741824.0;
    return gb >= 12 ? 5 : gb >= 8 ? 4 : gb >= 6 ? 3 : gb >= 3 ? 2 : 1;
}

// --- Détection ---------------------------------------------------------------------------------
#ifdef Q_OS_WIN
namespace {
// Valeurs de d3d12.h récent (l'en-tête de MinGW est plus ancien).
constexpr int kFeatureShaderModel = 7;
constexpr int kFeatureOptions7 = 32;
struct ShaderModelData { int highest; };
struct Options7Data { int meshShaderTier; int samplerFeedbackTier; };
const GUID kIID_IDXGIFactory1 = {0x770aae78, 0xf26f, 0x4dba, {0xa8, 0x29, 0x25, 0x3c, 0x83, 0xd1, 0xb3, 0x87}};
const GUID kIID_ID3D12Device = {0x189819f1, 0x1db6, 0x4b57, {0xbe, 0x54, 0x18, 0x21, 0x33, 0x9b, 0x85, 0xf7}};

void detectGpuWindows(HardwareSpec& s) {
    using CreateFactory = HRESULT(WINAPI*)(REFIID, void**);
    using CreateDevice = HRESULT(WINAPI*)(IUnknown*, D3D_FEATURE_LEVEL, REFIID, void**);
    HMODULE dxgi = LoadLibraryW(L"dxgi.dll");
    if (!dxgi)
        return;
    auto createFactory = reinterpret_cast<CreateFactory>(reinterpret_cast<void*>(GetProcAddress(dxgi, "CreateDXGIFactory1")));
    IDXGIFactory1* factory = nullptr;
    if (!createFactory || FAILED(createFactory(kIID_IDXGIFactory1, reinterpret_cast<void**>(&factory))) || !factory) {
        FreeLibrary(dxgi);
        return;
    }
    // La carte avec le plus de mémoire vidéo dédiée (la carte « gaming » d'un portable à deux GPU).
    IDXGIAdapter1* best = nullptr;
    SIZE_T bestVram = 0;
    for (UINT i = 0;; ++i) {
        IDXGIAdapter1* a = nullptr;
        if (factory->EnumAdapters1(i, &a) == DXGI_ERROR_NOT_FOUND || !a)
            break;
        DXGI_ADAPTER_DESC1 d{};
        a->GetDesc1(&d);
        const bool software = (d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) || (d.VendorId == 0x1414 && d.DeviceId == 0x8c);
        if (!software && (!best || d.DedicatedVideoMemory > bestVram)) {
            if (best)
                best->Release();
            best = a;
            bestVram = d.DedicatedVideoMemory;
        } else {
            a->Release();
        }
    }
    if (best) {
        DXGI_ADAPTER_DESC1 d{};
        best->GetDesc1(&d);
        s.gpuName = QString::fromWCharArray(d.Description).trimmed();
        s.vramBytes = qint64(d.DedicatedVideoMemory);
        if (HMODULE d3d = LoadLibraryW(L"d3d12.dll")) {
            auto createDevice = reinterpret_cast<CreateDevice>(reinterpret_cast<void*>(GetProcAddress(d3d, "D3D12CreateDevice")));
            ID3D12Device* dev = nullptr;
            if (createDevice && SUCCEEDED(createDevice(best, D3D_FEATURE_LEVEL_11_0, kIID_ID3D12Device, reinterpret_cast<void**>(&dev))) && dev) {
                s.d3d12 = true;
                // On demande le plus haut connu ; le pilote répond par le plus haut qu'il prend en charge.
                for (int sm : {0x69, 0x68, 0x67, 0x66, 0x65, 0x64, 0x63, 0x62, 0x61, 0x60}) {
                    ShaderModelData data{sm};
                    if (SUCCEEDED(dev->CheckFeatureSupport(static_cast<D3D12_FEATURE>(kFeatureShaderModel), &data, sizeof(data)))) {
                        s.shaderModel = data.highest;
                        break;
                    }
                }
                Options7Data o7{};
                if (SUCCEEDED(dev->CheckFeatureSupport(static_cast<D3D12_FEATURE>(kFeatureOptions7), &o7, sizeof(o7))))
                    s.meshShaders = o7.meshShaderTier >= 10;
                dev->Release();
            }
            FreeLibrary(d3d);
        }
        best->Release();
    }
    factory->Release();
    FreeLibrary(dxgi);
}

int physicalCoresWindows() {
    DWORD len = 0;
    GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &len);
    if (len == 0)
        return 0;
    QByteArray buf(int(len), 0);
    auto* info = reinterpret_cast<SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(buf.data());
    if (!GetLogicalProcessorInformationEx(RelationProcessorCore, info, &len))
        return 0;
    int cores = 0;
    for (DWORD off = 0; off < len;) {
        auto* item = reinterpret_cast<SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(buf.data() + off);
        if (item->Relationship == RelationProcessorCore)
            ++cores;
        off += item->Size;
    }
    return cores;
}
} // namespace
#endif

HardwareSpec HardwareInfo::detectNow() {
    HardwareSpec s;
    s.threads = QThread::idealThreadCount();
    s.os = QSysInfo::prettyProductName();
#ifdef Q_OS_WIN
    s.windows = true;
    QSettings cpu(QStringLiteral("HKEY_LOCAL_MACHINE\\HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0"), QSettings::NativeFormat);
    s.cpuName = cpu.value(QStringLiteral("ProcessorNameString")).toString().simplified();
    s.cpuGhz = cpu.value(QStringLiteral("~MHz")).toInt() / 1000.0;
    s.cores = physicalCoresWindows();
    MEMORYSTATUSEX mem{};
    mem.dwLength = sizeof(mem);
    if (GlobalMemoryStatusEx(&mem))
        s.ramBytes = qint64(mem.ullTotalPhys);
    detectGpuWindows(s);
    // Vulkan : présent si le pilote fournit vulkan-1.dll.
    if (HMODULE vk = LoadLibraryW(L"vulkan-1.dll")) {
        s.vulkan = true;
        FreeLibrary(vk);
    }
#else
    QFile cpuinfo(QStringLiteral("/proc/cpuinfo"));
    if (cpuinfo.open(QIODevice::ReadOnly)) {
        QSet<QString> coreIds;
        QString phys;
        for (const QByteArray& line : cpuinfo.readAll().split('\n')) {
            const QString l = QString::fromUtf8(line);
            const QString val = l.section(QLatin1Char(':'), 1).trimmed();
            if (l.startsWith(QLatin1String("model name")) && s.cpuName.isEmpty())
                s.cpuName = val.simplified();
            else if (l.startsWith(QLatin1String("physical id")))
                phys = val;
            else if (l.startsWith(QLatin1String("core id")))
                coreIds.insert(phys + QLatin1Char(':') + val);
            else if (l.startsWith(QLatin1String("cpu MHz")) && s.cpuGhz == 0)
                s.cpuGhz = val.toDouble() / 1000.0;
        }
        s.cores = coreIds.isEmpty() ? s.threads : int(coreIds.size());
    }
    QFile meminfo(QStringLiteral("/proc/meminfo"));
    if (meminfo.open(QIODevice::ReadOnly)) {
        const QString all = QString::fromUtf8(meminfo.readAll());
        const auto m = QRegularExpression(QStringLiteral("MemTotal:\\s+(\\d+)")).match(all);
        if (m.hasMatch())
            s.ramBytes = m.captured(1).toLongLong() * 1024;
    }
#ifdef Q_OS_MACOS
    {
        QProcess p;
        p.start(QStringLiteral("sysctl"), {QStringLiteral("-n"), QStringLiteral("machdep.cpu.brand_string"), QStringLiteral("hw.memsize"),
                                           QStringLiteral("hw.physicalcpu")});
        if (p.waitForFinished(3000)) {
            const QStringList out = QString::fromUtf8(p.readAllStandardOutput()).split(QLatin1Char('\n'));
            if (out.size() >= 3) {
                s.cpuName = out[0].trimmed();
                s.ramBytes = out[1].trimmed().toLongLong();
                s.cores = out[2].trimmed().toInt();
            }
        }
        if (s.cpuName.startsWith(QLatin1String("Apple")))
            s.gpuName = s.cpuName; // puce Apple : la carte graphique est intégrée
    }
#else
    // Carte graphique : lspci si disponible, sinon le fabricant d'après /sys.
    {
        QProcess p;
        p.start(QStringLiteral("lspci"), {});
        if (p.waitForFinished(3000)) {
            for (const QString& l : QString::fromUtf8(p.readAllStandardOutput()).split(QLatin1Char('\n'))) {
                if (l.contains(QLatin1String("VGA compatible")) || l.contains(QLatin1String("3D controller"))) {
                    QString name = l.section(QLatin1Char(':'), 2).trimmed();
                    const auto br = QRegularExpression(QStringLiteral("\\[([^\\]]*(?:GeForce|Radeon|Arc|RTX|GTX|RX)[^\\]]*)\\]")).match(name);
                    if (br.hasMatch())
                        name = br.captured(1);
                    if (s.gpuName.isEmpty() || l.contains(QLatin1String("NVIDIA")) || l.contains(QLatin1String("AMD")))
                        s.gpuName = name.simplified();
                }
            }
        }
    }
    s.vulkan = QFile::exists(QStringLiteral("/usr/lib/x86_64-linux-gnu/libvulkan.so.1")) || QFile::exists(QStringLiteral("/usr/lib/libvulkan.so.1")) ||
               QFile::exists(QStringLiteral("/usr/lib64/libvulkan.so.1"));
#endif
#endif
    if (s.cores <= 0)
        s.cores = qMax(1, s.threads / 2);
    s.gpuTier = tierForGpu(s.gpuName, s.vramBytes);
    // Espace libre là où sont rangés les jeux (ou à défaut le dossier de données).
    const QStringList folders = Settings::instance().romFolders();
    s.diskPath = folders.isEmpty() ? Paths::dataDir() : folders.first();
    const QStorageInfo st(s.diskPath);
    if (st.isValid())
        s.diskFreeBytes = st.bytesAvailable();
    return s;
}

// --- Exigences des consoles ----------------------------------------------------------------------
namespace {
Requirement parseReq(const QJsonObject& o) {
    Requirement r;
    r.cores = o.value(QStringLiteral("cores")).toInt();
    r.ramGb = o.value(QStringLiteral("ram")).toDouble();
    r.gpuTier = o.value(QStringLiteral("gpuTier")).toInt();
    r.vramGb = o.value(QStringLiteral("vram")).toDouble();
    r.gpuExample = o.value(QStringLiteral("gpu")).toString();
    for (const QJsonValue v : o.value(QStringLiteral("needs")).toArray()) {
        if (v.toString() == QLatin1String("vulkan"))
            r.vulkan = true;
        else if (v.toString() == QLatin1String("dx12-sm6.6-mesh"))
            r.dx12Mesh = true;
        else if (v.toString() == QLatin1String("windows"))
            r.windowsOnly = true;
    }
    return r;
}
} // namespace

void HardwareInfo::loadRequirements() {
    auto load = [this](const QString& file) {
        QFile f(file);
        if (!f.open(QIODevice::ReadOnly))
            return;
        const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
        for (auto it = root.begin(); it != root.end(); ++it) {
            const QJsonObject o = it.value().toObject();
            SystemRequirements r;
            r.min = parseReq(o.value(QStringLiteral("min")).toObject());
            r.rec = parseReq(o.value(QStringLiteral("recommended")).toObject());
            r.note = Lang::t(o.value(QStringLiteral("note")).toString());
            r.valid = true;
            m_reqs.insert(it.key(), r);
        }
    };
    load(QStringLiteral(":/data/requirements.json"));
    load(Paths::dataDir() + QStringLiteral("/requirements.json")); // personnalisation (modding)
}

SystemRequirements HardwareInfo::requirements(const QString& systemId) const { return m_reqs.value(systemId); }

QStringList HardwareInfo::shortfalls(const Requirement& r) const {
    QStringList out;
    const HardwareSpec& s = m_spec;
    if (r.windowsOnly && !s.windows)
        out << tr("Windows");
    if (r.cores > 0 && s.cores > 0 && s.cores < r.cores)
        out << tr("processeur (%1 cœurs, %2 conseillés)").arg(s.cores).arg(r.cores);
    if (r.ramGb > 0 && s.ramBytes > 0 && s.ramGb() + 0.6 < r.ramGb) // 16 Go affichés 15,8 : on tolère un peu
        out << tr("mémoire (%1 Go, %2 Go conseillés)").arg(qRound(s.ramGb())).arg(r.ramGb);
    if (r.gpuTier > 0 && s.gpuTier > 0 && s.gpuTier < r.gpuTier)
        out << (r.gpuExample.isEmpty() ? tr("carte graphique") : tr("carte graphique (%1 ou mieux)").arg(r.gpuExample));
    if (r.vramGb > 0 && s.vramBytes > 0 && s.vramGb() + 0.3 < r.vramGb)
        out << tr("mémoire vidéo (%1 Go, %2 Go conseillés)").arg(qRound(s.vramGb())).arg(r.vramGb);
    if (r.dx12Mesh && s.windows && !(s.d3d12 && s.shaderModel >= 0x66 && s.meshShaders))
        out << tr("DirectX 12 avec Shader Model 6.6 et mesh shaders");
    if (r.vulkan && !s.vulkan && !s.d3d12)
        out << tr("Vulkan");
    return out;
}

HardwareInfo::Check HardwareInfo::check(const QString& systemId) const {
    Check c;
    const SystemRequirements r = m_reqs.value(systemId);
    if (!m_ready || !r.valid)
        return c;
    const QStringList min = shortfalls(r.min);
    if (!min.isEmpty()) {
        c.verdict = Insufficient;
        c.missing = min;
        return c;
    }
    const QStringList rec = shortfalls(r.rec);
    c.verdict = rec.isEmpty() ? Great : Playable;
    c.missing = rec;
    return c;
}

QString HardwareInfo::verdictText(Verdict v) {
    switch (v) {
    case Great: return tr("Parfait");
    case Playable: return tr("Jouable");
    case Insufficient: return tr("Trop juste");
    case Unknown: break;
    }
    return tr("Inconnu");
}
