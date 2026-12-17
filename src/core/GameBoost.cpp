#include "GameBoost.h"

#include "Settings.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequence>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QSet>
#include <QTimer>
#include <QVariant>

#include <functional>
#include <memory>

#include <vector>

#ifdef Q_OS_WIN
#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <tlhelp32.h>
#endif

namespace GameBoost {

namespace {
QVariant get(const char* key, const QVariant& def) { return Settings::instance().value(QStringLiteral("boost/") + QLatin1String(key), def); }

// État à remettre en place à la fin de la partie.
QString g_previousPlan;
bool g_hdrTurnedOn = false;
bool g_sessionActive = false;
} // namespace

bool overlay() { return get("overlay", false).toBool(); }
int overlayCorner() { return qBound(0, get("overlayCorner", 1).toInt(), 3); }
bool fpsCounter() { return get("fps", false).toBool(); }
bool fpsAdmin() { return get("fpsAdmin", false).toBool(); }
QString dlssMode() { return get("dlss", QString()).toString(); }
QString frameGen() { return get("frameGen", QString()).toString(); }
QString frameGenType() { return get("frameGenType", QStringLiteral("auto")).toString(); }
bool fsr() { return get("fsr", false).toBool(); }
int fsrSharpness() { return qBound(0, get("fsrSharpness", 80).toInt(), 100); }
int resolutionScale() { return qBound(0, get("resScale", 0).toInt(), 4); }
bool hdrDuringPlay() { return get("hdrDuringPlay", false).toBool(); }
bool highPerfGpu() { return get("highPerfGpu", false).toBool(); }
int priority() { return qBound(0, get("priority", 0).toInt(), 2); }
bool powerPlan() { return get("powerPlan", false).toBool(); }
bool noSleep() { return get("noSleep", true).toBool(); }
bool magpieWithGames() { return get("magpie", false).toBool(); }
bool losslessWithGames() { return get("lossless", false).toBool(); }

namespace {
QString firstExisting(const QStringList& candidates) {
    for (const QString& c : candidates)
        if (!c.isEmpty() && QFileInfo(c).isFile())
            return QDir::cleanPath(c);
    return {};
}
// Dossiers de bibliothèque Steam (libraryfolders.vdf), pour trouver un jeu ou un outil installé par Steam.
QStringList steamLibraries() {
    QStringList libs;
#ifdef Q_OS_WIN
    QSettings steam(QStringLiteral("HKEY_CURRENT_USER\\Software\\Valve\\Steam"), QSettings::NativeFormat);
    QString root = steam.value(QStringLiteral("SteamPath")).toString();
    if (root.isEmpty())
        root = QStringLiteral("C:/Program Files (x86)/Steam");
    libs << root;
    QFile vdf(root + QStringLiteral("/steamapps/libraryfolders.vdf"));
    if (vdf.open(QIODevice::ReadOnly)) {
        static const QRegularExpression re(QStringLiteral("\"path\"\\s*\"([^\"]+)\""));
        auto it = re.globalMatch(QString::fromUtf8(vdf.readAll()));
        while (it.hasNext())
            libs << it.next().captured(1).replace(QStringLiteral("\\\\"), QStringLiteral("/"));
    }
#endif
    libs.removeDuplicates();
    return libs;
}
} // namespace

QString magpiePath() {
    const QString chosen = get("magpiePath", QString()).toString();
    QStringList c{chosen};
    const QString local = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation); // %LOCALAPPDATA%
    const QString home = QDir::homePath();
    c << local + QStringLiteral("/Programs/Magpie/Magpie.exe") << QStringLiteral("C:/Program Files/Magpie/Magpie.exe")
      << home + QStringLiteral("/Magpie/Magpie.exe") << QStringLiteral("C:/Magpie/Magpie.exe");
    // Archive de Magpie décompressée dans Téléchargements ou sur le Bureau (« Magpie-v0.11.1-x64 »).
    for (const QString& base : {home + QStringLiteral("/Downloads"), home + QStringLiteral("/Desktop")}) {
        const QDir d(base);
        for (const QString& sub : d.entryList({QStringLiteral("Magpie*")}, QDir::Dirs | QDir::NoDotAndDotDot))
            c << d.filePath(sub) + QStringLiteral("/Magpie.exe");
    }
    return firstExisting(c);
}

QString losslessPath() {
    QStringList c{get("losslessPath", QString()).toString()};
    for (const QString& lib : steamLibraries())
        c << lib + QStringLiteral("/steamapps/common/Lossless Scaling/LosslessScaling.exe");
    // Dossier décompressé dans Téléchargements ou sur le Bureau (sur deux niveaux).
    const QString home = QDir::homePath();
    for (const QString& base : {home + QStringLiteral("/Downloads"), home + QStringLiteral("/Desktop")}) {
        const QDir d(base);
        for (const QString& sub : d.entryList({QStringLiteral("*Lossless*")}, QDir::Dirs | QDir::NoDotAndDotDot)) {
            c << d.filePath(sub) + QStringLiteral("/LosslessScaling.exe");
            for (const QString& sub2 : QDir(d.filePath(sub)).entryList(QDir::Dirs | QDir::NoDotAndDotDot))
                c << d.filePath(sub) + QLatin1Char('/') + sub2 + QStringLiteral("/LosslessScaling.exe");
        }
    }
    return firstExisting(c);
}

bool losslessAutoConfig() { return get("lsAuto", true).toBool(); }
bool losslessAutoActivate() { return get("lsActivate", true).toBool(); }
int losslessMultiplier() { return get("lsMultiplier", 0).toInt(); }

QString losslessSettingsFile() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/Lossless Scaling/Settings.xml");
}

