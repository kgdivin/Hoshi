#include "FpsMonitor.h"

#include "GameBoost.h"
#include "Net.h"
#include "Paths.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QTimer>
#include <QUrl>
#include <QWindow>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <cstring>

#ifdef Q_OS_WIN
#include <windows.h>
#include <lm.h>
#include <objbase.h>
#include <sddl.h>
#include <shellapi.h>
#include <string>
#endif

namespace {
constexpr int kBuckets = 4000;      // histogramme des temps par image : 0,05 ms par case, jusqu'à 200 ms
constexpr double kPerMs = 20.0;
const QString kSession = QStringLiteral("HoshiFPS");

// Programmes qui affichent des images sans être le jeu : jamais retenus comme source du FPS.
bool ignoredApp(const QString& app) {
    static const QStringList names = {QStringLiteral("dwm.exe"), QStringLiteral("explorer.exe"), QStringLiteral("hoshi.exe"),
                                      QStringLiteral("msedgewebview2.exe"), QStringLiteral("chrome.exe"), QStringLiteral("msedge.exe"),
                                      QStringLiteral("firefox.exe"), QStringLiteral("discord.exe"), QStringLiteral("steamwebhelper.exe"),
                                      QStringLiteral("textinputhost.exe"), QStringLiteral("searchhost.exe"), QStringLiteral("startmenuexperiencehost.exe"),
                                      QStringLiteral("presentmon.exe"), QStringLiteral("<unknown>"), QStringLiteral("magpie.exe"),
                                      QStringLiteral("losslessscaling.exe"), QStringLiteral("nvidia overlay.exe"), QStringLiteral("gamebar.exe")};
    return names.contains(app.toLower());
}

#ifdef Q_OS_WIN
// --- Droits Windows ------------------------------------------------------------------------------
// Groupe « Utilisateurs du journal de performances » (S-1-5-32-559). Son nom change avec la langue de
// Windows : on le désigne toujours par son identifiant.
bool perfLogSid(BYTE (&sid)[SECURITY_MAX_SID_SIZE]) {
    DWORD size = sizeof(sid);
    return CreateWellKnownSid(WinBuiltinPerfLoggingUsersSid, nullptr, sid, &size);
}

std::wstring perfLogGroupName() {
    BYTE sid[SECURITY_MAX_SID_SIZE];
    if (!perfLogSid(sid))
        return {};
    wchar_t name[256], domain[256];
    DWORD nl = 256, dl = 256;
    SID_NAME_USE use;
    if (!LookupAccountSidW(nullptr, sid, name, &nl, domain, &dl, &use))
        return {};
    return name;
}

// Identifiant (SID) du compte de cette session, sous forme de texte (« S-1-5-21-… »).
QString currentUserSid() {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
        return {};
    DWORD len = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &len);
    QByteArray buf(int(len), 0);
    QString out;
    if (len && GetTokenInformation(token, TokenUser, buf.data(), len, &len)) {
        LPWSTR text = nullptr;
        if (ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(buf.data())->User.Sid, &text)) {
            out = QString::fromWCharArray(text);
            LocalFree(text);
        }
    }
    CloseHandle(token);
    return out;
}

bool tokenElevated() {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
        return false;
    TOKEN_ELEVATION el{};
    DWORD len = 0;
    const bool ok = GetTokenInformation(token, TokenElevation, &el, sizeof(el), &len) && el.TokenIsElevated;
    CloseHandle(token);
    return ok;
}

// Le compte est-il dans le groupe (même si la session ouverte ne le sait pas encore) ?
bool accountInPerfLog() {
    const std::wstring group = perfLogGroupName();
    const QString sidText = currentUserSid();
    if (group.empty() || sidText.isEmpty())
        return false;
    PSID user = nullptr;
    if (!ConvertStringSidToSidW(reinterpret_cast<LPCWSTR>(sidText.utf16()), &user))
        return false;
    bool found = false;
    LOCALGROUP_MEMBERS_INFO_0* members = nullptr;
    DWORD read = 0, total = 0;
    if (NetLocalGroupGetMembers(nullptr, group.c_str(), 0, reinterpret_cast<LPBYTE*>(&members), MAX_PREFERRED_LENGTH, &read, &total, nullptr) ==
            NERR_Success &&
        members) {
        for (DWORD i = 0; i < read && !found; ++i)
            found = members[i].lgrmi0_sid && EqualSid(members[i].lgrmi0_sid, user);
        NetApiBufferFree(members);
    }
    LocalFree(user);
    return found;
}