// Réglages automatiques de Lossless Scaling : profil « Default » de Settings.xml (sauvegardé la première fois).
// Lossless Scaling lit ce fichier au démarrage et le réécrit en quittant : on n'y touche que s'il est fermé.
QString configureLossless(int gpuTier, int screenHeight, bool hdr) {
    QFile f(losslessSettingsFile());
    if (!f.open(QIODevice::ReadOnly))
        return QObject::tr("réglages de Lossless Scaling introuvables (lance-le une fois)");
    QString xml = QString::fromUtf8(f.readAll());
    f.close();
    const qsizetype start = xml.indexOf(QLatin1String("<Title>Default</Title>"));
    const qsizetype pStart = start < 0 ? -1 : xml.lastIndexOf(QLatin1String("<Profile>"), start);
    const qsizetype pEnd = start < 0 ? -1 : xml.indexOf(QLatin1String("</Profile>"), start);
    if (pStart < 0 || pEnd < 0)
        return QObject::tr("profil « Default » de Lossless Scaling introuvable");
    QString profile = xml.mid(pStart, pEnd - pStart);
    int mult = losslessMultiplier();
    if (mult <= 0)
        mult = gpuTier >= 4 ? 3 : 2; // carte puissante : ×3, sinon ×2
    const int flow = screenHeight >= 2000 ? 50 : screenHeight >= 1400 ? 75 : 100; // conseil de l'auteur : plus bas en 1440p et 4K
    auto setTag = [&profile](const QString& tag, const QString& value) {
        const QRegularExpression re(QStringLiteral("<%1>[^<]*</%1>").arg(tag));
        if (re.match(profile).hasMatch())
            profile.replace(re, QStringLiteral("<%1>%2</%1>").arg(tag, value));
    };
    setTag(QStringLiteral("FrameGeneration"), QStringLiteral("LSFG3"));
    setTag(QStringLiteral("LSFG3Mode1"), QStringLiteral("FIXED"));
    setTag(QStringLiteral("LSFG3Multiplier"), QString::number(mult));
    setTag(QStringLiteral("LSFGFlowScale"), QString::number(flow));
    setTag(QStringLiteral("DrawFps"), QStringLiteral("true")); // compteur de FPS de Lossless Scaling dans l'image
    setTag(QStringLiteral("HdrSupport"), hdr ? QStringLiteral("true") : QStringLiteral("false"));
    xml.replace(pStart, pEnd - pStart, profile);
    const QString backup = losslessSettingsFile() + QStringLiteral(".hoshi-backup");
    if (!QFileInfo::exists(backup))
        QFile::copy(losslessSettingsFile(), backup);
    QSaveFile out(losslessSettingsFile());
    if (!out.open(QIODevice::WriteOnly))
        return QObject::tr("impossible d'écrire les réglages de Lossless Scaling");
    out.write(xml.toUtf8());
    out.commit();
    return QObject::tr("génération d'images ×%1, échelle du flux %2 %").arg(mult).arg(flow);
}

GpuVendor vendorOf(const QString& name) {
    const QString n = name.toLower();
    if (n.contains(QLatin1String("nvidia")) || n.contains(QLatin1String("geforce")) || n.contains(QLatin1String("rtx")) || n.contains(QLatin1String("gtx")))
        return GpuVendor::Nvidia;
    if (n.contains(QLatin1String("amd")) || n.contains(QLatin1String("radeon")))
        return GpuVendor::Amd;
    if (n.contains(QLatin1String("intel")) || n.contains(QLatin1String("arc")))
        return GpuVendor::Intel;
    return GpuVendor::Unknown;
}

QString driverAppPath(GpuVendor v) {
    if (v == GpuVendor::Nvidia)
        return firstExisting({QStringLiteral("C:/Program Files/NVIDIA Corporation/NVIDIA app/CEF/NVIDIA app.exe"),
                              QStringLiteral("C:/Program Files/NVIDIA Corporation/NVIDIA App/CEF/NVIDIA App.exe")});
    if (v == GpuVendor::Amd)
        return firstExisting({QStringLiteral("C:/Program Files/AMD/CNext/CNext/RadeonSoftware.exe")});
    return {};
}

void set(const QString& key, const QVariant& value) {
    Settings::instance().setValue(QStringLiteral("boost/") + key, value);
    Settings::instance().sync();
}

// --- Avant le lancement -------------------------------------------------------------------------
QStringList extraArgs(const QString& emuId) {
    QStringList out;
    if (emuId == QLatin1String("dolphin")) {
        // Options de configuration de Dolphin en ligne de commande (sans toucher à ses fichiers).
        if (fpsCounter())
            out << QStringLiteral("-C") << QStringLiteral("GFX.Settings.ShowFPS=True");
        if (const int s = resolutionScale(); s > 0)
            out << QStringLiteral("-C") << QStringLiteral("GFX.Settings.InternalResolution=%1").arg(s);
    }
    return out;
}

void extraEnv(const QString& emuId, QProcessEnvironment& env) {
    if (emuId == QLatin1String("victory")) {
        // Réglages du menu de VIctory (F1), transmis au lancement. Vide : VIctory garde le sien.
        if (!dlssMode().isEmpty())
            env.insert(QStringLiteral("VICTORY_MENU_DLSS"), dlssMode());
        if (!frameGen().isEmpty()) {
            env.insert(QStringLiteral("VICTORY_MENU_FRAMEGEN"), frameGen());
            env.insert(QStringLiteral("VICTORY_MENU_FG_TYPE"), frameGenType());
        }
        if (fpsCounter())
            env.insert(QStringLiteral("VICTORY_FPS_LINE"), QStringLiteral("1"));
    }
}

void prepareEmulator(const QString& emuId, const QString& exePath, const QString& dataDir) {
    if (emuId == QLatin1String("ryujinx") && !dataDir.isEmpty() && (fsr() || resolutionScale() > 0)) {
        // Ryujinx lit Config.json au démarrage : on n'y change que la mise à l'échelle et la résolution.
        const QString file = dataDir + QStringLiteral("/Config.json");
        QFile f(file);
        if (f.open(QIODevice::ReadOnly)) {
            QJsonObject cfg = QJsonDocument::fromJson(f.readAll()).object();
            f.close();
            if (!cfg.isEmpty()) {
                if (fsr()) {
                    cfg.insert(QStringLiteral("scaling_filter"), QStringLiteral("Fsr"));
                    cfg.insert(QStringLiteral("scaling_filter_level"), fsrSharpness());
                }
                if (resolutionScale() > 0)
                    cfg.insert(QStringLiteral("res_scale"), resolutionScale());
                QFile::remove(file + QStringLiteral(".hoshi-backup"));
                QFile::copy(file, file + QStringLiteral(".hoshi-backup"));
                QSaveFile out(file);
                if (out.open(QIODevice::WriteOnly)) {
                    out.write(QJsonDocument(cfg).toJson(QJsonDocument::Indented));
                    out.commit();
                }
            }
        }
    }
#ifdef Q_OS_WIN
    if (highPerfGpu() && !exePath.isEmpty()) {
        // Paramètres graphiques de Windows : « Hautes performances » pour cet émulateur (portables à deux GPU).
        HKEY key;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\DirectX\\UserGpuPreferences", 0, nullptr, 0, KEY_READ | KEY_WRITE,
                            nullptr, &key, nullptr) == ERROR_SUCCESS) {
            const std::wstring name = QDir::toNativeSeparators(exePath).toStdWString();
            wchar_t buf[512] = {};
            DWORD size = sizeof(buf) - sizeof(wchar_t);
            QString current;
            if (RegQueryValueExW(key, name.c_str(), nullptr, nullptr, reinterpret_cast<BYTE*>(buf), &size) == ERROR_SUCCESS)
                current = QString::fromWCharArray(buf);
            current.remove(QRegularExpression(QStringLiteral("GpuPreference=\\d;?")));
            const std::wstring value = (QStringLiteral("GpuPreference=2;") + current).toStdWString();
            RegSetValueExW(key, name.c_str(), 0, REG_SZ, reinterpret_cast<const BYTE*>(value.c_str()), DWORD((value.size() + 1) * sizeof(wchar_t)));
            RegCloseKey(key);
        }
    }
#else
    Q_UNUSED(exePath);
#endif
}

namespace {
// melonDS 1.0 enregistre chaque touche comme un code de touche Qt combiné aux modificateurs (F11 = 16777274),
// -1 quand elle n'est pas réglée.
QString keyText(int code) {
    return QKeySequence(QKeyCombination::fromCombined(code)).toString(QKeySequence::NativeText);
}

QString melonDsHotkey(const QString& exePath, const QString& dataDir) {
    // Sous Windows, melonDS garde melonDS.toml à côté de son exécutable ; ailleurs, dans son dossier de réglages.
    QStringList candidates{QFileInfo(exePath).absolutePath() + QStringLiteral("/melonDS.toml")};
#ifndef Q_OS_WIN
    if (!dataDir.isEmpty())
        candidates << dataDir + QStringLiteral("/melonDS.toml");
#else
    Q_UNUSED(dataDir);
#endif
    QString path;
    for (const QString& c : candidates)
        if (QFileInfo(c).isFile()) {
            path = c;
            break;
        }
    if (path.isEmpty())
        path = candidates.last(); // pas encore de réglages : melonDS complétera le fichier au premier lancement
    if (exePath.isEmpty() || !QFileInfo(QFileInfo(path).absolutePath()).isDir())
        return {};

    QByteArray raw;
    QFile in(path);
    if (in.exists()) {
        if (!in.open(QIODevice::ReadOnly))
            return {};
        raw = in.readAll();
        in.close();
    }
    const bool crlf = raw.contains("\r\n") || (raw.isEmpty() && GameBoost::isWindows());
    QStringList lines = QString::fromUtf8(raw).split(QLatin1Char('\n'));
    for (QString& l : lines)
        if (l.endsWith(QLatin1Char('\r')))
            l.chop(1);
    if (!lines.isEmpty() && lines.last().isEmpty())
        lines.removeLast();

    constexpr int kF11 = 0x0100003a; // Qt::Key_F11
    static const QRegularExpression entry(QStringLiteral("^\\s*([A-Za-z0-9_]+)\\s*=\\s*(-?\\d+)\\s*$"));
    int header = -1, end = int(lines.size()), keyLine = -1;
    bool f11Taken = false;
    for (int i = 0; i < lines.size(); ++i) {
        const QString t = lines[i].trimmed();
        if (t.startsWith(QLatin1Char('['))) {
            if (header >= 0) {
                end = i;
                break;
            }
            if (t == QLatin1String("[Instance0.Keyboard]"))
                header = i;
            continue;
        }
        if (header < 0)
            continue;
        const auto m = entry.match(lines[i]);
        if (!m.hasMatch())
            continue;
        if (m.captured(1) == QLatin1String("HK_FullscreenToggle")) {
            const int v = m.captured(2).toInt();
            if (v != -1)
                return keyText(v); // déjà réglée par l'utilisateur : on n'y touche pas
            keyLine = i;
        } else if (m.captured(2).toInt() == kF11) {
            f11Taken = true;
        }
    }
    if (f11Taken)
        return {}; // F11 sert déjà à autre chose dans melonDS

    const QString line = QStringLiteral("HK_FullscreenToggle = %1").arg(kF11);
    if (keyLine >= 0) {
        lines[keyLine] = line;
    } else if (header >= 0) {
        lines.insert(header + 1, line);
    } else {
        if (!lines.isEmpty())
            lines << QString();
        lines << QStringLiteral("[Instance0.Keyboard]") << line;
    }
    if (in.exists() && !QFileInfo::exists(path + QStringLiteral(".hoshi-backup")))
        QFile::copy(path, path + QStringLiteral(".hoshi-backup")); // les réglages d'origine, une seule fois
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly))
        return {};
    const QString eol = crlf ? QStringLiteral("\r\n") : QStringLiteral("\n");
    out.write((lines.join(eol) + eol).toUtf8());
    if (!out.commit())
        return {};
    qInfo("melonDS : « Toggle fullscreen » réglé sur F11 dans %s", qUtf8Printable(QDir::toNativeSeparators(path)));
    return keyText(kF11);
}
} // namespace