// Relance Hoshi.exe avec les droits d'administrateur (fenêtre de Windows). Renvoie le code de sortie si
// wait, 0 sinon ; 1223 si la fenêtre a été refusée.
int runElevated(const QString& args, bool wait, quintptr parent) {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    const std::wstring file = QDir::toNativeSeparators(QCoreApplication::applicationFilePath()).toStdWString();
    const std::wstring params = args.toStdWString();
    SHELLEXECUTEINFOW sei{};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
    sei.hwnd = reinterpret_cast<HWND>(parent);
    sei.lpVerb = L"runas";
    sei.lpFile = file.c_str();
    sei.lpParameters = params.c_str();
    sei.nShow = SW_HIDE;
    int rc = 0;
    if (!ShellExecuteExW(&sei)) {
        rc = int(GetLastError());
        if (rc == 0)
            rc = ERROR_CANCELLED;
    } else if (sei.hProcess) {
        if (wait) {
            if (WaitForSingleObject(sei.hProcess, 30000) == WAIT_OBJECT_0) {
                DWORD code = 1;
                GetExitCodeProcess(sei.hProcess, &code);
                rc = int(code);
            } else {
                rc = int(WAIT_TIMEOUT);
            }
        }
        CloseHandle(sei.hProcess);
    }
    if (SUCCEEDED(com))
        CoUninitialize();
    return rc;
}

quintptr parentWindow() {
    QWindow* w = QGuiApplication::focusWindow();
    return w ? quintptr(w->winId()) : 0;
}

// --- Programmes élevés (Hoshi.exe --grant-perflog / --presentmon-admin) -----------------------------
// Ajoute le compte au groupe, par les fonctions de Windows (pas de PowerShell : son module change d'une
// version à l'autre et échoue sur certains comptes). Déjà membre : c'est un succès.
int grantPerfLog(const wchar_t* sidText) {
    PSID user = nullptr;
    if (!ConvertStringSidToSidW(sidText, &user))
        return int(GetLastError());
    const std::wstring group = perfLogGroupName();
    if (group.empty()) {
        LocalFree(user);
        return ERROR_NO_SUCH_ALIAS;
    }
    LOCALGROUP_MEMBERS_INFO_0 m0{user};
    NET_API_STATUS st = NetLocalGroupAddMembers(nullptr, group.c_str(), 0, reinterpret_cast<LPBYTE>(&m0), 1);
    if (st == ERROR_MEMBER_IN_ALIAS)
        st = NERR_Success;
    if (st != NERR_Success) {
        // Repli par le nom « DOMAINE\nom » (comptes Microsoft ou Azure AD selon les versions de Windows).
        wchar_t name[256], domain[256];
        DWORD nl = 256, dl = 256;
        SID_NAME_USE use;
        if (LookupAccountSidW(nullptr, user, name, &nl, domain, &dl, &use)) {
            std::wstring full = std::wstring(domain) + L"\\" + name;
            LOCALGROUP_MEMBERS_INFO_3 m3{const_cast<LPWSTR>(full.c_str())};
            const NET_API_STATUS st3 = NetLocalGroupAddMembers(nullptr, group.c_str(), 3, reinterpret_cast<LPBYTE>(&m3), 1);
            if (st3 == NERR_Success || st3 == ERROR_MEMBER_IN_ALIAS)
                st = NERR_Success;
        }
    }
    LocalFree(user);
    return int(st);
}

struct WatchCtx {
    HANDLE hoshi = nullptr;
    HANDLE pm = nullptr;
    std::wstring stopFile;
    std::wstring presentMon;
};

void terminateSession(const std::wstring& exe) {
    std::wstring cmd = L"\"" + exe + L"\" --terminate_existing_session --session_name HoshiFPS";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, 5000);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}