void prepareGame(const QString& emuId, const QString& exePath, const QString& gameDir) {
    if (emuId != QLatin1String("vodka") || exePath.isEmpty() || gameDir.isEmpty())
        return;
    // VODKA Launcher : réglages à côté de lui en mode portable, sinon dans %APPDATA%\app.skuza.vodka.
    // Sans fichier de réglages (premier lancement), la variable LARP_GAME_DIR suffit.
    QString path = QFileInfo(exePath).absolutePath() + QStringLiteral("/launcher-config.json");
    if (!QFileInfo(path).isFile()) {
#ifdef Q_OS_WIN
        const QString base = QDir::fromNativeSeparators(qEnvironmentVariable("APPDATA")); // dossier de réglages de Tauri
#else
        const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
#endif
        path = base + QStringLiteral("/app.skuza.vodka/launcher-config.json");
    }
    QFile in(path);
    if (!in.open(QIODevice::ReadOnly))
        return;
    QByteArray raw = in.readAll();
    in.close();
    if (raw.startsWith("\xef\xbb\xbf"))
        raw.remove(0, 3);
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(raw, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return;
    QJsonObject root = doc.object();
    QJsonObject paths = root.value(QStringLiteral("paths")).toObject();
    const QString dir = QDir::toNativeSeparators(QDir::cleanPath(gameDir));
    if (QDir::cleanPath(QDir::fromNativeSeparators(paths.value(QStringLiteral("gameDir")).toString())).compare(QDir::cleanPath(gameDir), Qt::CaseInsensitive) == 0)
        return; // déjà ce dossier
    paths.insert(QStringLiteral("gameDir"), dir);
    root.insert(QStringLiteral("paths"), paths);
    QSaveFile out(path);
    if (out.open(QIODevice::WriteOnly)) {
        out.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
        if (out.commit())
            qInfo("VODKA : dossier du jeu réglé sur %s", qUtf8Printable(dir));
    }
}

QString fullscreenHotkey(const QString& emuId, const QString& exePath, const QString& dataDir) {
    if (emuId == QLatin1String("melonds"))
        return melonDsHotkey(exePath, dataDir);
    return {};
}

QString wrapper(const QString& exePath) {
#ifdef Q_OS_LINUX
    if (fpsCounter() && !exePath.endsWith(QLatin1String(".exe"), Qt::CaseInsensitive))
        return QStandardPaths::findExecutable(QStringLiteral("mangohud"));
#else
    Q_UNUSED(exePath);
#endif
    return {};
}

// --- Réglages de Windows -------------------------------------------------------------------------
#ifdef Q_OS_WIN
namespace {
bool processRunning(const QString& exeName) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE)
        return false;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    bool found = false;
    for (BOOL ok = Process32FirstW(snap, &pe); ok && !found; ok = Process32NextW(snap, &pe))
        found = QString::fromWCharArray(pe.szExeFile).compare(exeName, Qt::CaseInsensitive) == 0;
    CloseHandle(snap);
    return found;
}

// Structures de wingdi.h récent (Windows 10 1709), absentes de l'en-tête de MinGW.
constexpr int kGetAdvancedColorInfo = 9;
constexpr int kSetAdvancedColorState = 10;
struct AdvancedColorInfo {
    DISPLAYCONFIG_DEVICE_INFO_HEADER header;
    UINT32 value;          // bit 0 : HDR possible, bit 1 : HDR allumé
    UINT32 colorEncoding;
    UINT32 bitsPerColorChannel;
};
struct AdvancedColorState {
    DISPLAYCONFIG_DEVICE_INFO_HEADER header;
    UINT32 value;          // bit 0 : allumer le HDR
};

template <typename Fn> void forEachDisplay(Fn fn) {
    UINT32 nPaths = 0, nModes = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &nPaths, &nModes) != ERROR_SUCCESS)
        return;
    std::vector<DISPLAYCONFIG_PATH_INFO> paths(nPaths);
    std::vector<DISPLAYCONFIG_MODE_INFO> modes(nModes);
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &nPaths, paths.data(), &nModes, modes.data(), nullptr) != ERROR_SUCCESS)
        return;
    for (UINT32 i = 0; i < nPaths; ++i)
        fn(paths[i].targetInfo.adapterId, paths[i].targetInfo.id);
}