// Surveille Hoshi et le fichier « .stop » : à la fin, la session de mesure est arrêtée proprement.
DWORD WINAPI watchPresentMon(LPVOID param) {
    auto* c = static_cast<WatchCtx*>(param);
    for (;;) {
        HANDLE hs[2] = {c->pm, c->hoshi};
        const DWORD r = WaitForMultipleObjects(c->hoshi ? 2 : 1, hs, FALSE, 400);
        if (r == WAIT_OBJECT_0)
            return 0; // PresentMon s'est arrêté de lui-même
        if (r != WAIT_TIMEOUT || GetFileAttributesW(c->stopFile.c_str()) != INVALID_FILE_ATTRIBUTES)
            break;
    }
    terminateSession(c->presentMon);
    if (WaitForSingleObject(c->pm, 3000) != WAIT_OBJECT_0)
        TerminateProcess(c->pm, 0);
    return 0;
}

int presentMonOnce(const std::wstring& exe, const std::wstring& args, HANDLE hoshi, const std::wstring& stopFile, HANDLE out, DWORD* elapsedMs,
                   qint64* bytes) {
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE rd = nullptr, wr = nullptr;
    if (!CreatePipe(&rd, &wr, &sa, 1 << 16))
        return int(GetLastError());
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    HANDLE nul = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
    std::wstring cmd = L"\"" + exe + L"\" " + args;
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = wr;
    si.hStdError = nul != INVALID_HANDLE_VALUE ? nul : nullptr;
    PROCESS_INFORMATION pi{};
    const DWORD started = GetTickCount();
    const BOOL ok = CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    CloseHandle(wr);
    if (nul != INVALID_HANDLE_VALUE)
        CloseHandle(nul);
    if (!ok) {
        CloseHandle(rd);
        return int(GetLastError());
    }
    WatchCtx ctx;
    ctx.hoshi = hoshi;
    ctx.pm = pi.hProcess;
    ctx.stopFile = stopFile;
    ctx.presentMon = exe;
    HANDLE watcher = CreateThread(nullptr, 0, watchPresentMon, &ctx, 0, nullptr);
    char buf[1 << 16];
    DWORD n = 0, written = 0;
    while (ReadFile(rd, buf, sizeof(buf), &n, nullptr) && n > 0) {
        WriteFile(out, buf, n, &written, nullptr); // écrit tel quel : Hoshi lit le fichier pendant qu'il grandit
        *bytes += n;
    }
    CloseHandle(rd);
    WaitForSingleObject(pi.hProcess, 5000);
    if (watcher) {
        WaitForSingleObject(watcher, 10000);
        CloseHandle(watcher);
    }
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    *elapsedMs = GetTickCount() - started;
    return int(code);
}

int presentMonElevated(const wchar_t* exe, DWORD hoshiPid, const wchar_t* csv) {
    HANDLE hoshi = OpenProcess(SYNCHRONIZE, FALSE, hoshiPid);
    const std::wstring stopFile = std::wstring(csv) + L".stop";
    HANDLE out = CreateFileW(csv, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (out == INVALID_HANDLE_VALUE) {
        if (hoshi)
            CloseHandle(hoshi);
        return int(GetLastError());
    }
    DWORD elapsed = 0;
    qint64 bytes = 0;
    int rc = presentMonOnce(exe, L"--output_stdout --no_console_stats --stop_existing_session --session_name HoshiFPS --v1_metrics", hoshi, stopFile, out,
                            &elapsed, &bytes);
    // Ancienne version de PresentMon (option inconnue) : nouvel essai avec le strict minimum.
    if (elapsed < 4000 && bytes == 0 && GetFileAttributesW(stopFile.c_str()) == INVALID_FILE_ATTRIBUTES)
        rc = presentMonOnce(exe, L"--output_stdout --stop_existing_session --session_name HoshiFPS", hoshi, stopFile, out, &elapsed, &bytes);
    CloseHandle(out);
    if (hoshi)
        CloseHandle(hoshi);
    DeleteFileW(csv);
    DeleteFileW(stopFile.c_str());
    return rc;
}
#endif
} // namespace