QString globalDxSettings() {
    QSettings s(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\DirectX\\UserGpuPreferences"), QSettings::NativeFormat);
    return s.value(QStringLiteral("DirectXUserGlobalSettings")).toString();
}
bool globalDxFlag(const QString& name) { return globalDxSettings().contains(name + QStringLiteral("=1")); }
bool setGlobalDxFlag(const QString& name, bool on) {
    QSettings s(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\DirectX\\UserGpuPreferences"), QSettings::NativeFormat);
    QString v = s.value(QStringLiteral("DirectXUserGlobalSettings")).toString();
    v.remove(QRegularExpression(name + QStringLiteral("=\\d;?")));
    v += QStringLiteral("%1=%2;").arg(name).arg(on ? 1 : 0);
    s.setValue(QStringLiteral("DirectXUserGlobalSettings"), v);
    s.sync();
    return s.status() == QSettings::NoError;
}
} // namespace

bool isWindows() { return true; }

bool hdrSupported() {
    bool any = false;
    forEachDisplay([&](LUID adapter, UINT32 id) {
        AdvancedColorInfo info{};
        info.header.type = static_cast<DISPLAYCONFIG_DEVICE_INFO_TYPE>(kGetAdvancedColorInfo);
        info.header.size = sizeof(info);
        info.header.adapterId = adapter;
        info.header.id = id;
        if (DisplayConfigGetDeviceInfo(&info.header) == ERROR_SUCCESS && (info.value & 1))
            any = true;
    });
    return any;
}

bool hdrEnabled() {
    bool any = false;
    forEachDisplay([&](LUID adapter, UINT32 id) {
        AdvancedColorInfo info{};
        info.header.type = static_cast<DISPLAYCONFIG_DEVICE_INFO_TYPE>(kGetAdvancedColorInfo);
        info.header.size = sizeof(info);
        info.header.adapterId = adapter;
        info.header.id = id;
        if (DisplayConfigGetDeviceInfo(&info.header) == ERROR_SUCCESS && (info.value & 2))
            any = true;
    });
    return any;
}

bool setHdr(bool on) {
    bool done = false;
    forEachDisplay([&](LUID adapter, UINT32 id) {
        AdvancedColorInfo info{};
        info.header.type = static_cast<DISPLAYCONFIG_DEVICE_INFO_TYPE>(kGetAdvancedColorInfo);
        info.header.size = sizeof(info);
        info.header.adapterId = adapter;
        info.header.id = id;
        if (DisplayConfigGetDeviceInfo(&info.header) != ERROR_SUCCESS || !(info.value & 1))
            return; // écran sans HDR
        AdvancedColorState st{};
        st.header.type = static_cast<DISPLAYCONFIG_DEVICE_INFO_TYPE>(kSetAdvancedColorState);
        st.header.size = sizeof(st);
        st.header.adapterId = adapter;
        st.header.id = id;
        st.value = on ? 1 : 0;
        if (DisplayConfigSetDeviceInfo(&st.header) == ERROR_SUCCESS)
            done = true;
    });
    return done;
}

bool autoHdr() { return globalDxFlag(QStringLiteral("AutoHDREnable")); }
bool setAutoHdr(bool on) { return setGlobalDxFlag(QStringLiteral("AutoHDREnable"), on); }
bool windowedOptimizations() { return globalDxFlag(QStringLiteral("SwapEffectUpgradeEnable")); }
bool setWindowedOptimizations(bool on) { return setGlobalDxFlag(QStringLiteral("SwapEffectUpgradeEnable"), on); }

bool gameMode() {
    QSettings s(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\GameBar"), QSettings::NativeFormat);
    return s.value(QStringLiteral("AutoGameModeEnabled"), 1).toInt() != 0; // activé par défaut sous Windows 10/11
}
bool setGameMode(bool on) {
    QSettings s(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\GameBar"), QSettings::NativeFormat);
    s.setValue(QStringLiteral("AutoGameModeEnabled"), on ? 1 : 0);
    s.sync();
    return s.status() == QSettings::NoError;
}

namespace {
// Raccourci de Lossless Scaling, lu dans ses réglages (Ctrl+Alt+S par défaut).
QVector<WORD> losslessHotkey() {
    QVector<WORD> keys;
    QString key = QStringLiteral("S"), mods = QStringLiteral("Alt Control");
    QFile f(losslessSettingsFile());
    if (f.open(QIODevice::ReadOnly)) {
        const QString xml = QString::fromUtf8(f.readAll());
        const auto k = QRegularExpression(QStringLiteral("<Hotkey>([^<]+)</Hotkey>")).match(xml);
        const auto m = QRegularExpression(QStringLiteral("<HotkeyModifierKeys>([^<]*)</HotkeyModifierKeys>")).match(xml);
        if (k.hasMatch())
            key = k.captured(1).trimmed();
        if (m.hasMatch())
            mods = m.captured(1);
    }
    if (mods.contains(QLatin1String("Control")))
        keys << VK_CONTROL;
    if (mods.contains(QLatin1String("Alt")))
        keys << VK_MENU;
    if (mods.contains(QLatin1String("Shift")))
        keys << VK_SHIFT;
    if (mods.contains(QLatin1String("Windows")))
        keys << VK_LWIN;
    if (key.size() == 1 && key[0].isLetterOrNumber())
        keys << WORD(key[0].toUpper().unicode());
    else if (key.startsWith(QLatin1Char('F')) && key.mid(1).toInt() >= 1 && key.mid(1).toInt() <= 24)
        keys << WORD(VK_F1 + key.mid(1).toInt() - 1);
    else if (key.startsWith(QLatin1Char('D')) && key.size() == 2 && key[1].isDigit()) // « D1 » : touche 1
        keys << WORD(key[1].unicode());
    else
        return {};
    return keys;
}

void pressKeys(const QVector<WORD>& keys) {
    std::vector<INPUT> in;
    for (WORD k : keys) {
        INPUT i{};
        i.type = INPUT_KEYBOARD;
        i.ki.wVk = k;
        in.push_back(i);
    }
    for (auto it = keys.crbegin(); it != keys.crend(); ++it) {
        INPUT i{};
        i.type = INPUT_KEYBOARD;
        i.ki.wVk = *it;
        i.ki.dwFlags = KEYEVENTF_KEYUP;
        in.push_back(i);
    }
    SendInput(UINT(in.size()), in.data(), sizeof(INPUT));
}

struct WindowsOf {
    DWORD pid;
    QVector<HWND> found;
};
BOOL CALLBACK collectWindows(HWND hwnd, LPARAM lp) {
    auto* w = reinterpret_cast<WindowsOf*>(lp);
    DWORD owner = 0;
    GetWindowThreadProcessId(hwnd, &owner);
    if (owner == w->pid && IsWindowVisible(hwnd) && !GetWindow(hwnd, GW_OWNER))
        w->found << hwnd;
    return TRUE;
}

qint64 pidOf(const QString& exeName) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE)
        return 0;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    qint64 pid = 0;
    for (BOOL ok = Process32FirstW(snap, &pe); ok && !pid; ok = Process32NextW(snap, &pe))
        if (QString::fromWCharArray(pe.szExeFile).compare(exeName, Qt::CaseInsensitive) == 0)
            pid = pe.th32ProcessID;
    CloseHandle(snap);
    return pid;
}

// Active Lossless Scaling tout seul : dès que la fenêtre du jeu est au premier plan, Hoshi appuie sur son raccourci.
void autoActivateLossless(qint64 root) {
    const QVector<WORD> keys = losslessHotkey();
    if (keys.isEmpty())
        return;
    auto attempt = std::make_shared<std::function<void(int)>>();
    *attempt = [root, keys, attempt](int left) {
        if (!g_sessionActive || left <= 0)
            return;
        // La fenêtre de Lossless Scaling, si elle vient de s'ouvrir, passe en réduit pour laisser la place au jeu.
        if (const qint64 lsPid = pidOf(QStringLiteral("LosslessScaling.exe"))) {
            WindowsOf w{DWORD(lsPid), {}};
            EnumWindows(collectWindows, reinterpret_cast<LPARAM>(&w));
            for (HWND h : w.found)
                if (!IsIconic(h))
                    ShowWindow(h, SW_MINIMIZE);
        }
        DWORD fgPid = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &fgPid);
        if (processTree(root).contains(fgPid)) {
            pressKeys(keys);
            qInfo("Lossless Scaling activé automatiquement");
            return;
        }
        QTimer::singleShot(2000, [attempt, left] { (*attempt)(left - 1); });
    };
    QTimer::singleShot(7000, [attempt] { (*attempt)(25); }); // le temps que le jeu ouvre sa fenêtre
}
} // namespace