FpsMonitor& FpsMonitor::instance() {
    static FpsMonitor m;
    return m;
}

int FpsMonitor::helperMain(int argc, char* argv[], bool* handled) {
    *handled = false;
#ifdef Q_OS_WIN
    if (argc < 2)
        return 0;
    const bool grant = std::strcmp(argv[1], "--grant-perflog") == 0;
    const bool pm = std::strcmp(argv[1], "--presentmon-admin") == 0;
    if (!grant && !pm)
        return 0;
    *handled = true;
    int wargc = 0;
    LPWSTR* wargv = CommandLineToArgvW(GetCommandLineW(), &wargc); // chemins avec accents : en Unicode
    int rc = ERROR_INVALID_PARAMETER;
    if (wargv && grant && wargc >= 3)
        rc = grantPerfLog(wargv[2]);
    else if (wargv && pm && wargc >= 5)
        rc = presentMonElevated(wargv[2], DWORD(wcstoul(wargv[3], nullptr, 10)), wargv[4]);
    if (wargv)
        LocalFree(wargv);
    return rc;
#else
    Q_UNUSED(argc);
    Q_UNUSED(argv);
    return 0;
#endif
}

// --- Installation et droits ------------------------------------------------------------------------
QString FpsMonitor::presentMonPath() {
    const QString exe = Paths::toolsDir() + QStringLiteral("/PresentMon/PresentMon.exe");
    return QFileInfo(exe).isFile() ? exe : QString();
}

FpsMonitor::Access FpsMonitor::access() {
    // Aide au développement : HOSHI_FPS_ACCESS=missing ou logoff montre ces états sans toucher à Windows.
    if (const QString force = qEnvironmentVariable("HOSHI_FPS_ACCESS"); !force.isEmpty())
        return force == QLatin1String("logoff") ? Access::NeedsLogoff : force == QLatin1String("granted") ? Access::Granted : Access::Missing;
#ifdef Q_OS_WIN
    BYTE sid[SECURITY_MAX_SID_SIZE];
    if (!perfLogSid(sid))
        return Access::Missing;
    BOOL member = FALSE;
    if ((CheckTokenMembership(nullptr, sid, &member) && member) || tokenElevated())
        return Access::Granted;
    return accountInPerfLog() ? Access::NeedsLogoff : Access::Missing;
#else
    return Access::Missing;
#endif
}

void FpsMonitor::requestAccess() {
    if (m_requesting)
        return;
#ifdef Q_OS_WIN
    const QString sid = currentUserSid();
    if (sid.isEmpty()) {
        emit accessFinished(ERROR_INVALID_SID);
        return;
    }
    m_requesting = true;
    const quintptr parent = parentWindow();
    auto* w = new QFutureWatcher<int>(this);
    connect(w, &QFutureWatcher<int>::finished, this, [this, w] {
        const int code = w->result();
        w->deleteLater();
        m_requesting = false;
        qInfo("Autorisation des FPS (groupe des journaux de performances) : code %d", code);
        emit accessFinished(code);
    });
    w->setFuture(QtConcurrent::run([sid, parent] { return runElevated(QStringLiteral("--grant-perflog ") + sid, true, parent); }));
#else
    emit accessFinished(1);
#endif
}