void beginSession(qint64 pid) {
    endSession();
    g_sessionActive = true;
    if (priority() > 0 && pid > 0) {
        if (HANDLE h = OpenProcess(PROCESS_SET_INFORMATION, FALSE, DWORD(pid))) {
            SetPriorityClass(h, priority() == 2 ? HIGH_PRIORITY_CLASS : ABOVE_NORMAL_PRIORITY_CLASS);
            CloseHandle(h);
        }
    }
    if (powerPlan()) {
        // Mode d'alimentation « Hautes performances » le temps de la partie (s'il existe sur ce PC).
        QProcess p;
        p.start(QStringLiteral("powercfg"), {QStringLiteral("/getactivescheme")});
        if (p.waitForFinished(4000)) {
            const auto m = QRegularExpression(QStringLiteral("([0-9a-fA-F]{8}-[0-9a-fA-F-]{27})")).match(QString::fromLocal8Bit(p.readAllStandardOutput()));
            if (m.hasMatch() && m.captured(1).compare(QLatin1String("8c5e7fda-e8bf-4a96-9a85-a6e23a8c635c"), Qt::CaseInsensitive) != 0) {
                g_previousPlan = m.captured(1);
                QProcess::execute(QStringLiteral("powercfg"), {QStringLiteral("/setactive"), QStringLiteral("8c5e7fda-e8bf-4a96-9a85-a6e23a8c635c")});
            }
        }
    }
    if (hdrDuringPlay() && !hdrEnabled() && hdrSupported())
        g_hdrTurnedOn = setHdr(true);
    if (noSleep())
        SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED | ES_DISPLAY_REQUIRED);
    if (losslessWithGames() && losslessAutoActivate() && !losslessPath().isEmpty())
        autoActivateLossless(pid);
}

QSet<qint64> processTree(qint64 root) {
    QSet<qint64> tree;
    if (root <= 0)
        return tree;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE)
        return tree;
    QHash<qint64, qint64> parent;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    for (BOOL ok = Process32FirstW(snap, &pe); ok; ok = Process32NextW(snap, &pe))
        parent.insert(pe.th32ProcessID, pe.th32ParentProcessID);
    CloseHandle(snap);
    tree.insert(root);
    for (bool grew = true; grew;) { // descendants : le jeu est parfois lancé par l'émulateur ou un lanceur
        grew = false;
        for (auto it = parent.cbegin(); it != parent.cend(); ++it)
            if (!tree.contains(it.key()) && tree.contains(it.value())) {
                tree.insert(it.key());
                grew = true;
            }
    }
    return tree;
}

void startTools(int gpuTier, int screenHeight) {
    // Outils « pour tous les jeux », lancés juste avant le jeu s'ils ne tournent pas déjà. Ils restent ouverts ensuite.
    if (magpieWithGames()) {
        const QString exe = magpiePath();
        if (!exe.isEmpty() && !processRunning(QFileInfo(exe).fileName()))
            QProcess::startDetached(exe, {}, QFileInfo(exe).absolutePath());
    }
    if (losslessWithGames()) {
        const QString exe = losslessPath();
        if (!exe.isEmpty() && !processRunning(QFileInfo(exe).fileName())) {
            if (losslessAutoConfig()) {
                const QString summary = configureLossless(gpuTier, screenHeight, hdrEnabled());
                qInfo("Lossless Scaling : %s", qUtf8Printable(summary));
            }
            QProcess::startDetached(exe, {}, QFileInfo(exe).absolutePath());
        }
    }
}

void endSession() {
    if (!g_sessionActive)
        return;
    g_sessionActive = false;
    if (!g_previousPlan.isEmpty()) {
        QProcess::execute(QStringLiteral("powercfg"), {QStringLiteral("/setactive"), g_previousPlan});
        g_previousPlan.clear();
    }
    if (g_hdrTurnedOn) {
        setHdr(false);
        g_hdrTurnedOn = false;
    }
    SetThreadExecutionState(ES_CONTINUOUS);
}