void FpsMonitor::installPresentMon() {
    if (m_installing)
        return;
    m_installing = true;
    // Dernière version officielle : l'application console « PresentMon-x.y.z-x64.exe ».
    const QUrl api(QStringLiteral("https://api.github.com/repos/GameTechDev/PresentMon/releases?per_page=8"));
    Net::instance().get(api, this, [this](bool ok, const QByteArray& data, const QString& err) {
        if (!ok) {
            m_installing = false;
            emit installFinished(false, tr("Impossible de joindre GitHub : %1").arg(err));
            return;
        }
        static const QRegularExpression re(QStringLiteral("(?i)^PresentMon-[\\d.]+-x64\\.exe$"));
        QString url, version;
        for (const QJsonValue rv : QJsonDocument::fromJson(data).array()) {
            const QJsonObject rel = rv.toObject();
            if (rel.value(QStringLiteral("draft")).toBool() || rel.value(QStringLiteral("prerelease")).toBool())
                continue;
            for (const QJsonValue av : rel.value(QStringLiteral("assets")).toArray()) {
                const QJsonObject a = av.toObject();
                if (re.match(a.value(QStringLiteral("name")).toString()).hasMatch()) {
                    url = a.value(QStringLiteral("browser_download_url")).toString();
                    version = rel.value(QStringLiteral("tag_name")).toString();
                    break;
                }
            }
            if (!url.isEmpty())
                break;
        }
        if (url.isEmpty()) {
            m_installing = false;
            emit installFinished(false, tr("Aucune version de PresentMon pour Windows trouvée."));
            return;
        }
        const QString dir = Paths::toolsDir() + QStringLiteral("/PresentMon");
        QDir().mkpath(dir);
        const QString part = dir + QStringLiteral("/PresentMon.exe.part");
        Net::instance().download(QUrl(url), part, this, {}, [this, dir, part, version](bool ok, const QString& err) {
            m_installing = false;
            if (!ok) {
                QFile::remove(part);
                emit installFinished(false, tr("Téléchargement de PresentMon impossible : %1").arg(err));
                return;
            }
            QFile::remove(dir + QStringLiteral("/PresentMon.exe"));
            QFile::rename(part, dir + QStringLiteral("/PresentMon.exe"));
            QFile v(dir + QStringLiteral("/version.txt"));
            if (v.open(QIODevice::WriteOnly))
                v.write(version.toUtf8());
            emit installFinished(true, tr("PresentMon %1 est installé.").arg(version));
        });
    });
}

// --- Mesure ------------------------------------------------------------------------------------------
void FpsMonitor::start(qint64 rootPid) {
    stop();
    m_root = rootPid;
    m_stats = Stats();
    m_hist.fill(0, kBuckets);
    m_totalFrames = m_totalMs = 0;
    m_window.clear();
    m_apps.clear();
    m_gamePid = 0;
    m_tree.clear();
    m_treeAge.invalidate();
    m_colPid = m_colApp = m_colMs = -1;
    m_buffer.clear();
    m_clock.start();
    if (!m_timer) {
        m_timer = new QTimer(this);
        m_timer->setInterval(1000);
        connect(m_timer, &QTimer::timeout, this, &FpsMonitor::tick);
    }
    m_timer->start();
    const QString exe = presentMonPath();
    if (exe.isEmpty() || rootPid <= 0)
        return;
    if (access() != Access::Granted) {
        // Sans le groupe Windows, PresentMon s'arrêterait aussitôt : mode administrateur s'il est choisi,
        // sinon FPS du titre de la fenêtre.
        if (GameBoost::fpsAdmin())
            startElevated(exe);
        return;
    }
    m_proc = new QProcess(this);
    m_proc->setProcessChannelMode(QProcess::SeparateChannels);
    connect(m_proc, &QProcess::readyReadStandardOutput, this, &FpsMonitor::onOutput);
    QElapsedTimer* started = new QElapsedTimer;
    started->start();
    connect(m_proc, &QProcess::finished, this, [this, exe, started](int code, QProcess::ExitStatus) {
        const QString err = QString::fromLocal8Bit(m_proc->readAllStandardError()).simplified().left(300);
        const bool quick = started->elapsed() < 4000;
        delete started;
        qWarning("PresentMon s'est arrêté (code %d) : %s", code, qUtf8Printable(err));
        m_proc->deleteLater();
        m_proc = nullptr;
        // Option inconnue d'une autre version : nouvel essai avec le strict minimum.
        if (quick && !m_retried && !err.contains(QLatin1String("access"), Qt::CaseInsensitive)) {
            m_retried = true;
            m_proc = new QProcess(this);
            m_colPid = m_colApp = m_colMs = -1;
            m_buffer.clear();
            connect(m_proc, &QProcess::readyReadStandardOutput, this, &FpsMonitor::onOutput);
            m_proc->start(exe, {QStringLiteral("--output_stdout"), QStringLiteral("--stop_existing_session"), QStringLiteral("--session_name"), kSession});
        }
    });
    m_retried = false;
    // Toutes les applications : le jeu est souvent un processus enfant de l'émulateur ou du lanceur.
    m_proc->start(exe, {QStringLiteral("--output_stdout"), QStringLiteral("--no_console_stats"), QStringLiteral("--stop_existing_session"),
                        QStringLiteral("--session_name"), kSession, QStringLiteral("--v1_metrics")});
}

bool FpsMonitor::startElevated(const QString& exe) {
#ifdef Q_OS_WIN
    m_elevatedFile = QDir::tempPath() + QStringLiteral("/hoshi-fps-%1.csv").arg(QCoreApplication::applicationPid());
    QFile::remove(m_elevatedFile + QStringLiteral(".stop"));
    m_elevated = true;
    const QString args = QStringLiteral("--presentmon-admin \"%1\" %2 \"%3\"")
                             .arg(QDir::toNativeSeparators(exe))
                             .arg(QCoreApplication::applicationPid())
                             .arg(QDir::toNativeSeparators(m_elevatedFile));
    const quintptr parent = parentWindow();
    auto* w = new QFutureWatcher<int>(this);
    connect(w, &QFutureWatcher<int>::finished, this, [this, w] {
        const int code = w->result();
        w->deleteLater();
        if (code == ERROR_CANCELLED) {
            qInfo("Mesure des FPS en administrateur refusée pour cette partie");
            emit notice(tr("FPS de tous les jeux : accès refusé pour cette partie, Hoshi garde le FPS de l'émulateur."), false);
        } else if (code != 0) {
            qWarning("Mesure des FPS en administrateur impossible : code %d", code);
        }
    });
    w->setFuture(QtConcurrent::run([args, parent] { return runElevated(args, false, parent); }));
    return true;
#else
    Q_UNUSED(exe);
    return false;
#endif
}

void FpsMonitor::stopElevated() {
    if (!m_elevated)
        return;
    m_elevated = false;
    m_tail.close();
    QFile stopFile(m_elevatedFile + QStringLiteral(".stop")); // le programme élevé arrête la mesure et efface ses fichiers
    if (stopFile.open(QIODevice::WriteOnly))
        stopFile.close();
}

void FpsMonitor::stop() {
    if (m_timer)
        m_timer->stop();
    stopElevated();
    if (m_proc) {
        m_proc->disconnect(this);
        m_proc->kill();
        m_proc->waitForFinished(1500);
        m_proc->deleteLater();
        m_proc = nullptr;
        // La session de mesure de Windows survit à PresentMon arrêté de force : on la ferme aussi.
        const QString exe = presentMonPath();
        if (!exe.isEmpty()) {
            auto* end = new QProcess(this);
            connect(end, &QProcess::finished, end, &QObject::deleteLater);
            connect(end, &QProcess::errorOccurred, end, &QObject::deleteLater);
            end->start(exe, {QStringLiteral("--terminate_existing_session"), QStringLiteral("--session_name"), kSession});
        }
    }
}

void FpsMonitor::onOutput() {
    m_buffer += m_proc->readAllStandardOutput();
    parse();
}

void FpsMonitor::parse() {
    int nl;
    int from = 0;
    while ((nl = m_buffer.indexOf('\n', from)) >= 0) {
        const QByteArray line = m_buffer.mid(from, nl - from).trimmed();
        from = nl + 1;
        if (line.isEmpty())
            continue;
        const QList<QByteArray> cols = line.split(',');
        if (m_colPid < 0) { // en-tête CSV
            for (int i = 0; i < cols.size(); ++i) {
                const QByteArray c = cols[i].trimmed().toLower();
                if (c == "processid")
                    m_colPid = i;
                else if (c == "application")
                    m_colApp = i;
                else if (c == "msbetweenpresents" || (m_colMs < 0 && c == "frametime"))
                    m_colMs = i;
            }
            continue;
        }
        if (m_colMs < 0 || cols.size() <= qMax(m_colPid, m_colMs))
            continue;
        bool ok = false;
        const qint64 pid = cols[m_colPid].toLongLong(&ok);
        const double ms = cols[m_colMs].toDouble();
        if (!ok || ms <= 0.05 || ms > 2000)
            continue;
        m_window[pid] << ms;
        if (m_colApp >= 0 && !m_apps.contains(pid))
            m_apps.insert(pid, QString::fromUtf8(cols[m_colApp]));
    }
    m_buffer.remove(0, from);
}