namespace {
struct Pdh {
    PDH_HQUERY query = nullptr;
    PDH_HCOUNTER gpu = nullptr, vram = nullptr, thermal = nullptr;
    bool ok = false;
    Pdh() {
        if (PdhOpenQueryW(nullptr, 0, &query) != ERROR_SUCCESS)
            return;
        PdhAddEnglishCounterW(query, L"\\GPU Engine(*engtype_3D)\\Utilization Percentage", 0, &gpu);
        PdhAddEnglishCounterW(query, L"\\GPU Adapter Memory(*)\\Dedicated Usage", 0, &vram);
        PdhAddEnglishCounterW(query, L"\\Thermal Zone Information(*)\\High Precision Temperature", 0, &thermal);
        PdhCollectQueryData(query);
        ok = true;
    }
    double sum(PDH_HCOUNTER c, bool maxOnly) {
        if (!c)
            return -1;
        DWORD size = 0, count = 0;
        if (PdhGetFormattedCounterArrayW(c, PDH_FMT_DOUBLE, &size, &count, nullptr) != PDH_MORE_DATA)
            return -1;
        std::vector<BYTE> buf(size);
        auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(buf.data());
        if (PdhGetFormattedCounterArrayW(c, PDH_FMT_DOUBLE, &size, &count, items) != ERROR_SUCCESS)
            return -1;
        double total = 0, best = 0;
        for (DWORD i = 0; i < count; ++i) {
            total += items[i].FmtValue.doubleValue;
            best = qMax(best, items[i].FmtValue.doubleValue);
        }
        return maxOnly ? best : total;
    }
};

// Température et charge de la carte graphique, lues dans le pilote (sans droits administrateur).
//  - NVIDIA : NVML (nvml.dll, livré avec le pilote) ;
//  - AMD : ADL (atiadlxx.dll), capteurs « PMLog » des Radeon récentes.
struct GpuSensors {
    // NVML
    using NvmlInit = int (*)();
    using NvmlCount = int (*)(unsigned*);
    using NvmlHandle = int (*)(unsigned, void**);
    using NvmlTemp = int (*)(void*, int, unsigned*);
    struct NvmlUtil { unsigned gpu, memory; };
    using NvmlUtilFn = int (*)(void*, NvmlUtil*);
    HMODULE nvml = nullptr;
    void* nvDevice = nullptr;
    NvmlTemp nvTemp = nullptr;
    NvmlUtilFn nvUtil = nullptr;
    // ADL
    using AdlMalloc = void* (__stdcall*)(int);
    using AdlCreate = int (*)(AdlMalloc, int, void**);
    using AdlCount = int (*)(void*, int*);
    using AdlActive = int (*)(void*, int, int*);
    struct AdlSensor { int supported; int value; };
    struct AdlLog { int size; AdlSensor sensors[256]; };
    using AdlQuery = int (*)(void*, int, AdlLog*);
    HMODULE adl = nullptr;
    void* adlCtx = nullptr;
    AdlQuery adlQuery = nullptr;
    int adlAdapter = -1;

    static void* __stdcall adlAlloc(int size) { return malloc(size_t(size)); }

    GpuSensors() {
        nvml = LoadLibraryW(L"nvml.dll");
        if (!nvml)
            nvml = LoadLibraryW(L"C:\\Program Files\\NVIDIA Corporation\\NVSMI\\nvml.dll");
        if (nvml) {
            auto init = reinterpret_cast<NvmlInit>(reinterpret_cast<void*>(GetProcAddress(nvml, "nvmlInit_v2")));
            auto handle = reinterpret_cast<NvmlHandle>(reinterpret_cast<void*>(GetProcAddress(nvml, "nvmlDeviceGetHandleByIndex_v2")));
            nvTemp = reinterpret_cast<NvmlTemp>(reinterpret_cast<void*>(GetProcAddress(nvml, "nvmlDeviceGetTemperature")));
            nvUtil = reinterpret_cast<NvmlUtilFn>(reinterpret_cast<void*>(GetProcAddress(nvml, "nvmlDeviceGetUtilizationRates")));
            if (!init || !handle || !nvTemp || init() != 0 || handle(0, &nvDevice) != 0)
                nvDevice = nullptr;
        }
        if (!nvDevice) {
            adl = LoadLibraryW(L"atiadlxx.dll");
            if (adl) {
                auto create = reinterpret_cast<AdlCreate>(reinterpret_cast<void*>(GetProcAddress(adl, "ADL2_Main_Control_Create")));
                auto count = reinterpret_cast<AdlCount>(reinterpret_cast<void*>(GetProcAddress(adl, "ADL2_Adapter_NumberOfAdapters_Get")));
                auto active = reinterpret_cast<AdlActive>(reinterpret_cast<void*>(GetProcAddress(adl, "ADL2_Adapter_Active_Get")));
                adlQuery = reinterpret_cast<AdlQuery>(reinterpret_cast<void*>(GetProcAddress(adl, "ADL2_New_QueryPMLogData_Get")));
                int n = 0;
                if (create && count && active && adlQuery && create(adlAlloc, 1, &adlCtx) == 0 && count(adlCtx, &n) == 0) {
                    for (int i = 0; i < n && adlAdapter < 0; ++i) {
                        int on = 0;
                        AdlLog log{};
                        log.size = sizeof(log);
                        if (active(adlCtx, i, &on) == 0 && on && adlQuery(adlCtx, i, &log) == 0)
                            adlAdapter = i;
                    }
                }
            }
        }
    }
    double temperature() {
        if (nvDevice) {
            unsigned t = 0;
            if (nvTemp(nvDevice, 0 /* NVML_TEMPERATURE_GPU */, &t) == 0 && t > 0 && t < 130)
                return t;
        }
        if (adlAdapter >= 0) {
            AdlLog log{};
            log.size = sizeof(log);
            if (adlQuery(adlCtx, adlAdapter, &log) == 0) {
                // 8 = température « edge », 27 = point chaud ; on garde une valeur plausible.
                for (int idx : {8, 27}) {
                    const AdlSensor& sn = log.sensors[idx];
                    if (sn.supported && sn.value > 10 && sn.value < 130)
                        return sn.value;
                }
            }
        }
        return -1;
    }
    double utilization() {
        if (nvDevice && nvUtil) {
            NvmlUtil u{};
            if (nvUtil(nvDevice, &u) == 0 && u.gpu <= 100)
                return u.gpu;
        }
        return -1;
    }
};

struct TitleSearch {
    DWORD pid;
    QString title;
};
BOOL CALLBACK findTitle(HWND hwnd, LPARAM lp) {
    auto* s = reinterpret_cast<TitleSearch*>(lp);
    DWORD owner = 0;
    GetWindowThreadProcessId(hwnd, &owner);
    if (owner != s->pid || !IsWindowVisible(hwnd))
        return TRUE;
    wchar_t buf[512] = {};
    if (GetWindowTextW(hwnd, buf, 511) > 0) {
        const QString t = QString::fromWCharArray(buf);
        if (t.contains(QLatin1String("fps"), Qt::CaseInsensitive)) {
            s->title = t;
            return FALSE;
        }
        if (s->title.isEmpty())
            s->title = t;
    }
    return TRUE;
}
} // namespace