QSet<qint64> FpsMonitor::processTree() const { return GameBoost::processTree(m_root); }

void FpsMonitor::tick() {
    if (m_elevated) { // mode administrateur : les mesures arrivent dans un fichier
        if (!m_tail.isOpen()) {
            m_tail.setFileName(m_elevatedFile);
            m_tail.open(QIODevice::ReadOnly | QIODevice::Unbuffered);
        }
        if (m_tail.isOpen()) {
            m_buffer += m_tail.readAll();
            parse();
        }
    } else if (!m_proc) {
        emit updated();
        return;
    }
    if (!m_treeAge.isValid() || m_treeAge.elapsed() > 3000) {
        m_tree = processTree();
        m_treeAge.restart();
    }
    // Le jeu : un processus de l'arbre lancé par Hoshi, sinon l'application qui affiche le plus d'images.
    qint64 best = 0;
    int bestCount = 0;
    bool bestInTree = false;
    for (auto it = m_window.cbegin(); it != m_window.cend(); ++it) {
        if (ignoredApp(m_apps.value(it.key())) || it.key() == QCoreApplication::applicationPid())
            continue;
        const bool inTree = m_tree.contains(it.key());
        if ((inTree && !bestInTree) || (inTree == bestInTree && it.value().size() > bestCount)) {
            best = it.key();
            bestCount = int(it.value().size());
            bestInTree = inTree;
        }
    }
    if (best) {
        if (!m_stats.universal) { // premières mesures de PresentMon : on oublie celles du titre de la fenêtre
            m_totalFrames = m_totalMs = 0;
            m_stats.min = m_stats.max = -1;
        }
        m_gamePid = best;
        const QVector<double> frames = m_window.value(best);
        double sum = 0;
        for (double ms : frames)
            sum += ms;
        m_stats.universal = true;
        push(sum > 0 ? 1000.0 * frames.size() / sum : -1, frames);
    }
    m_window.clear();
    emit updated();
}

void FpsMonitor::feedTitleFps(double fps) {
    if (m_stats.universal || fps <= 0)
        return;
    push(fps, {});
}

void FpsMonitor::push(double fps, const QVector<double>& frameTimes) {
    if (fps <= 0)
        return;
    m_stats.current = fps;
    ++m_stats.seconds;
    // Les premières secondes (chargement, compilation des shaders) ne comptent pas dans le min et le max.
    if (m_stats.seconds > 4) {
        m_stats.min = m_stats.min < 0 ? fps : qMin(m_stats.min, fps);
        m_stats.max = qMax(m_stats.max, fps);
    }
    if (!frameTimes.isEmpty()) {
        if (m_hist.size() != kBuckets)
            m_hist.fill(0, kBuckets);
        for (double ms : frameTimes) {
            m_totalMs += ms;
            m_totalFrames += 1;
            ++m_hist[qMin(kBuckets - 1, int(ms * kPerMs))];
        }
        m_stats.avg = m_totalMs > 0 ? 1000.0 * m_totalFrames / m_totalMs : -1;
        // « 1 % bas » : le temps par image que dépassent les 1 % d'images les plus lentes.
        if (m_totalFrames >= 100 && m_stats.seconds % 2 == 0) {
            const double target = m_totalFrames * 0.01;
            double acc = 0;
            for (int i = kBuckets - 1; i >= 0; --i) {
                acc += m_hist[i];
                if (acc >= target) {
                    m_stats.low1 = 1000.0 / ((i + 0.5) / kPerMs);
                    break;
                }
            }
        }
    } else {
        // Sans temps par image (titre de la fenêtre) : moyenne des valeurs par seconde.
        m_totalFrames += fps;
        m_totalMs += 1000;
        m_stats.avg = 1000.0 * m_totalFrames / m_totalMs;
    }
}