Sample sample(qint64 pid) {
    Sample s;
    static ULONGLONG lastIdle = 0, lastTotal = 0;
    FILETIME idle, kernel, user;
    if (GetSystemTimes(&idle, &kernel, &user)) {
        auto u64 = [](const FILETIME& f) { return (ULONGLONG(f.dwHighDateTime) << 32) | f.dwLowDateTime; };
        const ULONGLONG i = u64(idle), total = u64(kernel) + u64(user);
        if (lastTotal && total > lastTotal)
            s.cpu = 100.0 * (1.0 - double(i - lastIdle) / double(total - lastTotal));
        lastIdle = i;
        lastTotal = total;
    }
    MEMORYSTATUSEX mem{};
    mem.dwLength = sizeof(mem);
    if (GlobalMemoryStatusEx(&mem)) {
        s.ramTotalGb = mem.ullTotalPhys / 1073741824.0;
        s.ramUsedGb = (mem.ullTotalPhys - mem.ullAvailPhys) / 1073741824.0;
    }
    static Pdh pdh;
    if (pdh.ok && PdhCollectQueryData(pdh.query) == ERROR_SUCCESS) {
        const double g = pdh.sum(pdh.gpu, false);
        if (g >= 0)
            s.gpu = qMin(100.0, g);
        const double v = pdh.sum(pdh.vram, true);
        if (v >= 0)
            s.vramUsedGb = v / 1073741824.0;
        // Zones thermiques ACPI (en dixièmes de kelvin) : la plus chaude, si la valeur est vraisemblable.
        const double tz = pdh.sum(pdh.thermal, true);
        if (tz > 0) {
            const double c = tz / 10.0 - 273.15;
            if (c > 20 && c < 115 && qAbs(c - 27.85) > 0.2) // 27,8 °C fixe : zone factice de certains PC
                s.cpuTemp = c;
        }
    }
    static GpuSensors gpuSensors;
    s.gpuTemp = gpuSensors.temperature();
    if (const double u = gpuSensors.utilization(); u >= 0)
        s.gpu = u; // le pilote NVIDIA donne la charge exacte
    if (pid > 0) {
        // FPS : beaucoup d'émulateurs l'écrivent dans le titre de leur fenêtre (Cemu, mGBA…).
        TitleSearch ts{DWORD(pid), QString()};
        EnumWindows(findTitle, reinterpret_cast<LPARAM>(&ts));
        static const QRegularExpression re(QStringLiteral("(?:FPS[:\\s]*(\\d+(?:[.,]\\d+)?))|(?:(\\d+(?:[.,]\\d+)?)\\s*fps)"),
                                           QRegularExpression::CaseInsensitiveOption);
        const auto m = re.match(ts.title);
        if (m.hasMatch())
            s.fps = (m.captured(1).isEmpty() ? m.captured(2) : m.captured(1)).replace(QLatin1Char(','), QLatin1Char('.')).toDouble();
    }
    return s;
}

#else // ------------------------------------------------------------------------- autres systèmes
bool isWindows() { return false; }
bool hdrSupported() { return false; }
bool hdrEnabled() { return false; }
bool setHdr(bool) { return false; }
bool autoHdr() { return false; }
bool setAutoHdr(bool) { return false; }
bool windowedOptimizations() { return false; }
bool setWindowedOptimizations(bool) { return false; }
bool gameMode() { return false; }
bool setGameMode(bool) { return false; }
void beginSession(qint64) { g_sessionActive = true; }
void startTools(int, int) {}
QSet<qint64> processTree(qint64 root) { return {root}; }
void endSession() { g_sessionActive = false; }

Sample sample(qint64) {
    Sample s;
    QFile stat(QStringLiteral("/proc/stat"));
    if (stat.open(QIODevice::ReadOnly)) {
        const QList<QByteArray> f = stat.readLine().simplified().split(' ');
        if (f.size() > 5) {
            static double lastIdle = 0, lastTotal = 0;
            double total = 0;
            for (int i = 1; i < f.size(); ++i)
                total += f[i].toDouble();
            const double idle = f[4].toDouble() + (f.size() > 5 ? f[5].toDouble() : 0);
            if (lastTotal > 0 && total > lastTotal)
                s.cpu = 100.0 * (1.0 - (idle - lastIdle) / (total - lastTotal));
            lastIdle = idle;
            lastTotal = total;
        }
    }
    QFile mem(QStringLiteral("/proc/meminfo"));
    if (mem.open(QIODevice::ReadOnly)) {
        const QString all = QString::fromUtf8(mem.readAll());
        const auto t = QRegularExpression(QStringLiteral("MemTotal:\\s+(\\d+)")).match(all);
        const auto a = QRegularExpression(QStringLiteral("MemAvailable:\\s+(\\d+)")).match(all);
        if (t.hasMatch() && a.hasMatch()) {
            s.ramTotalGb = t.captured(1).toDouble() / 1048576.0;
            s.ramUsedGb = (t.captured(1).toDouble() - a.captured(1).toDouble()) / 1048576.0;
        }
    }
    // Températures : capteurs hwmon du noyau (processeur AMD/Intel, carte AMD).
    for (const QFileInfo& hw : QDir(QStringLiteral("/sys/class/hwmon")).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        QFile nameFile(hw.absoluteFilePath() + QStringLiteral("/name"));
        QFile temp(hw.absoluteFilePath() + QStringLiteral("/temp1_input"));
        if (!nameFile.open(QIODevice::ReadOnly) || !temp.open(QIODevice::ReadOnly))
            continue;
        const QByteArray name = nameFile.readAll().trimmed();
        const double c = temp.readAll().trimmed().toDouble() / 1000.0;
        if (c <= 0 || c > 130)
            continue;
        if (name == "k10temp" || name == "coretemp" || name == "zenpower")
            s.cpuTemp = c;
        else if (name == "amdgpu" || name == "nouveau")
            s.gpuTemp = c;
    }
    return s;
}
#endif

} // namespace GameBoost
