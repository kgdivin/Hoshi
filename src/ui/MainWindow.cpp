#include "MainWindow.h"

#include "../core/CoopKit.h"
#include "../core/FpsMonitor.h"
#include "../core/GameBoost.h"
#include "../core/PcChecker.h"
#include "../core/HardwareInfo.h"
#include "../core/Net.h"
#include "../core/CoverManager.h"
#include "../core/AppInfo.h"
#include "../core/Emulators.h"
#include "../core/Lang.h"
#include "../core/Launcher.h"
#include "../core/Organizer.h"
#include "../core/Library.h"
#include "../core/Paths.h"
#include "../core/Registry.h"
#include "../core/Scanner.h"
#include "../core/Saves.h"
#include "../core/SelfUpdate.h"
#include "../core/RomDetector.h"
#include "../core/Settings.h"
#include "../core/Tools.h"
#include "DetailsPanel.h"
#include "GameDelegate.h"
#include "HeroBand.h"
#include "HomePage.h"
#include "OrganizeDialog.h"
#include "EmulatorsPage.h"
#include "SavesPage.h"
#include "SettingsPage.h"
#include "Sidebar.h"
#include "FullscreenHint.h"
#include "PerfOverlay.h"
#include "IntroOverlay.h"
#include "SystemPage.h"
#include "Backdrop.h"
#include "Theme.h"

#include <QGuiApplication>
#include <QtConcurrent>
#include <QProgressDialog>
#include <QFutureWatcher>
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGraphicsOpacityEffect>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QEventLoop>
#include <QMessageBox>
#include <QStandardPaths>
#include <QDropEvent>
#include <QDragEnterEvent>
#include <QMimeData>
#include <QPainter>
#include <QProcess>
#include <QProgressBar>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QRadialGradient>
#include <QScrollArea>
#include <QScrollBar>
#include <QVariantAnimation>
#include <QSet>
#include <QShortcut>
#include <QSlider>
#include <QStackedWidget>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

#ifdef Q_OS_WIN
#include <windows.h>
namespace {
constexpr int kOverlayHotkey = 0x4853; // « HS »
}
#endif

// ===========================================================================
// Toast : message bref en haut de la page (lancement, erreurs légères).
// ===========================================================================
class Toast : public QLabel {
public:
    explicit Toast(QWidget* parent) : QLabel(parent) {
        setAlignment(Qt::AlignCenter);
        setFont(Theme::font(15, QFont::DemiBold));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        m_fx = new QGraphicsOpacityEffect(this);
        setGraphicsEffect(m_fx);
        m_anim = new QPropertyAnimation(m_fx, "opacity", this);
        m_hide = new QTimer(this);
        m_hide->setSingleShot(true);
        connect(m_hide, &QTimer::timeout, this, [this] {
            m_anim->stop();
            m_anim->setDuration(400);
            m_anim->setStartValue(1.0);
            m_anim->setEndValue(0.0);
            m_anim->start();
        });
        connect(m_anim, &QPropertyAnimation::finished, this, [this] {
            if (m_fx->opacity() < 0.01)
                hide();
        });
        hide();
    }
    void showMessage(const QString& text, const QColor& accent, int ms = 2600) {
        setText(text);
        QColor border = accent;
        border.setAlpha(170);
        setStyleSheet(QStringLiteral("background: rgba(22,17,48,0.96); color: %1; border: 1px solid rgba(%2,%3,%4,%5); border-radius: 22px;"
                                     " padding: 11px 26px;")
                          .arg(Theme::Color::text.name())
                          .arg(border.red())
                          .arg(border.green())
                          .arg(border.blue())
                          .arg(border.alpha()));
        adjustSize();
        reposition();
        m_anim->stop();
        m_fx->setOpacity(1.0);
        show();
        raise();
        m_hide->start(ms);
    }
    void reposition() {
        if (!parentWidget())
            return;
        const QSize s = sizeHint().boundedTo(parentWidget()->size() - QSize(40, 40));
        resize(s);
        move((parentWidget()->width() - s.width()) / 2, 16); // en haut, sous les onglets
    }

private:
    QGraphicsOpacityEffect* m_fx;
    QPropertyAnimation* m_anim;
    QTimer* m_hide;
};

namespace {
QString countText(int n) { return n <= 1 ? QObject::tr("%1 jeu").arg(n) : QObject::tr("%1 jeux").arg(n); }

int visibleCount(const Library* lib) {
    return lib->countForSystem(QStringLiteral("__all"), !Settings::instance().hideAddons());
}

QString formatClock(qint64 s) {
    return QStringLiteral("%1:%2:%3").arg(s / 3600).arg((s % 3600) / 60, 2, 10, QLatin1Char('0')).arg(s % 60, 2, 10, QLatin1Char('0'));
}

QPixmap wordmark() {
    const int h = 34, w = 150;
    QPixmap pm(w * 2, h * 2);
    pm.setDevicePixelRatio(2);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    Theme::paintLogo(p, QRectF(1, 1, h - 2, h - 2));
    p.setPen(Theme::Color::text);
    p.setFont(Theme::font(25, QFont::ExtraBold, true));
    p.drawText(QRectF(h + 10, 0, w - h - 10, h), Qt::AlignLeft | Qt::AlignVCenter, QString::fromLatin1(AppInfo::kName));
    return pm;
}

// Onglet de la barre du haut : une petite étoile dorée s'allume devant l'onglet ouvert.
QIcon tabStar(bool lit) {
    QIcon ic;
    for (int scale : {1, 2}) {
        QPixmap pm(12 * scale, 12 * scale);
        pm.fill(Qt::transparent);
        pm.setDevicePixelRatio(scale);
        if (lit) {
            QPainter p(&pm);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(Qt::NoPen);
            p.setBrush(Theme::Color::gold);
            p.drawPath(Theme::starPath(QPointF(6, 6), 5.5, 0.5));
        }
        ic.addPixmap(pm);
    }
    return ic;
}
} // namespace

// ===========================================================================
MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(QStringLiteral("Hoshi"));
    m_lib = new Library(this);
    m_model = new LibraryModel(m_lib, this);
    m_filter = new LibraryFilter(this);
    m_filter->setSourceModel(m_model);
    m_filter->setHideAddons(Settings::instance().hideAddons());
    m_filter->setSortKey(Settings::instance().sortMode());
    m_scanner = new Scanner(this);
    m_launcher = new Launcher(this);
    m_covers = new CoverManager(m_lib, this);
    m_pad = new Gamepad(this);
    m_org = new Organizer(m_lib, this);
    setAcceptDrops(true);
    SaveManager::instance().setLibrary(m_lib);

    // Tout repose sur le ciel étoilé : les pages sont transparentes par-dessus.
    m_backdrop = new Backdrop(this);
    auto* mv = new QVBoxLayout(m_backdrop);
    mv->setContentsMargins(0, 0, 0, 0);
    mv->setSpacing(0);
    mv->addWidget(buildBanner());
    mv->addWidget(buildTopBar());
    m_pages = new QStackedWidget(m_backdrop);
    m_pages->addWidget(buildLibraryPage());
    m_emuPage = new EmulatorsPage(m_pages);
    m_savesPage = new SavesPage(m_pages);
    m_settingsPage = new SettingsPage(m_pages);
    m_systemPage = new SystemPage(m_lib, m_pages);
    m_pages->addWidget(m_emuPage);
    m_pages->addWidget(m_savesPage);
    m_pages->addWidget(m_settingsPage);
    m_pages->addWidget(m_systemPage);
    mv->addWidget(m_pages, 1);
    buildStatusBar();
    setCentralWidget(m_backdrop);

    m_toast = new Toast(m_pages);
    m_overlay = new PerfOverlay(nullptr);
    m_fsHint = new FullscreenHint();
    // Ouverture animée (sauf pour les captures d'écran automatiques).
    if (Settings::instance().value(QStringLiteral("ui/intro"), true).toBool() && qEnvironmentVariableIsEmpty("HOSHI_SCREENSHOT") &&
        qEnvironmentVariableIsEmpty("HOSHI_WELCOME_SHOT")) {
        m_intro = new IntroOverlay(m_backdrop);
        m_intro->setGeometry(m_backdrop->rect());
        connect(m_intro, &IntroOverlay::finished, this, [this] {
            m_intro->deleteLater();
            m_intro = nullptr;
            if (m_onHome)
                m_home->replayIntro();
            m_view->setFocus();
        });
        QTimer::singleShot(0, this, [this] {
            if (m_intro) {
                m_intro->setGeometry(m_backdrop->rect());
                m_intro->start();
            }
        });
    }
    connect(m_systemPage, &SystemPage::message, this, [this](const QString& t, bool err) { notify(t, err); });
#ifdef Q_OS_WIN
    // Ctrl+Maj+F, même quand le jeu a le focus : affiche ou cache l'afficheur de performance.
    RegisterHotKey(reinterpret_cast<HWND>(winId()), kOverlayHotkey, MOD_CONTROL | MOD_SHIFT | 0x4000 /* MOD_NOREPEAT */, 'F');
#endif
    m_pages->installEventFilter(this);

    // --- Connexions -------------------------------------------------------
    connect(&ImageCache::instance(), &ImageCache::loaded, m_view->viewport(), qOverload<>(&QWidget::update));
    connect(m_sidebar, &Sidebar::categoryChanged, this, [this](const QString& id) {
        setCategory(id);
        showPage(LibraryPage);
    });
    connect(m_view, &QListView::doubleClicked, this, [this](const QModelIndex& idx) {
        launchGame(idx.data(LibraryModel::PathRole).toString());
    });
    connect(m_view, &QListView::customContextMenuRequested, this, [this](const QPoint& pos) {
        const QModelIndex idx = m_view->indexAt(pos);
        if (idx.isValid())
            showGameMenu(idx.data(LibraryModel::PathRole).toString(), m_view->viewport()->mapToGlobal(pos));
    });
    connect(m_view->selectionModel(), &QItemSelectionModel::currentChanged, this, [this](const QModelIndex& cur) {
        m_details->showGame(cur.isValid() ? cur.data(LibraryModel::PathRole).toString() : QString());
        if (!m_onHome)
            updateHero();
    });
    connect(m_filter, &QAbstractItemModel::modelReset, this, [this] { updateEmptyState(); updateHeader(); });
    connect(m_filter, &QAbstractItemModel::layoutChanged, this, [this] { updateEmptyState(); updateHeader(); });
    connect(m_filter, &QAbstractItemModel::rowsInserted, this, [this] { updateEmptyState(); updateHeader(); });
    connect(m_filter, &QAbstractItemModel::rowsRemoved, this, [this] { updateEmptyState(); updateHeader(); });

    connect(m_lib, &Library::reset, this, [this] {
        m_sidebar->refreshCounts();
        if (m_home)
            m_home->refresh();
        m_details->refresh();
        updateHero();
    });
    connect(m_lib, &Library::gameChanged, this, [this](const QString& path) {
        if (path == m_details->currentPath())
            m_details->refresh();
        m_sidebar->refreshCounts();
        if (m_home)
            m_home->refresh();
        if (path == m_hero->path() || m_hero->isHidden())
            updateHero();
    });
    connect(m_hero, &HeroBand::playRequested, this, [this](const QString& p) { launchGame(p); });
    connect(&HardwareInfo::instance(), &HardwareInfo::detected, m_hero, &HeroBand::refreshContent);
    connect(m_hero, &HeroBand::stopRequested, this, &MainWindow::stopGame);
    connect(&PcChecker::instance(), &PcChecker::titleVerdictReady, m_hero, &HeroBand::refreshContent);
    connect(m_hero, &HeroBand::selectRequested, this, &MainWindow::goToGame);
    connect(m_hero, &HeroBand::favoriteRequested, this, &MainWindow::toggleFavorite);
    connect(m_hero, &HeroBand::detailsRequested, this, [this](bool on) {
        if (on && m_onHome)
            goToGame(m_hero->path());
        m_detailsBtn->setChecked(on);
    });
    connect(m_details, &DetailsPanel::showGameRequested, this, &MainWindow::goToGame);
    connect(m_org, &Organizer::progress, this, [this](const QString& name, qint64 done, qint64 total) {
        if (!m_importing || m_org->isCancelling())
            return;
        m_statusProgress->setValue(int(qMin<qint64>(1000, done * 1000 / qMax<qint64>(1, total))));
        if (m_copyRefresh.isValid() && m_copyRefresh.elapsed() < 250 && done < total)
            return;
        m_copyRefresh.restart();
        const QString where = Organizer::progressText(done, total, m_copyClock.elapsed());
        setStatus(where.isEmpty() ? tr("Ajout : %1").arg(name) : tr("Ajout : %1, %2").arg(name, where));
    });
    connect(m_org, &Organizer::finished, this, [this](const Organizer::Result& r) {
        if (!m_importing)
            return;
        m_importing = false;
        m_cancelCopy->hide();
        m_statusProgress->hide(); refreshActivity();
        notify(r.message, !r.ok);
        m_selectAfterScan = r.newPaths.value(0);
        startScan();
    });

    connect(m_details, &DetailsPanel::playRequested, this, [this](const QString& p) { launchGame(p); });
    connect(m_details, &DetailsPanel::coopRequested, this, &MainWindow::playCoop);
    connect(m_details, &DetailsPanel::favoriteToggled, this, &MainWindow::toggleFavorite);
    connect(m_details, &DetailsPanel::openFolderRequested, this, [](const QString& p) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(p).absolutePath()));
    });
    connect(m_details, &DetailsPanel::coverMenuRequested, this, &MainWindow::showCoverMenu);
    connect(m_details, &DetailsPanel::emulatorChosen, this, [this](const QString& p, const QString& emu) {
        m_lib->update(p, [&](Game& g) { g.emulatorOverride = emu; });
    });
    connect(m_details, &DetailsPanel::installRequested, this, [this](const QString& emu) { installEmulator(emu); });

    connect(m_scanner, &Scanner::progress, this, [this](int seen, int found, const QString&) {
        setStatus(tr("Recherche des jeux… %1 fichiers examinés, %2 trouvés").arg(seen).arg(found));
    });
    connect(m_scanner, &Scanner::finished, this, [this](const QVector<DetectedRom>& games, const QStringList& folders, bool cancelled) {
        m_statusProgress->hide(); refreshActivity();
        m_cancelScan->hide(); refreshActivity();
        if (cancelled) {
            setStatus(tr("Recherche annulée."));
            return;
        }
        const QString keep = currentPath();
        QVector<DetectedRom> all = games;
        for (const QString& exe : Settings::instance().value(QStringLiteral("pc/games")).toStringList())
            if (auto r = RomDetector::detectPcGame(exe, false))
                all << *r;
        const auto res = m_lib->mergeScan(all, folders);
        qInfo("Recherche des jeux : %d trouvé(s) dans %d dossier(s), %d nouveau(x), %d retiré(s)", int(games.size()),
              int(folders.size()), res.added, res.removed);
        selectPath(keep);
        if (!m_selectAfterScan.isEmpty()) { // jeu tout juste ajouté : on le montre
            goToGame(m_selectAfterScan);
            m_selectAfterScan.clear();
        }
        QString msg = tr("%1 dans la bibliothèque").arg(countText(visibleCount(m_lib)));
        if (res.added)
            msg += tr(", %1 nouveau(x)").arg(res.added);
        if (res.removed)
            msg += tr(", %1 retiré(s)").arg(res.removed);
        setStatus(msg + QLatin1Char('.'));
        m_covers->requestMissing();
        updateEmptyState();
        if (!m_view->currentIndex().isValid() && m_filter->rowCount() > 0)
            m_view->setCurrentIndex(m_filter->index(0, 0));
    });
    connect(m_covers, &CoverManager::pendingChanged, this, [this](int n) {
        if (m_scanner->isRunning())
            return;
        if (n > 0)
            setStatus(tr("Téléchargement des jaquettes, %1 restante(s)…").arg(n));
        else
            setStatus(tr("%1 dans la bibliothèque.").arg(countText(visibleCount(m_lib))));
    });
    connect(m_covers, &CoverManager::coverFound, this, [this](const QString& path) {
        if (const Game* g = m_lib->find(path))
            ImageCache::instance().invalidate(g->coverPath);
        m_view->viewport()->update();
    });

    connect(&FpsMonitor::instance(), &FpsMonitor::notice, this, [this](const QString& text, bool error) { notify(text, error); });
    connect(m_launcher, &Launcher::started, this, [this](const QString& path) {
        // FPS mesurés à chaque partie (PresentMon) : affichés en direct et enregistrés pour le jeu.
        FpsMonitor::instance().start(m_launcher->runningPid());
        if (GameBoost::overlay() && m_launcher->runningPid() > 0)
            m_overlay->start(m_launcher->runningPid(), m_launcher->runningTitle());
        m_delegate->setRunningPath(path);
        m_details->setRunning(path);
        m_hero->setRunning(true);
        m_emuPage->refresh();
        m_playTimer->start();
        updateGamepadState();
        m_view->viewport()->update();
    });
    connect(m_launcher, &Launcher::finished, this,
            [this](const QString& path, int code, qint64 secs, bool crashed, const QString& tail) {
                const FpsMonitor::Stats fps = FpsMonitor::instance().stats();
                FpsMonitor::instance().stop();
                m_overlay->stop();
                m_fsHint->dismiss();
                m_playTimer->stop();
                m_playing->clear(); refreshActivity();
                m_delegate->setRunningPath(QString());
                m_details->setRunning(QString());
                m_hero->setRunning(false);
                const bool measured = fps.avg > 0 && fps.seconds >= 10;
                m_lib->update(path, [&](Game& g) {
                    g.playSeconds += secs;
                    if (measured) { // moyenne de toutes les parties, pondérée par leur durée
                        g.fpsAvg = (g.fpsAvg * g.fpsSeconds + fps.avg * fps.seconds) / double(g.fpsSeconds + fps.seconds);
                        g.fpsSeconds += fps.seconds;
                        if (fps.low1 > 0)
                            g.fpsLow = fps.low1;
                        g.fpsMax = qMax(g.fpsMax, fps.max);
                    }
                });
                m_lib->save();
                if (isMinimized())
                    showNormal();
                raise();
                activateWindow();
                updateGamepadState();
                m_view->viewport()->update();
                if (crashed) {
                    QMessageBox box(this);
                    box.setIcon(QMessageBox::Warning);
                    box.setWindowTitle(tr("L'émulateur s'est arrêté"));
                    box.setText(tr("L'émulateur s'est fermé après %1 seconde(s) (code %2).").arg(secs).arg(code));
                    box.setInformativeText(tr("Causes fréquentes : clés ou firmware manquants (Switch, Switch 2, 3DS chiffré, "
                                              "Wii U chiffré), format de fichier non pris en charge, ou pilote graphique "
                                              "trop ancien. Lance l'émulateur seul pour voir son message d'erreur."));
                    if (!tail.isEmpty())
                        box.setDetailedText(tail);
                    box.exec();
                } else if (secs >= 60) {
                    QString msg = tr("Session terminée : %1").arg(formatClock(secs));
                    if (measured)
                        msg += tr(", %1 FPS en moyenne (min %2, max %3)").arg(qRound(fps.avg)).arg(qRound(qMax(0.0, fps.min))).arg(qRound(qMax(0.0, fps.max)));
                    m_toast->showMessage(msg, Theme::Color::teal);
                }
            });

    auto& em = EmulatorManager::instance();
    connect(&em, &EmulatorManager::installProgress, this, [this](const QString&, const QString& stage, qint64 rec, qint64 total) {
        m_statusProgress->show(); refreshActivity();
        m_statusProgress->setRange(0, total > 0 ? 1000 : 0);
        if (total > 0)
            m_statusProgress->setValue(int(rec * 1000 / total));
        setStatus(stage);
    });
    connect(&em, &EmulatorManager::installFinished, this, [this](const QString& id, bool ok, const QString& msg) {
        m_statusProgress->hide(); refreshActivity();
        setStatus(msg);
        m_details->refresh();
        if (!ok) {
            m_pendingLaunch.clear();
            if (m_pages->currentIndex() == EmulatorsPageIdx)
                return; // la page Émulateurs affiche déjà le message
            const EmulatorDef* e = Registry::instance().emulator(id);
            QMessageBox box(QMessageBox::Warning, tr("Installation impossible"), msg, QMessageBox::Ok, this);
            QPushButton* site = nullptr;
            if (e && !e->website.isEmpty())
                site = box.addButton(tr("Ouvrir la page de téléchargement"), QMessageBox::ActionRole);
            box.exec();
            if (site && box.clickedButton() == site)
                QDesktopServices::openUrl(QUrl(e->website));
            return;
        }
        notify(msg);
        if (!m_pendingLaunch.isEmpty() && m_pendingLaunchEmu == id) {
            const QString p = m_pendingLaunch, emu = m_pendingLaunchEmu;
            m_pendingLaunch.clear();
            QTimer::singleShot(400, this, [this, p, emu] { launchGame(p, emu); });
        }
    });
    connect(&em, &EmulatorManager::changed, this, [this] {
        updateNavBadges();
        m_details->refresh();
    });
    connect(&em, &EmulatorManager::detectionFinished, this, [this](int) {
        updateNavBadges();
        if (!Settings::instance().firstRunDone())
            QTimer::singleShot(300, this, &MainWindow::showFirstRunSummary);
        // Vérification des mises à jour un peu plus tard : la bibliothèque s'affiche d'abord.
        if (Settings::instance().value(QStringLiteral("updates/autoCheck"), true).toBool()) {
            QTimer::singleShot(6000, this, [] { EmulatorManager::instance().checkUpdates(false); });
            // Hoshi reste souvent ouvert : nouvelle vérification toutes les 6 heures.
            static QTimer* periodic = nullptr;
            if (!periodic) {
                periodic = new QTimer(this);
                periodic->setInterval(6 * 3600 * 1000);
                connect(periodic, &QTimer::timeout, this, [] { EmulatorManager::instance().checkUpdates(false); });
                periodic->start();
            }
        }
        SaveManager::instance().maybeWeeklyBackup();
    });
    connect(&em, &EmulatorManager::updatesChecked, this, [this](int n) {
        updateNavBadges();
        if (n > 0 && m_bannerKind != 1) {
            m_bannerKind = 2;
            m_bannerText->setText(n == 1 ? tr("Une mise à jour d'émulateur est disponible.") : tr("%1 mises à jour d'émulateurs sont disponibles.").arg(n));
            m_bannerAction->setText(tr("Voir les émulateurs"));
            m_banner->show();
        }
    });
    connect(&SelfUpdate::instance(), &SelfUpdate::checked, this, [this](bool available, const QString& version, const QString&) {
        if (!available)
            return;
        m_bannerKind = 1;
        m_bannerText->setText(tr("%1 %2 est disponible.").arg(QString::fromLatin1(AppInfo::kName), version));
        m_bannerAction->setText(tr("Mettre à jour et redémarrer"));
        m_banner->show();
    });
    connect(&SelfUpdate::instance(), &SelfUpdate::progress, this, [this](const QString& stage, qint64 r, qint64 t) {
        m_statusProgress->show(); refreshActivity();
        m_statusProgress->setRange(0, t > 0 ? 1000 : 0);
        if (t > 0)
            m_statusProgress->setValue(int(r * 1000 / t));
        setStatus(stage);
    });
    connect(&SelfUpdate::instance(), &SelfUpdate::failed, this, [this](const QString& msg) {
        m_statusProgress->hide(); refreshActivity();
        notify(msg, true);
    });
    connect(&Tools::instance(), &Tools::installFinished, this, [this](const QString&, bool ok, const QString& msg) {
        if (m_pages->currentIndex() != EmulatorsPageIdx)
            notify(msg, !ok);
    });
    connect(m_emuPage, &EmulatorsPage::message, this, [this](const QString& t, bool err) { notify(t, err); });
    connect(m_savesPage, &SavesPage::message, this, [this](const QString& t, bool err) { notify(t, err); });
    connect(m_settingsPage, &SettingsPage::message, this, [this](const QString& t, bool err) { notify(t, err); });
    connect(m_settingsPage, &SettingsPage::foldersChanged, this, [this] { startScan(); });
    connect(m_settingsPage, &SettingsPage::languageChosen, this, &MainWindow::changeLanguage);
    connect(m_settingsPage, &SettingsPage::appearanceChanged, this, [this] {
        m_filter->setHideAddons(Settings::instance().hideAddons());
        m_sidebar->refreshCounts();
        if (m_home)
            m_home->refresh();
        updateGamepadState();
    });

    m_playTimer = new QTimer(this);
    m_playTimer->setInterval(1000);
    connect(m_playTimer, &QTimer::timeout, this, [this] {
        m_playing->setText(tr("En cours : %1 avec %2, %3")
                               .arg(m_launcher->runningTitle(), m_launcher->runningEmulator(), formatClock(m_launcher->elapsedSeconds())));
        if (m_activity->isHidden())
            refreshActivity();
    });

    connect(m_pad, &Gamepad::action, this, &MainWindow::onGamepad);
    connect(m_pad, &Gamepad::connectionChanged, this, [this](bool on) {
        m_padIcon->setVisible(on);
        if (on)
            m_toast->showMessage(tr("Manette détectée"), Theme::Color::teal, 1600);
    });
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this] { updateGamepadState(); });

    // --- Raccourcis --------------------------------------------------------
    new QShortcut(QKeySequence::Find, this, [this] { m_search->setFocus(); m_search->selectAll(); });
    new QShortcut(QKeySequence(Qt::Key_F5), this, [this] { startScan(); });
    new QShortcut(QKeySequence(Qt::Key_F11), this, [this] { toggleFullscreen(); });
    new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Comma), this, [this] { showPage(SettingsPageIdx); });
    new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_1), this, [this] { m_navHome->click(); });
    new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_2), this, [this] { m_navLibrary->click(); });
    new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_3), this, [this] { m_navEmus->click(); });
    new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_4), this, [this] { m_navSaves->click(); });
    new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_5), this, [this] { m_navPc->click(); });
    new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_D), this, [this] { toggleFavorite(currentPath()); });
    new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_PageDown), this, [this] { m_sidebar->step(+1); });
    new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_PageUp), this, [this] { m_sidebar->step(-1); });

    resize(1440, 900);
    const QByteArray geo = Settings::instance().windowGeometry();
    if (!geo.isEmpty())
        restoreGeometry(geo);
}

MainWindow::~MainWindow() {
    delete m_overlay;
    delete m_fsHint;
}

bool MainWindow::nativeEvent(const QByteArray& type, void* message, qintptr* result) {
#ifdef Q_OS_WIN
    auto* msg = static_cast<MSG*>(message);
    if (msg->message == WM_HOTKEY && msg->wParam == WPARAM(kOverlayHotkey)) {
        if (m_overlay->active())
            m_overlay->toggle();
        else if (m_launcher->isRunning() && m_launcher->runningPid() > 0)
            m_overlay->start(m_launcher->runningPid(), m_launcher->runningTitle());
        return true;
    }
#endif
    return QMainWindow::nativeEvent(type, message, result);
}

// ---------------------------------------------------------------------------
QWidget* MainWindow::buildTopBar() {
    auto* w = new QWidget(this);
    w->setObjectName(QStringLiteral("topbar"));
    w->setAttribute(Qt::WA_StyledBackground, true);
    w->setStyleSheet(QStringLiteral("#topbar { background: rgba(10,8,24,0.55); border-bottom: 1px solid rgba(255,255,255,0.07); }"));
    w->setFixedHeight(64);
    auto* h = new QHBoxLayout(w);
    h->setContentsMargins(22, 0, 16, 0);
    h->setSpacing(4);
    auto* logo = new QLabel(w);
    logo->setPixmap(wordmark());
    logo->setCursor(Qt::PointingHandCursor);
    logo->setToolTip(tr("Accueil"));
    logo->installEventFilter(this); // un clic sur le logo ramène à l'accueil
    m_logo = logo;
    h->addWidget(logo);
    h->addSpacing(22);

    // Onglets : Accueil, Jeux, Émulateurs, Sauvegardes, Mon PC.
    const QString tabStyle = QStringLiteral(
        "QToolButton { color: %1; font-family: '%3'; font-size: 15px; font-weight: 600; padding: 7px 14px 7px 10px;"
        " border: 1px solid transparent; border-radius: 17px; background: transparent; }"
        "QToolButton:hover { color: %2; background: rgba(255,255,255,0.06); }"
        "QToolButton:checked { color: %2; background: rgba(255,255,255,0.09); border-color: rgba(255,255,255,0.12); }")
                                 .arg(Theme::Color::muted.name(), Theme::Color::text.name(), Theme::textFamily());
    auto mkTab = [&](const QString& text) {
        auto* b = new QToolButton(w);
        b->setText(text);
        b->setCheckable(true);
        b->setAutoExclusive(false);
        b->setIcon(tabStar(false));
        b->setIconSize(QSize(12, 12));
        b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet(tabStyle);
        connect(b, &QToolButton::toggled, b, [b](bool on) { b->setIcon(tabStar(on)); });
        h->addWidget(b);
        return b;
    };
    m_navHome = mkTab(tr("Accueil"));
    m_navLibrary = mkTab(tr("Jeux"));
    m_navEmus = mkTab(tr("Émulateurs"));
    m_navSaves = mkTab(tr("Sauvegardes"));
    m_navPc = mkTab(tr("Mon PC"));
    m_navPc->setToolTip(tr("Ton PC peut-il faire tourner tes jeux ?"));
    h->addStretch(1);

    m_padIcon = new QLabel(w);
    m_padIcon->setPixmap(Theme::icon(QStringLiteral("gamepad"), Theme::Color::teal, 22).pixmap(22, 22));
    m_padIcon->setToolTip(tr("Manette connectée"));
    m_padIcon->hide();
    h->addWidget(m_padIcon);
    h->addSpacing(10);

    m_search = new QLineEdit(w);
    m_search->setPlaceholderText(tr("Rechercher un jeu"));
    m_search->setClearButtonEnabled(true);
    m_search->addAction(Theme::icon(QStringLiteral("search"), Theme::Color::faint, 18), QLineEdit::LeadingPosition);
    m_search->setFixedWidth(250);
    m_search->setFixedHeight(38);
    m_search->setStyleSheet(QStringLiteral("QLineEdit { border-radius: 19px; padding-left: 6px; background: rgba(255,255,255,0.07); }"
                                           "QLineEdit:focus { border-color: %1; background: rgba(255,255,255,0.10); }")
                                .arg(Theme::Color::aurora1.name()));
    m_search->installEventFilter(this);
    h->addWidget(m_search);
    h->addSpacing(8);
    connect(m_search, &QLineEdit::textChanged, this, [this](const QString& t) {
        if (!t.trimmed().isEmpty() && m_pages->currentIndex() != LibraryPage)
            showPage(LibraryPage);
        if (m_onHome && !t.trimmed().isEmpty())
            m_sidebar->selectCategory(QStringLiteral("__all")); // une recherche depuis l'accueil porte sur tous les jeux
        m_filter->setSearch(t);
        updateEmptyState();
        updateHeader();
        if (m_filter->rowCount() > 0 && !m_view->currentIndex().isValid())
            m_view->setCurrentIndex(m_filter->index(0, 0));
        updateHero();
    });

    auto mkTool = [w, h](const QString& icon, const QString& tip) {
        auto* b = new QToolButton(w);
        b->setIcon(Theme::icon(icon, Theme::Color::muted, 20));
        b->setIconSize(QSize(20, 20));
        b->setFixedSize(38, 38);
        b->setToolTip(tip);
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet(QStringLiteral("QToolButton { border-radius: 19px; } QToolButton::menu-indicator { image: none; width: 0; }"));
        h->addWidget(b);
        return b;
    };
    auto* add = mkTool(QStringLiteral("plus"), tr("Ajouter des jeux (tu peux aussi les glisser sur la fenêtre)"));
    auto* addMenu = new QMenu(add);
    addMenu->addAction(Theme::icon(QStringLiteral("grid")), tr("Ajouter des jeux de console…"), this, &MainWindow::chooseGamesToImport);
    addMenu->addAction(Theme::icon(QStringLiteral("folder")), tr("Ajouter un jeu Xbox Series (dossier)…"), this, [this] {
        // Un jeu Xbox est un dossier (MicrosoftGame.config, ou game_scarlett_master.exe pour GTA VI) : on choisit le dossier.
        const QString dir = QFileDialog::getExistingDirectory(this, tr("Dossier du jeu Xbox Series"),
                                                              QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
        if (!dir.isEmpty())
            importGames({dir});
    });
    addMenu->addAction(Theme::icon(QStringLiteral("play")), tr("Ajouter un jeu PC ou un fan game…"), this, [this] {
        const QString exe = QFileDialog::getOpenFileName(this, tr("Exécutable du jeu (souvent Game.exe)"),
                                                         QStandardPaths::writableLocation(QStandardPaths::DownloadLocation),
                                                         tr("Programmes (*.exe)"));
        if (!exe.isEmpty())
            addPcGames({exe});
    });
    add->setMenu(addMenu);
    add->setPopupMode(QToolButton::InstantPopup);
    auto* refresh = mkTool(QStringLiteral("refresh"), tr("Rechercher les nouveaux jeux (F5)"));
    m_navTidy = mkTool(QStringLiteral("tidy"), tr("Ranger mes fichiers"));

    // Langue : toujours sous la main, le changement s'applique tout de suite.
    m_langBtn = new QToolButton(w);
    m_langBtn->setText(Lang::current().toUpper());
    m_langBtn->setPopupMode(QToolButton::InstantPopup);
    m_langBtn->setCursor(Qt::PointingHandCursor);
    m_langBtn->setToolTip(tr("Langue"));
    m_langBtn->setFixedSize(38, 38);
    m_langBtn->setStyleSheet(QStringLiteral("QToolButton { color: %1; font-size: 12px; font-weight: 700; border: 1px solid rgba(255,255,255,0.14);"
                                            " border-radius: 19px; background: transparent; }"
                                            "QToolButton:hover { color: %2; border-color: rgba(255,255,255,0.3); }"
                                            "QToolButton::menu-indicator { image: none; width: 0; }")
                                 .arg(Theme::Color::muted.name(), Theme::Color::text.name()));
    auto* langMenu = new QMenu(m_langBtn);
    for (const auto& [code, label] : {std::pair{QStringLiteral("fr"), QStringLiteral("Français")}, std::pair{QStringLiteral("en"), QStringLiteral("English")}}) {
        QAction* a = langMenu->addAction(label);
        a->setCheckable(true);
        a->setChecked(Lang::current() == code);
        connect(a, &QAction::triggered, this, [this, code = code] { changeLanguage(code); });
    }
    m_langBtn->setMenu(langMenu);
    h->addWidget(m_langBtn);
    m_navSettings = mkTool(QStringLiteral("settings"), tr("Paramètres (Ctrl+,)"));
    m_navSettings->setCheckable(true);
    auto* full = mkTool(QStringLiteral("fullscreen"), tr("Plein écran (F11)"));

    connect(m_navHome, &QToolButton::clicked, this, [this] {
        showPage(LibraryPage);
        m_search->clear();
        m_sidebar->selectCategory(QStringLiteral("__home"));
        updateTabs();
    });
    connect(m_navLibrary, &QToolButton::clicked, this, [this] {
        showPage(LibraryPage);
        if (m_onHome)
            m_sidebar->selectCategory(m_lastLibraryCategory);
        updateTabs();
    });
    connect(m_navEmus, &QToolButton::clicked, this, [this] { showPage(EmulatorsPageIdx); });
    connect(m_navSaves, &QToolButton::clicked, this, [this] { showPage(SavesPageIdx); });
    connect(m_navPc, &QToolButton::clicked, this, [this] { showPage(SystemPageIdx); });
    connect(m_navSettings, &QToolButton::clicked, this, [this] { showPage(m_pages->currentIndex() == SettingsPageIdx ? LibraryPage : SettingsPageIdx); });
    connect(m_navTidy, &QToolButton::clicked, this, &MainWindow::openOrganizer);
    connect(refresh, &QToolButton::clicked, this, &MainWindow::startScan);
    connect(full, &QToolButton::clicked, this, &MainWindow::toggleFullscreen);
    return w;
}

void MainWindow::updateTabs() {
    const int page = m_pages ? m_pages->currentIndex() : LibraryPage;
    m_navHome->setChecked(page == LibraryPage && m_onHome);
    m_navLibrary->setChecked(page == LibraryPage && !m_onHome);
    m_navEmus->setChecked(page == EmulatorsPageIdx);
    m_navSaves->setChecked(page == SavesPageIdx);
    m_navPc->setChecked(page == SystemPageIdx);
    m_navSettings->setChecked(page == SettingsPageIdx);
}

QWidget* MainWindow::buildLibraryPage() {
    auto* page = new QWidget(this);
    auto* h = new QHBoxLayout(page);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(0);
    auto* col = new QWidget(page);
    auto* mv = new QVBoxLayout(col);
    mv->setContentsMargins(0, 0, 0, 0);
    mv->setSpacing(0);
    m_hero = new HeroBand(m_lib, col);
    m_hero->hide();
    mv->addWidget(m_hero);
    mv->addWidget(buildHeader());

    m_stack = new QStackedWidget(col);
    m_view = new QListView(m_stack);
    m_delegate = new GameDelegate(m_view);
    m_delegate->setCardWidth(Settings::instance().cardSize());
    m_view->setItemDelegate(m_delegate);
    m_delegate->attach(m_view);
    m_view->setModel(m_filter);
    m_view->setViewMode(QListView::IconMode);
    m_view->setMovement(QListView::Static);
    m_view->setResizeMode(QListView::Adjust);
    m_view->setUniformItemSizes(true);
    m_view->setSelectionMode(QAbstractItemView::SingleSelection);
    m_view->setGridSize(m_delegate->cardSize());
    m_view->setSpacing(0);
    m_view->setMouseTracking(true);
    m_view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_view->verticalScrollBar()->setSingleStep(40);
    m_view->setFrameShape(QFrame::NoFrame);
    m_view->setContextMenuPolicy(Qt::CustomContextMenu);
    m_view->setStyleSheet(QStringLiteral("QListView { background: transparent; border: none; padding: 6px 18px; }"));
    m_view->viewport()->setAttribute(Qt::WA_Hover);
    m_view->installEventFilter(this);
    m_view->viewport()->installEventFilter(this);
    m_stack->addWidget(m_view);
    m_stack->addWidget(buildEmptyState());
    m_noResults = new QLabel(m_stack);
    m_noResults->setAlignment(Qt::AlignCenter);
    m_noResults->setWordWrap(true);
    m_noResults->setProperty("role", "muted");
    m_noResults->setFont(Theme::font(17));
    m_stack->addWidget(m_noResults);
    // Accueil : le mur des consoles.
    m_home = new HomePage(m_lib, m_stack);
    auto* homeScroll = new QScrollArea(m_stack);
    homeScroll->setWidget(m_home);
    homeScroll->setWidgetResizable(true);
    homeScroll->setFrameShape(QFrame::NoFrame);
    homeScroll->setFocusPolicy(Qt::NoFocus);
    homeScroll->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; } QScrollArea > QWidget > QWidget { background: transparent; }"));
    m_stack->addWidget(homeScroll);
    connect(m_home, &HomePage::consoleChosen, this, [this](const QString& id) { m_sidebar->selectCategory(id); });
    connect(m_home, &HomePage::gameChosen, this, &MainWindow::goToGame);
    connect(m_home, &HomePage::addGamesRequested, this, &MainWindow::chooseGamesToImport);
    mv->addWidget(m_stack, 1);
    h->addWidget(col, 1);

    // Fiche du jeu : une carte de verre qui flotte au-dessus des jeux, à droite (placée dans eventFilter).
    m_details = new DetailsPanel(m_lib, page);
    m_details->setVisible(Settings::instance().detailsVisible());
    m_libraryPage = page;
    page->installEventFilter(this);
    return page;
}

QWidget* MainWindow::buildBanner() {
    m_banner = new QWidget(this);
    m_banner->setObjectName(QStringLiteral("banner"));
    m_banner->setAttribute(Qt::WA_StyledBackground, true);
    m_banner->setStyleSheet(QStringLiteral("#banner { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 rgba(155,107,255,0.30),"
                                       " stop:1 rgba(79,216,255,0.18)); border-bottom: 1px solid rgba(255,255,255,0.12); }"));
    auto* h = new QHBoxLayout(m_banner);
    h->setContentsMargins(26, 8, 18, 8);
    m_bannerText = new QLabel(m_banner);
    m_bannerText->setStyleSheet(QStringLiteral("color: %1; font-weight: 700;").arg(Theme::Color::text.name()));
    h->addWidget(m_bannerText);
    h->addStretch();
    m_bannerAction = new QPushButton(m_banner);
    m_bannerAction->setStyleSheet(Theme::primaryButtonStyle(Theme::Color::gold, true));
    auto* later = new QPushButton(tr("Plus tard"), m_banner);
    h->addWidget(m_bannerAction);
    h->addWidget(later);
    connect(later, &QPushButton::clicked, m_banner, &QWidget::hide);
    connect(m_bannerAction, &QPushButton::clicked, this, [this] {
        if (m_bannerKind == 1) {
            if (m_launcher->isRunning()) {
                notify(tr("Ferme le jeu en cours avant de mettre à jour Hoshi."), true);
                return;
            }
            SelfUpdate::instance().apply();
        } else {
            showPage(EmulatorsPageIdx);
        }
        m_banner->hide();
    });
    m_banner->hide();
    return m_banner;
}

QWidget* MainWindow::buildHeader() {
    // Rangée des filtres : pastilles des catégories et des consoles, puis tri, taille et fiche du jeu.
    auto* w = new QWidget(this);
    m_filterRow = w;
    auto* h = new QHBoxLayout(w);
    h->setContentsMargins(26, 6, 22, 4);
    h->setSpacing(10);
    m_sidebar = new Sidebar(m_lib, w);
    h->addWidget(m_sidebar, 1, Qt::AlignTop);

    m_subtitle = new QLabel(w);
    m_subtitle->setProperty("role", "muted");
    m_subtitle->setFont(Theme::font(14, QFont::Medium));
    h->addWidget(m_subtitle, 0, Qt::AlignTop);

    m_sort = new QComboBox(w);
    m_sort->addItem(tr("Titre"), QStringLiteral("title"));
    m_sort->addItem(tr("Joué récemment"), QStringLiteral("recent"));
    m_sort->addItem(tr("Temps de jeu"), QStringLiteral("playtime"));
    m_sort->addItem(tr("Ajouté récemment"), QStringLiteral("added"));
    m_sort->addItem(tr("Console"), QStringLiteral("system"));
    m_sort->setCurrentIndex(qMax(0, m_sort->findData(Settings::instance().sortMode())));
    m_sort->setToolTip(tr("Trier par"));
    m_sort->setFixedHeight(34);
    m_sort->setStyleSheet(QStringLiteral("QComboBox { border-radius: 17px; padding-left: 14px; }"));
    h->addWidget(m_sort, 0, Qt::AlignTop);
    connect(m_sort, qOverload<int>(&QComboBox::activated), this, [this](int) {
        const QString k = m_sort->currentData().toString();
        Settings::instance().setSortMode(k);
        m_filter->setSortKey(k);
    });

    m_size = new QSlider(Qt::Horizontal, w);
    m_size->setRange(120, 260);
    m_size->setValue(Settings::instance().cardSize());
    m_size->setFixedWidth(90);
    m_size->setToolTip(tr("Taille des jaquettes"));
    h->addWidget(m_size, 0, Qt::AlignTop);
    connect(m_size, &QSlider::valueChanged, this, [this](int v) {
        m_delegate->setCardWidth(v);
        relayoutGrid();
        Settings::instance().setCardSize(v);
        m_view->scrollTo(m_view->currentIndex());
    });

    m_detailsBtn = new QToolButton(w);
    m_detailsBtn->setIcon(Theme::icon(QStringLiteral("panel"), Theme::Color::muted, 20));
    m_detailsBtn->setIconSize(QSize(20, 20));
    m_detailsBtn->setFixedSize(36, 36);
    m_detailsBtn->setToolTip(tr("Fiche du jeu : émulateur, jaquette, contenus"));
    m_detailsBtn->setCursor(Qt::PointingHandCursor);
    m_detailsBtn->setCheckable(true);
    m_detailsBtn->setChecked(Settings::instance().detailsVisible());
    m_detailsBtn->setStyleSheet(QStringLiteral("QToolButton { border-radius: 18px; }"));
    h->addWidget(m_detailsBtn, 0, Qt::AlignTop);
    connect(m_detailsBtn, &QToolButton::toggled, this, [this](bool on) {
        Settings::instance().setDetailsVisible(on);
        m_hero->setDetailsShown(on);
        updateEmptyState();
    });
    return w;
}

QWidget* MainWindow::buildEmptyState() {
    auto* w = new QWidget(this);
    auto* outer = new QVBoxLayout(w);
    outer->addStretch(2);
    auto* box = new QWidget(w);
    box->setMaximumWidth(620);
    auto* v = new QVBoxLayout(box);
    v->setSpacing(14);
    auto* logo = new QLabel(box);
    logo->setPixmap(Theme::logoPixmap(132, 2.0));
    v->addWidget(logo);
    v->addSpacing(8);
    auto* t = new QLabel(tr("Ta bibliothèque est vide"), box);
    t->setFont(Theme::font(34, QFont::Bold, true));
    v->addWidget(t);
    auto* d = new QLabel(tr("Ajoute le dossier où tu ranges tes jeux. Hoshi reconnaît tous les jeux Nintendo, de la NES "
                            "à la Switch 2, et les jeux Xbox Series, puis les lance avec le bon émulateur."), box);
    d->setWordWrap(true);
    d->setProperty("role", "muted");
    d->setFont(Theme::font(17));
    v->addWidget(d);
    v->addSpacing(6);
    auto* row = new QHBoxLayout;
    auto* add = new QPushButton(Theme::icon(QStringLiteral("plus"), QColor(Qt::white), 18),
                                tr("Ajouter un dossier de jeux"), box);
    add->setStyleSheet(Theme::primaryButtonStyle(Theme::Color::gold));
    add->setCursor(Qt::PointingHandCursor);
    auto* emus = new QPushButton(tr("Voir mes émulateurs"), box);
    emus->setMinimumHeight(44);
    row->addWidget(add);
    row->addWidget(emus);
    row->addStretch();
    v->addLayout(row);
    auto* hl = new QHBoxLayout;
    hl->addStretch();
    hl->addWidget(box);
    hl->addStretch();
    outer->addLayout(hl);
    outer->addStretch(3);
    connect(add, &QPushButton::clicked, this, &MainWindow::addFolder);
    connect(emus, &QPushButton::clicked, this, [this] { showPage(EmulatorsPageIdx); });
    return w;
}

QWidget* MainWindow::buildStatusBar() {
    // Plus de barre d'état permanente : une bulle de verre flotte en bas de la fenêtre le temps d'un
    // message, d'une recherche de jeux, d'un téléchargement ou d'une partie en cours.
    auto* w = new QWidget(m_backdrop);
    m_activity = w;
    w->setObjectName(QStringLiteral("activity"));
    w->setAttribute(Qt::WA_StyledBackground, true);
    w->setStyleSheet(QStringLiteral("#activity { background: rgba(20,16,44,0.94); border: 1px solid rgba(255,255,255,0.12); border-radius: 20px; }"));
    w->setFixedHeight(40);
    auto* h = new QHBoxLayout(w);
    h->setContentsMargins(18, 0, 14, 0);
    h->setSpacing(10);
    auto* star = new QLabel(w);
    QPixmap sp(28, 28);
    sp.setDevicePixelRatio(2);
    sp.fill(Qt::transparent);
    {
        QPainter p(&sp);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(Theme::Color::gold);
        p.drawPath(Theme::starPath(QPointF(7, 7), 6, 0.5));
    }
    star->setPixmap(sp);
    h->addWidget(star);
    m_statusText = new QLabel(w);
    m_statusText->setFont(Theme::font(14, QFont::Medium));
    h->addWidget(m_statusText);
    m_statusProgress = new QProgressBar(w);
    m_statusProgress->setFixedSize(120, 6);
    m_statusProgress->setRange(0, 0);
    m_statusProgress->hide();
    h->addWidget(m_statusProgress);
    m_cancelScan = new QToolButton(w);
    m_cancelScan->setText(tr("Annuler"));
    m_cancelScan->hide();
    connect(m_cancelScan, &QToolButton::clicked, this, [this] { m_scanner->cancel(); });
    h->addWidget(m_cancelScan);
    // Ajout de jeux (copie vers le dossier rangé) : on peut l'arrêter à tout moment.
    m_cancelCopy = new QToolButton(w);
    m_cancelCopy->setText(tr("Arrêter la copie"));
    m_cancelCopy->setIcon(Theme::icon(QStringLiteral("stop"), Theme::Color::danger, 14));
    m_cancelCopy->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_cancelCopy->setCursor(Qt::PointingHandCursor);
    m_cancelCopy->setToolTip(tr("Les jeux déjà copiés restent ajoutés ; celui en cours est effacé et l'original ne bouge pas."));
    m_cancelCopy->hide();
    connect(m_cancelCopy, &QToolButton::clicked, this, [this] {
        if (!m_org->isRunning())
            return;
        m_org->cancel();
        m_cancelCopy->setEnabled(false);
        m_statusProgress->setRange(0, 0);
        setStatus(tr("Arrêt de la copie…"));
    });
    h->addWidget(m_cancelCopy);
    m_playing = new QLabel(w);
    m_playing->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg(Theme::Color::teal.name()));
    h->addWidget(m_playing);
    m_stopGame = new QToolButton(w);
    m_stopGame->setText(tr("Arrêter"));
    m_stopGame->setIcon(Theme::icon(QStringLiteral("stop"), Theme::Color::danger, 14));
    m_stopGame->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_stopGame->setCursor(Qt::PointingHandCursor);
    m_stopGame->setToolTip(tr("Arrêter le jeu en cours"));
    m_stopGame->setStyleSheet(QStringLiteral("QToolButton { color: %1; font-weight: 700; border: 1px solid rgba(255,92,114,0.5); border-radius: 13px;"
                                             " padding: 3px 10px; background: rgba(255,92,114,0.12); }"
                                             "QToolButton:hover { background: rgba(255,92,114,0.25); }")
                                  .arg(Theme::Color::text.name()));
    m_stopGame->hide();
    m_cancelCopy->setStyleSheet(m_stopGame->styleSheet());
    connect(m_stopGame, &QToolButton::clicked, this, &MainWindow::stopGame);
    h->addWidget(m_stopGame);
    m_activityHide = new QTimer(this);
    m_activityHide->setSingleShot(true);
    m_activityHide->setInterval(4500);
    connect(m_activityHide, &QTimer::timeout, this, &MainWindow::refreshActivity);
    w->hide();
    m_backdrop->installEventFilter(this);
    return w;
}

void MainWindow::stopGame() {
    if (!m_launcher->isRunning())
        return;
    setStatus(tr("Arrêt de %1…").arg(m_launcher->runningTitle()));
    m_launcher->stop();
}

void MainWindow::setStatus(const QString& text) {
    m_statusText->setText(text);
    m_activityHide->start();
    refreshActivity();
}

void MainWindow::refreshActivity() {
    m_stopGame->setVisible(!m_playing->text().isEmpty());
    const bool busy = !m_statusProgress->isHidden() || !m_cancelScan->isHidden() || !m_cancelCopy->isHidden() || !m_playing->text().isEmpty();
    m_statusText->setVisible(!m_statusText->text().isEmpty() && (busy || m_activityHide->isActive()));
    const bool show = busy || (m_activityHide->isActive() && !m_statusText->text().isEmpty());
    if (show) {
        m_activity->adjustSize();
        positionActivity();
        m_activity->raise();
    }
    m_activity->setVisible(show);
}

void MainWindow::positionActivity() {
    if (!m_activity)
        return;
    const int w = qMin(m_activity->sizeHint().width(), m_backdrop->width() - 40);
    m_activity->resize(w, m_activity->height());
    m_activity->move((m_backdrop->width() - w) / 2, m_backdrop->height() - m_activity->height() - 18);
}

// ---------------------------------------------------------------------------
void MainWindow::startup() {
    m_lib->load();
    m_sidebar->rebuild();
    setCategory(m_sidebar->currentCategory());
    updateEmptyState();
    if (m_filter->rowCount() > 0)
        m_view->setCurrentIndex(m_filter->index(0, 0));
    m_view->setFocus();
    updateGamepadState();
    setStatus(tr("%1 dans la bibliothèque.").arg(countText(visibleCount(m_lib))));

    SelfUpdate::instance().cleanupOldFiles();
    EmulatorManager::instance().init(); // statut immédiat depuis le cache, détection en arrière-plan
    Tools::instance().checkVulkanAsync();
    QTimer::singleShot(1500, this, [] { HardwareInfo::instance().detectAsync(); }); // pour « Mon PC » et l'avis sur chaque jeu
    SaveManager::instance().reload();
    updateNavBadges();
    m_details->refresh();
    // Aucun dossier de jeux (nouvelle copie de Hoshi, réglages perdus) mais le dossier rangé existe : on le reprend.
    if (Settings::instance().romFolders().isEmpty()) {
        const QString organized = QDir::fromNativeSeparators(Organizer::defaultRoot());
        if (Organizer::isOrganized(organized)) {
            Settings::instance().setRomFolders({QDir::toNativeSeparators(organized)});
            Settings::instance().sync();
            qInfo("Dossier de jeux repris : %s", qUtf8Printable(organized));
        }
    }
    qInfo("Bibliothèque : %d élément(s), %d dossier(s) de jeux", m_lib->count(), int(Settings::instance().romFolders().size()));
    if (Settings::instance().scanOnStartup() && !Settings::instance().romFolders().isEmpty())
        QTimer::singleShot(300, this, &MainWindow::startScan);
    else
        m_covers->requestMissing();
    if (Settings::instance().value(QStringLiteral("app/autoUpdateCheck"), true).toBool() && !SelfUpdate::instance().repo().isEmpty())
        QTimer::singleShot(4000, this, [] { SelfUpdate::instance().check(false); });
}

void MainWindow::showPage(int page) {
    const bool changed = m_pages->currentIndex() != page;
    m_pages->setCurrentIndex(page);
    if (changed) { // fondu court : on voit que la page a changé
        QWidget* w = m_pages->currentWidget();
        auto* fx = new QGraphicsOpacityEffect(w);
        w->setGraphicsEffect(fx);
        auto* anim = new QPropertyAnimation(fx, "opacity", w);
        anim->setDuration(170);
        anim->setStartValue(0.0);
        anim->setEndValue(1.0);
        anim->setEasingCurve(QEasingCurve::OutCubic);
        connect(anim, &QPropertyAnimation::finished, w, [w] { w->setGraphicsEffect(nullptr); });
        anim->start(QAbstractAnimation::DeleteWhenStopped);
    }
    updateTabs();
    updateHero();
    if (page == SystemPageIdx)
        m_systemPage->activate();
    if (page == SavesPageIdx)
        m_savesPage->activate();
    if (page == EmulatorsPageIdx)
        m_emuPage->refresh();
    if (page == LibraryPage)
        m_view->setFocus();
    m_toast->reposition();
}

void MainWindow::updateNavBadges() {
    const int updates = EmulatorManager::instance().updatesAvailable();
    m_navEmus->setText(updates > 0 ? tr("Émulateurs (%1)").arg(updates) : tr("Émulateurs"));
    m_navEmus->setToolTip(updates > 0 ? tr("%n mise(s) à jour disponible(s)", nullptr, updates) : QString());
}

// --- Kit de co-op (Ocarina of Time à plusieurs) ---------------------------------------------
// Hoshi ne contient rien du kit : il le télécharge depuis la page du projet, le décompresse dans le
// dossier choisi et lance son fichier de démarrage. Le kit construit ensuite le jeu et se met à jour seul.
void MainWindow::playCoop(const QString& path) {
    const Game* g = m_lib->find(path);
    if (!g || !CoopKit::appliesTo(*g))
        return;
    if (m_launcher->isRunning()) {
        notify(tr("Ferme le jeu en cours avant de lancer le co-op."), true);
        return;
    }
    if (CoopKit::installed()) {
        startCoop(path);
        return;
    }
    const QString name = QString::fromLatin1(CoopKit::kName);
    QMessageBox box(this);
    box.setWindowTitle(tr("Jouer en co-op"));
    box.setIcon(QMessageBox::Information);
    box.setText(tr("%1 ajoute le jeu en ligne à plusieurs à « %2 ».").arg(name, g->displayTitle()));
    box.setInformativeText(
        tr("C'est un projet de fans indépendant de Hoshi, encore en pré-version. Hoshi télécharge son kit depuis sa page officielle ; "
           "le kit construit ensuite une version PC du jeu à partir de ton propre fichier, puis se met à jour tout seul.\n\n"
           "Il te faut :\n"
           "• une carte graphique NVIDIA RTX 20 ou AMD RX 6000, ou plus récente ;\n"
           "• 16 Go de mémoire et environ %1 Go libres sur le disque ;\n"
           "• 10 à 45 minutes pour la première construction, une seule fois ;\n"
           "• la même version du kit chez chaque joueur, et chacun sa propre copie du jeu.\n\n"
           "Windows Defender peut afficher une alerte sur les scripts du kit : le projet l'annonce comme une fausse alerte.")
            .arg(CoopKit::kNeededGb));
    QPushButton* install = box.addButton(tr("Installer le kit…"), QMessageBox::AcceptRole);
    QPushButton* have = box.addButton(tr("J'ai déjà le kit…"), QMessageBox::ActionRole);
    QPushButton* site = box.addButton(tr("Page du projet"), QMessageBox::HelpRole);
    box.addButton(tr("Annuler"), QMessageBox::RejectRole);
    box.setDefaultButton(install);
    box.exec();
    if (box.clickedButton() == site) {
        QDesktopServices::openUrl(QUrl(QString::fromLatin1(CoopKit::kWebsite)));
    } else if (box.clickedButton() == have) {
        const QString dir = QFileDialog::getExistingDirectory(this, tr("Dossier du kit %1").arg(name), QFileInfo(CoopKit::suggestedDir()).absolutePath());
        if (dir.isEmpty())
            return;
        if (!CoopKit::adopt(dir)) {
            QMessageBox::warning(this, tr("Jouer en co-op"), tr("« %1 » est introuvable dans ce dossier.").arg(QString::fromLatin1(CoopKit::kStartFile)));
            return;
        }
        startCoop(path);
    } else if (box.clickedButton() == install) {
        // Le kit construit le jeu sur place : il lui faut un dossier court, sur un disque qui a de la place.
        QString dir = CoopKit::suggestedDir();
        for (;;) {
            bool ok = false;
            dir = QInputDialog::getText(this, tr("Dossier du kit %1").arg(name),
                                        tr("Où installer le kit ? Choisis un dossier court, sur un disque avec %1 Go libres :").arg(CoopKit::kNeededGb),
                                        QLineEdit::Normal, dir, &ok)
                      .trimmed();
            if (!ok || dir.isEmpty())
                return;
            const QString warning = CoopKit::dirWarning(dir);
            if (warning.isEmpty())
                break;
            const auto answer = QMessageBox::warning(this, tr("Dossier du kit %1").arg(name), warning + QStringLiteral("\n\n") + tr("Installer ici quand même ?"),
                                                     QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
            if (answer == QMessageBox::Yes)
                break;
        }
        installCoopKit(dir, path);
    }
}

void MainWindow::installCoopKit(const QString& dir, const QString& gamePath) {
    const QString name = QString::fromLatin1(CoopKit::kName);
    auto* progress = new QProgressDialog(tr("Recherche de la dernière version de %1…").arg(name), QString(), 0, 0, this);
    progress->setWindowTitle(tr("Jouer en co-op"));
    progress->setWindowModality(Qt::WindowModal);
    progress->setMinimumDuration(0);
    progress->setAutoClose(false);
    progress->setAutoReset(false);
    progress->show();
    auto fail = [this, progress](const QString& why) {
        progress->deleteLater();
        QMessageBox box(QMessageBox::Warning, tr("Jouer en co-op"), tr("Le kit n'a pas pu être installé : %1").arg(why), QMessageBox::Ok, this);
        QPushButton* page = box.addButton(tr("Page du projet"), QMessageBox::HelpRole);
        box.exec();
        if (box.clickedButton() == page)
            QDesktopServices::openUrl(QUrl(QString::fromLatin1(CoopKit::kWebsite) + QStringLiteral("/releases")));
    };
    const QUrl api(QStringLiteral("https://api.github.com/repos/%1/releases?per_page=10").arg(QString::fromLatin1(CoopKit::kRepo)));
    Net::instance().get(api, this, [this, progress, fail, dir, gamePath, name](bool ok, const QByteArray& data, const QString& err) {
        CoopKit::Release rel;
        if (!ok || !CoopKit::pickRelease(data, &rel)) {
            fail(ok ? tr("aucun kit dans les dernières versions du projet") : err);
            return;
        }
        const QString zip = Paths::downloadsDir() + QLatin1Char('/') + rel.asset;
        progress->setLabelText(tr("Téléchargement de %1 %2…").arg(name, rel.version));
        Net::instance().download(
            QUrl(rel.url), zip, this,
            [progress](qint64 received, qint64 total) {
                if (total > 0) {
                    progress->setMaximum(1000);
                    progress->setValue(int(received * 1000 / total));
                }
            },
            [this, progress, fail, dir, gamePath, zip, rel, name](bool done, const QString& downloadError) {
                if (!done) {
                    fail(downloadError);
                    return;
                }
                progress->setMaximum(0);
                progress->setLabelText(tr("Installation…"));
                auto* watcher = new QFutureWatcher<QString>(this);
                connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher, progress, fail, gamePath, zip, rel, name] {
                    const QString error = watcher->result();
                    watcher->deleteLater();
                    QFile::remove(zip);
                    if (!error.isEmpty()) {
                        fail(error);
                        return;
                    }
                    progress->deleteLater();
                    qInfo("Kit de co-op %s installé dans %s", qUtf8Printable(rel.version), qUtf8Printable(CoopKit::installDir()));
                    notify(tr("%1 %2 est installé.").arg(name, rel.version));
                    startCoop(gamePath);
                });
                watcher->setFuture(QtConcurrent::run([zip, dir]() -> QString {
                    QString error;
                    return CoopKit::installZip(zip, dir, &error) ? QString() : (error.isEmpty() ? QStringLiteral("?") : error);
                }));
            });
    });
}

void MainWindow::startCoop(const QString& gamePath) {
    const Game* g = m_lib->find(gamePath);
    if (!g)
        return;
    // Au premier démarrage, le kit demande le jeu dans sa fenêtre : son chemin est prêt à être collé.
    const QString file = CoopKit::gameFileFor(*g);
    QGuiApplication::clipboard()->setText(file);
    if (!Settings::instance().value(QStringLiteral("extras/oot-coop/explained"), false).toBool()) {
        QMessageBox::information(
            this, tr("Jouer en co-op"),
            tr("Une fenêtre de commandes va s'ouvrir : c'est le kit %1.\n\n"
               "La première fois, il demande ton fichier de jeu. Son emplacement est déjà copié : fais un clic droit dans la fenêtre pour le coller, puis Entrée.\n\n%2\n\n"
               "Il construit ensuite le jeu (10 à 45 minutes, une seule fois). Dans le jeu, « Host » et « Join » sont dans l'onglet Multiplayer du menu : F1 au clavier, ou − et + ensemble à la manette.")
                .arg(QString::fromLatin1(CoopKit::kName), file));
        Settings::instance().setValue(QStringLiteral("extras/oot-coop/explained"), true);
    }
    QString error;
    if (!CoopKit::launch(&error)) {
        notify(error, true);
        return;
    }
    notify(tr("Kit %1 lancé. L'emplacement du jeu est copié, au cas où il le demande.").arg(QString::fromLatin1(CoopKit::kName)));
}

void MainWindow::notify(const QString& text, bool error) {
    m_toast->showMessage(text, error ? Theme::Color::danger : Theme::Color::teal, error ? 4500 : 2800);
}

void MainWindow::showFirstRunSummary() {
    if (m_firstRunShown)
        return;
    m_firstRunShown = true;
    Settings::instance().setFirstRunDone(true);
    Settings::instance().sync();
    auto& em = EmulatorManager::instance();
    QString found;
    QStringList missing;
    for (const auto& e : Registry::instance().emulators()) {
        const EmulatorStatus st = em.status(e.id);
        if (!st.installed()) {
            missing << e.name;
            continue;
        }
        QStringList chips;
        for (const auto& f : em.systemFiles(e.id)) {
            const QColor c = f.present ? Theme::Color::teal : (f.def.required ? Theme::Color::danger : Theme::Color::faint);
            chips << QStringLiteral("<span style='color:%1'>%2 %3</span>")
                         .arg(c.name(), f.present ? QStringLiteral("&#10003;") : QStringLiteral("&#10007;"), f.def.label.toHtmlEscaped());
        }
        found += QStringLiteral("<p style='margin:10px 0 0 0'><span style='font-size:17px; font-weight:700'>%1</span>"
                                "&nbsp;&nbsp;<span style='color:%2'>%3</span><br>"
                                "<span style='color:%4'>%5</span>%6</p>")
                     .arg(e.name.toHtmlEscaped(), Theme::Color::teal.name(), st.version.toHtmlEscaped(), Theme::Color::muted.name(),
                          QDir::toNativeSeparators(st.exe).toHtmlEscaped(),
                          chips.isEmpty() ? QString() : QStringLiteral("<br>") + chips.join(QStringLiteral("&nbsp;&nbsp;&nbsp;")));
    }
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Bienvenue dans Hoshi"));
    dlg.setMinimumWidth(680);
    auto* v = new QVBoxLayout(&dlg);
    v->setContentsMargins(26, 22, 26, 18);
    v->setSpacing(10);
    auto* title = new QLabel(tr("Ce que Hoshi a trouvé sur ton PC"), &dlg);
    title->setFont(Theme::font(26, QFont::Bold, true));
    v->addWidget(title);
    auto* body = new QLabel(&dlg);
    body->setTextFormat(Qt::RichText);
    body->setWordWrap(true);
    body->setTextInteractionFlags(Qt::TextSelectableByMouse);
    QString text = found.isEmpty() ? tr("<p>Aucun émulateur n'a été trouvé pour l'instant.</p>") : found;
    if (!missing.isEmpty())
        text += tr("<p style='margin-top:16px; color:%1'>Pas trouvés sur ce PC : %2. Tu peux les installer depuis la page "
                   "Émulateurs, en un clic pour la plupart.</p>").arg(Theme::Color::muted.name(), missing.join(QStringLiteral(", ")).toHtmlEscaped());
    body->setText(text);
    v->addWidget(body);
    v->addSpacing(8);
    auto* row = new QHBoxLayout;
    row->addStretch();
    QPushButton* add = nullptr;
    if (Settings::instance().romFolders().isEmpty())
        add = new QPushButton(tr("Ajouter un dossier de jeux"), &dlg);
    auto* emus = new QPushButton(tr("Voir les émulateurs"), &dlg);
    emus->setStyleSheet(Theme::primaryButtonStyle(Theme::Color::gold, true));
    auto* close = new QPushButton(tr("Fermer"), &dlg);
    if (add)
        row->addWidget(add);
    row->addWidget(emus);
    row->addWidget(close);
    v->addLayout(row);
    int choice = 0;
    connect(emus, &QPushButton::clicked, &dlg, [&] { choice = 1; dlg.accept(); });
    if (add)
        connect(add, &QPushButton::clicked, &dlg, [&] { choice = 2; dlg.accept(); });
    connect(close, &QPushButton::clicked, &dlg, &QDialog::reject);
    dlg.exec();
    if (choice == 1)
        showPage(EmulatorsPageIdx);
    else if (choice == 2)
        addFolder();
}

void MainWindow::closeEvent(QCloseEvent* e) {
    // Copie en cours : on demande, puis on l'arrête proprement (le fichier entamé est effacé, l'original reste).
    if (m_org->isRunning()) {
        QMessageBox box(QMessageBox::Question, tr("Copie en cours"),
                        tr("Hoshi est en train de copier des fichiers. Arrêter la copie et quitter ?"), QMessageBox::NoButton, this);
        box.setInformativeText(tr("Ce qui est déjà copié reste en place ; le fichier en cours est effacé et l'original ne bouge pas."));
        QPushButton* quit = box.addButton(tr("Arrêter et quitter"), QMessageBox::AcceptRole);
        box.addButton(tr("Continuer la copie"), QMessageBox::RejectRole);
        box.exec();
        if (box.clickedButton() != quit) {
            e->ignore();
            return;
        }
        m_org->cancel();
        QEventLoop wait;
        connect(m_org, &Organizer::finished, &wait, &QEventLoop::quit);
        QTimer::singleShot(20000, &wait, &QEventLoop::quit);
        if (m_org->isRunning())
            wait.exec();
    }
    Settings::instance().setWindowGeometry(saveGeometry());
    Settings::instance().setLastCategory(m_sidebar->currentCategory());
    Settings::instance().sync();
    m_scanner->cancel();
    m_lib->save();
    e->accept();
}

// Change la langue : le choix est enregistré, puis Hoshi se relance aussitôt dans la nouvelle langue.
void MainWindow::changeLanguage(const QString& lang) {
    const QString effective = lang == QLatin1String("auto") ? Lang::systemLanguage() : lang;
    qInfo("Langue demandée : %s (actuelle : %s)", qUtf8Printable(lang), qUtf8Printable(Lang::current()));
    Settings::instance().setValue(QStringLiteral("ui/language"), lang);
    Settings::instance().sync();
    if (effective == Lang::current())
        return;
    if (m_launcher->isRunning()) {
        notify(tr("La langue changera au prochain lancement de Hoshi : un jeu est en cours."), true);
        return;
    }
    Settings::instance().setWindowGeometry(saveGeometry());
    Settings::instance().sync();
    m_scanner->cancel();
    m_lib->save();
    QStringList args{QStringLiteral("--restarted")};
    QProcess::startDetached(QCoreApplication::applicationFilePath(), args);
    QCoreApplication::quit();
}

void MainWindow::changeEvent(QEvent* e) {
    QMainWindow::changeEvent(e);
    if (e->type() == QEvent::WindowStateChange || e->type() == QEvent::ActivationChange)
        updateGamepadState();
}

bool MainWindow::eventFilter(QObject* obj, QEvent* e) {
    if (e->type() == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(e);
        if (obj == m_view) {
            if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
                launchGame(currentPath());
                return true;
            }
            if (ke->key() == Qt::Key_Menu) {
                const QModelIndex idx = m_view->currentIndex();
                if (idx.isValid())
                    showGameMenu(currentPath(), m_view->viewport()->mapToGlobal(m_view->visualRect(idx).center()));
                return true;
            }
            // Taper du texte dans la grille lance la recherche.
            const QString t = ke->text();
            if (!t.isEmpty() && t.at(0).isPrint() && !t.at(0).isSpace() &&
                !(ke->modifiers() & (Qt::ControlModifier | Qt::AltModifier))) {
                m_search->setFocus();
                m_search->insert(t);
                return true;
            }
        } else if (obj == m_search) {
            if (ke->key() == Qt::Key_Down || ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
                m_view->setFocus();
                if (!m_view->currentIndex().isValid() && m_filter->rowCount() > 0)
                    m_view->setCurrentIndex(m_filter->index(0, 0));
                return true;
            }
            if (ke->key() == Qt::Key_Escape) {
                m_search->clear();
                m_view->setFocus();
                return true;
            }
        }
    } else if (obj == m_logo && e->type() == QEvent::MouseButtonRelease) {
        m_navHome->click();
        return true;
    } else if ((e->type() == QEvent::Resize || e->type() == QEvent::Show) && obj == m_libraryPage) {
        const QSize sz = m_libraryPage->size();
        m_details->setGeometry(sz.width() - m_details->width() - 16, 12, m_details->width(), sz.height() - 28);
        m_details->raise();
    } else if (e->type() == QEvent::Resize && obj == m_backdrop) {
        positionActivity();
        if (m_intro)
            m_intro->setGeometry(m_backdrop->rect());
    } else if (e->type() == QEvent::Resize && (obj == m_view || obj == m_view->viewport())) {
        relayoutGrid();
        m_toast->reposition();
    }
    return QMainWindow::eventFilter(obj, e);
}

// ---------------------------------------------------------------------------
void MainWindow::setCategory(const QString& id) {
    const QString keep = currentPath();
    m_onHome = id == QLatin1String("__home");
    m_filter->setCategory(m_onHome ? QStringLiteral("__all") : id);
    m_delegate->setShowSystem(id.startsWith(QLatin1String("__")));
    Settings::instance().setLastCategory(id);
    if (!m_onHome)
        m_lastLibraryCategory = id;
    m_filterRow->setVisible(!m_onHome); // pastilles, tri et taille : sans objet sur l'accueil
    if (m_onHome)
        m_home->refresh();
    updateTabs();
    updateHeader();
    updateEmptyState();
    updateHero();
    selectPath(keep);
    if (!m_view->currentIndex().isValid() && m_filter->rowCount() > 0)
        m_view->setCurrentIndex(m_filter->index(0, 0));
    m_view->viewport()->update();
}

void MainWindow::updateHeader() {
    const QString id = m_filter->category();
    const int shown = m_filter->rowCount();
    QString sub = id == QLatin1String("__addons") ? tr("%n contenu(s) additionnel(s)", nullptr, shown) : countText(shown);
    // Le nombre de jeux est déjà sur la pastille : on ne l'affiche ici que pendant une recherche.
    const bool searching = !m_search->text().trimmed().isEmpty();
    if (searching)
        sub = tr("%1 pour « %2 »").arg(countText(shown), m_search->text().trimmed());
    m_subtitle->setText(sub);
    m_subtitle->setVisible(searching);
}

void MainWindow::updateEmptyState() {
    m_details->setVisible(m_lib->count() > 0 && Settings::instance().detailsVisible() && !m_onHome);
    m_hero->setDetailsShown(m_details->isVisibleTo(m_details->parentWidget()));
    if (m_lib->count() == 0) {
        m_stack->setCurrentIndex(1);
    } else if (m_onHome) {
        m_stack->setCurrentIndex(3);
    } else if (m_filter->rowCount() == 0) {
        const QString q = m_search->text().trimmed();
        if (!q.isEmpty())
            m_noResults->setText(tr("Aucun jeu ne correspond à « %1 ».").arg(q));
        else if (m_filter->category() == QLatin1String("__fav"))
            m_noResults->setText(tr("Aucun favori pour l'instant.\nAppuie sur Y ou Ctrl+D sur un jeu pour l'ajouter ici."));
        else if (m_filter->category() == QLatin1String("__recent"))
            m_noResults->setText(tr("Les jeux que tu lances apparaîtront ici."));
        else if (m_filter->category() == QLatin1String("__addons"))
            m_noResults->setText(tr("Aucune mise à jour ni DLC trouvé.\nAjoute le dossier où tu les ranges, puis appuie sur F5."));
        else
            m_noResults->setText(tr("Aucun jeu pour cette console.\nAjoute un dossier qui en contient, puis appuie sur F5."));
        m_stack->setCurrentIndex(2);
    } else {
        m_stack->setCurrentIndex(0);
    }
}

void MainWindow::updateGamepadState() {
    const bool want = Settings::instance().gamepadEnabled() && !m_launcher->isRunning() &&
                      QGuiApplication::applicationState() == Qt::ApplicationActive && !isMinimized();
    m_pad->setEnabled(want);
    if (!want)
        m_padIcon->hide();
}

QString MainWindow::currentPath() const {
    const QModelIndex idx = m_view->currentIndex();
    return idx.isValid() ? idx.data(LibraryModel::PathRole).toString() : QString();
}

void MainWindow::selectPath(const QString& path) {
    if (path.isEmpty())
        return;
    const int src = m_lib->indexOf(path);
    if (src < 0)
        return;
    const QModelIndex idx = m_filter->mapFromSource(m_model->index(src, 0));
    if (idx.isValid()) {
        m_view->setCurrentIndex(idx);
        m_view->scrollTo(idx);
    }
}

// ---------------------------------------------------------------------------
void MainWindow::startScan() {
    const QStringList folders = Settings::instance().romFolders();
    if (folders.isEmpty()) {
        updateEmptyState();
        setStatus(tr("Aucun dossier de jeux. Ajoute un dossier pour commencer."));
        return;
    }
    if (m_scanner->isRunning())
        return;
    m_statusProgress->setRange(0, 0);
    m_statusProgress->show(); refreshActivity();
    m_cancelScan->show(); refreshActivity();
    setStatus(tr("Recherche des jeux…"));
    qInfo("Recherche des jeux dans : %s", qUtf8Printable(folders.join(QStringLiteral(" | "))));
    // Résultats précédents : les fichiers inchangés ne sont pas relus (scan incrémental).
    QHash<QString, DetectedRom> known;
    for (const Game& g : m_lib->games()) {
        if (!g.modified)
            continue;
        known.insert(Scanner::key(g.path), Library::toDetected(g));
    }
    // Quand la détection s'améliore (nouvelle version), tout est relu une fois.
    // Pareil après un changement de langue : les noms des mises à jour et DLC sont écrits dans la langue de l'interface.
    const QString scanLang = Settings::instance().value(QStringLiteral("library/lang"), QStringLiteral("fr")).toString();
    if (Settings::instance().value(QStringLiteral("library/detectorVersion")).toInt() < RomDetector::kVersion || scanLang != Lang::current()) {
        known.clear();
        Settings::instance().setValue(QStringLiteral("library/detectorVersion"), RomDetector::kVersion);
        Settings::instance().setValue(QStringLiteral("library/lang"), Lang::current());
    }
    m_scanner->start(folders, known);
}

void MainWindow::addFolder() {
    const QString d = QFileDialog::getExistingDirectory(this, tr("Choisir un dossier de jeux"));
    if (d.isEmpty())
        return;
    QStringList f = Settings::instance().romFolders();
    auto known = [&f](const QString& p) {
        for (const QString& x : f)
            if (QDir::cleanPath(QDir::fromNativeSeparators(x)).compare(QDir::cleanPath(QDir::fromNativeSeparators(p)), Qt::CaseInsensitive) == 0)
                return true;
        return false;
    };
    if (!known(d))
        f << QDir::toNativeSeparators(d);
    // Dossiers voisins qui contiennent aussi des jeux (ex. « dlc switch » à côté de « switch game ») : on propose de les ajouter.
    const QStringList exts = Registry::instance().allExtensions();
    const QSet<QString> extSet(exts.begin(), exts.end());
    QStringList siblings;
    QDir parent(d);
    if (parent.cdUp()) {
        const auto dirs = parent.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
        for (int i = 0; i < dirs.size() && i < 80; ++i) {
            const QString sd = dirs[i].absoluteFilePath();
            if (known(sd))
                continue;
            const auto files = QDir(sd).entryInfoList(QDir::Files, QDir::NoSort);
            for (int j = 0; j < files.size() && j < 300; ++j)
                if (extSet.contains(files[j].suffix().toLower())) {
                    siblings << QDir::toNativeSeparators(sd);
                    break;
                }
        }
    }
    if (!siblings.isEmpty()) {
        QStringList names;
        for (const QString& sdir : siblings)
            names << QStringLiteral("• ") + QFileInfo(sdir).fileName();
        QMessageBox box(QMessageBox::Question, tr("D'autres dossiers de jeux"),
                        tr("Ces dossiers voisins contiennent aussi des jeux, des mises à jour ou des DLC :"), QMessageBox::NoButton, this);
        box.setInformativeText(names.mid(0, 12).join(QLatin1Char('\n')));
        QPushButton* all = box.addButton(tr("Les ajouter aussi"), QMessageBox::AcceptRole);
        box.addButton(tr("Seulement celui-ci"), QMessageBox::RejectRole);
        box.exec();
        if (box.clickedButton() == all)
            f << siblings;
    }
    Settings::instance().setRomFolders(f);
    Settings::instance().sync();
    startScan();
}

void MainWindow::installEmulator(const QString& emuId, const QString& thenLaunchPath) {
    const EmulatorDef* e = Registry::instance().emulator(emuId);
    if (!e)
        return;
    if (!e->canAutoInstall()) {
        showPage(EmulatorsPageIdx);
        return;
    }
    m_pendingLaunch = thenLaunchPath;
    m_pendingLaunchEmu = emuId;
    m_toast->showMessage(tr("Installation de %1…").arg(e->name), Theme::Color::gold);
    EmulatorManager::instance().install(emuId);
}

void MainWindow::launchGame(const QString& path, const QString& emulatorId) {
    const Game* g = m_lib->find(path);
    if (!g)
        return;
    if (g->isAddon) { // une mise à jour ou un DLC ne se lance pas seul : on va au jeu
        if (const Game* base = m_lib->baseFor(*g)) {
            goToGame(base->path);
            notify(tr("Les mises à jour et DLC s'utilisent avec leur jeu : « %1 ».").arg(base->displayTitle()));
        } else {
            notify(tr("Une mise à jour ou un DLC ne se lance pas seul, et son jeu n'est pas dans ta bibliothèque."), true);
        }
        return;
    }
    const bool pcGame = g->system() == QLatin1String("pc"); // fan game, jeu PC : lancé directement
    auto& em = EmulatorManager::instance();
    const QString emuId = pcGame ? QString() : (emulatorId.isEmpty() ? em.emulatorFor(*g) : emulatorId);
    const EmulatorDef* emu = Registry::instance().emulator(emuId);
    if (!pcGame && !emu) {
        QMessageBox::warning(this, tr("Lancement impossible"), tr("Aucun émulateur ne prend en charge cette console."));
        return;
    }
    if (!pcGame) {
    // 1. Émulateur absent : proposer de l'installer.
    if (!em.isInstalled(emuId)) {
        QMessageBox box(this);
        box.setIcon(QMessageBox::Question);
        box.setWindowTitle(tr("%1 n'est pas installé").arg(emu->name));
        box.setText(tr("Pour jouer à « %1 », Hoshi a besoin de %2.").arg(g->displayTitle(), emu->name));
        QPushButton* install = nullptr;
        if (emu->canAutoInstall()) {
            box.setInformativeText(tr("Hoshi peut télécharger la dernière version officielle, puis lancer le jeu."));
            install = box.addButton(tr("Installer et jouer"), QMessageBox::AcceptRole);
        } else {
            box.setInformativeText(tr("Télécharge-le sur son site officiel, puis indique son exécutable dans la page Émulateurs."));
        }
        QPushButton* page = box.addButton(tr("Voir les émulateurs"), QMessageBox::ActionRole);
        box.addButton(tr("Annuler"), QMessageBox::RejectRole);
        box.exec();
        if (install && box.clickedButton() == install)
            installEmulator(emu->id, path);
        else if (box.clickedButton() == page)
            showPage(EmulatorsPageIdx);
        return;
    }
    // 2. Fichiers système obligatoires manquants (clés, firmware).
    const QStringList missing = em.missingRequired(emuId);
    if (!missing.isEmpty()) {
        QMessageBox box(this);
        box.setIcon(QMessageBox::Warning);
        box.setWindowTitle(tr("Fichiers manquants pour %1").arg(emu->name));
        box.setText(tr("Il manque à %1 : %2.").arg(emu->name, missing.join(QStringLiteral(", "))));
        box.setInformativeText(tr("Sans ces fichiers extraits de ta console, le jeu ne démarrera probablement pas. "
                                  "La page Émulateurs permet d'importer tes clés."));
        QPushButton* page = box.addButton(tr("Voir les émulateurs"), QMessageBox::AcceptRole);
        QPushButton* anyway = box.addButton(tr("Lancer quand même"), QMessageBox::ActionRole);
        box.addButton(tr("Annuler"), QMessageBox::RejectRole);
        box.exec();
        if (box.clickedButton() == page) {
            showPage(EmulatorsPageIdx);
            return;
        }
        if (box.clickedButton() != anyway)
            return;
    }
    // 3. Runtime Visual C++ (Windows).
    if (emu->needs.contains(QStringLiteral("vcredist")) && !Tools::instance().status(QStringLiteral("vcredist")).ok &&
        !Settings::instance().value(QStringLiteral("tools/ignoreVcredist"), false).toBool()) {
        QMessageBox box(this);
        box.setIcon(QMessageBox::Warning);
        box.setWindowTitle(tr("Runtime Visual C++"));
        box.setText(tr("%1 a besoin du runtime Microsoft Visual C++ 2015-2022 (x64), absent ou trop ancien sur ce PC.").arg(emu->name));
        box.setInformativeText(Tools::instance().status(QStringLiteral("vcredist")).detail);
        QPushButton* install = box.addButton(tr("L'installer"), QMessageBox::AcceptRole);
        QPushButton* anyway = box.addButton(tr("Lancer quand même"), QMessageBox::ActionRole);
        box.addButton(tr("Annuler"), QMessageBox::RejectRole);
        box.exec();
        if (box.clickedButton() == install) {
            Tools::instance().install(QStringLiteral("vcredist"));
            notify(tr("Téléchargement du runtime Visual C++…"));
            return;
        }
        if (box.clickedButton() != anyway)
            return;
        Settings::instance().setValue(QStringLiteral("tools/ignoreVcredist"), true);
    }
    } // !pcGame
    QString err;
    if (!m_launcher->launch(*g, emuId, &err)) {
        QMessageBox::warning(this, tr("Lancement impossible"), err);
        return;
    }
    m_lib->update(path, [](Game& x) {
        x.lastPlayed = QDateTime::currentDateTime();
        x.playCount += 1;
    });
    // Plein écran : la touche pour en sortir, dans Hoshi et par-dessus le jeu qui s'ouvre.
    if (const QString exitKey = m_launcher->exitFullscreenKey(); !exitKey.isEmpty()) {
        m_toast->showMessage(tr("Lancement de « %1 » avec %2\nPour quitter le plein écran : %3").arg(g->displayTitle(), emu->name, exitKey),
                             Theme::categoryColor(g->system()), 6000);
        m_fsHint->showKey(exitKey);
    } else {
        m_toast->showMessage(tr("Lancement de « %1 » avec %2").arg(g->displayTitle(), emu->name), Theme::categoryColor(g->system()));
    }
    if (Settings::instance().minimizeWhileRunning())
        QTimer::singleShot(1500, this, [this] {
            if (m_launcher->isRunning())
                showMinimized();
        });
}

void MainWindow::toggleFavorite(const QString& path) {
    if (path.isEmpty())
        return;
    bool fav = false;
    m_lib->update(path, [&](Game& g) {
        g.favorite = !g.favorite;
        fav = g.favorite;
    });
    m_toast->showMessage(fav ? tr("Ajouté aux favoris") : tr("Retiré des favoris"), Theme::Color::pink, 1400);
}

void MainWindow::renameGame(const QString& path) {
    const Game* g = m_lib->find(path);
    if (!g)
        return;
    bool ok = false;
    const QString t = QInputDialog::getText(this, tr("Renommer"), tr("Titre affiché (laisse vide pour revenir au titre détecté) :"),
                                            QLineEdit::Normal, g->displayTitle(), &ok);
    if (!ok)
        return;
    m_lib->update(path, [&](Game& x) { x.customTitle = (t.trimmed() == x.title) ? QString() : t.trimmed(); });
}

void MainWindow::showCoverMenu(const QString& path, const QPoint& pos) {
    const Game* g = m_lib->find(path);
    if (!g)
        return;
    QMenu menu(this);
    menu.addAction(tr("Choisir une image…"), this, [this, path] {
        const QString f = QFileDialog::getOpenFileName(this, tr("Choisir une jaquette"), QString(),
                                                       tr("Images (*.png *.jpg *.jpeg *.webp *.bmp)"));
        if (f.isEmpty())
            return;
        QString err;
        if (!m_covers->setCustomCover(path, f, &err))
            QMessageBox::warning(this, tr("Jaquette"), err);
    });
    menu.addAction(tr("Rechercher en ligne"), this, [this, path] {
        if (const Game* x = m_lib->find(path)) {
            m_covers->request(*x, true);
            m_toast->showMessage(tr("Recherche de la jaquette…"), Theme::Color::gold, 1500);
        }
    });
    QAction* clear = menu.addAction(tr("Retirer la jaquette"), this, [this, path] {
        m_lib->update(path, [](Game& x) { x.coverPath.clear(); });
    });
    clear->setEnabled(!g->coverPath.isEmpty());
    menu.exec(pos);
}

void MainWindow::showGameMenu(const QString& path, const QPoint& pos) {
    const Game* g = m_lib->find(path);
    if (!g)
        return;
    const Game game = *g; // copie : le menu peut modifier la bibliothèque
    QMenu menu(this);
    QAction* play = menu.addAction(Theme::icon(QStringLiteral("play")), tr("Jouer"), this, [this, path] { launchGame(path); });
    play->setEnabled(!m_launcher->isRunning());
    QMenu* with = menu.addMenu(tr("Jouer avec"));
    for (const EmulatorDef* e : Registry::instance().emulatorsFor(game.system())) {
        const bool found = EmulatorManager::instance().isInstalled(e->id);
        with->addAction(found ? e->name : tr("%1 (non installé)").arg(e->name), this, [this, path, id = e->id] { launchGame(path, id); });
    }
    with->setEnabled(!m_launcher->isRunning());
    menu.addSeparator();
    menu.addAction(Theme::icon(game.favorite ? QStringLiteral("star-filled") : QStringLiteral("star"), Theme::Color::pink),
                   game.favorite ? tr("Retirer des favoris") : tr("Ajouter aux favoris"), this, [this, path] { toggleFavorite(path); });
    menu.addAction(tr("Renommer…"), this, [this, path] { renameGame(path); });

    QMenu* sysMenu = menu.addMenu(tr("Changer de console"));
    const QString ext = QFileInfo(game.path).suffix().toLower();
    QStringList candidates = Registry::instance().systemsForExtension(ext);
    if (candidates.isEmpty())
        candidates << game.system();
    for (const QString& sid : candidates) {
        const SystemInfo* s = Registry::instance().system(sid);
        QAction* a = sysMenu->addAction(s ? s->name : sid, this, [this, path, sid] {
            m_lib->update(path, [&](Game& x) { x.systemOverride = (sid == x.systemId) ? QString() : sid; });
            m_sidebar->refreshCounts();
            if (m_home)
                m_home->refresh();
        });
        a->setCheckable(true);
        a->setChecked(sid == game.system());
    }
    sysMenu->setEnabled(candidates.size() > 1);

    QMenu* coverMenu = menu.addMenu(tr("Jaquette"));
    coverMenu->addAction(tr("Choisir une image…"), this, [this, path] {
        const QString f = QFileDialog::getOpenFileName(this, tr("Choisir une jaquette"), QString(),
                                                       tr("Images (*.png *.jpg *.jpeg *.webp *.bmp)"));
        if (f.isEmpty())
            return;
        QString err;
        if (!m_covers->setCustomCover(path, f, &err))
            QMessageBox::warning(this, tr("Jaquette"), err);
    });
    coverMenu->addAction(tr("Rechercher en ligne"), this, [this, path] {
        if (const Game* x = m_lib->find(path))
            m_covers->request(*x, true);
    });
    menu.addSeparator();
    menu.addAction(Theme::icon(QStringLiteral("folder")), tr("Ouvrir le dossier du jeu"), this, [path] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
    });
    menu.addAction(tr("Copier le chemin"), this, [path] { QApplication::clipboard()->setText(QDir::toNativeSeparators(path)); });
    menu.addSeparator();
    menu.addAction(tr("Retirer de la bibliothèque"), this, [this, path] {
        QStringList pc = Settings::instance().value(QStringLiteral("pc/games")).toStringList();
        pc.removeIf([&](const QString& p) { return QDir::cleanPath(QDir::fromNativeSeparators(p)).compare(QDir::cleanPath(QDir::fromNativeSeparators(path)), Qt::CaseInsensitive) == 0; });
        Settings::instance().setValue(QStringLiteral("pc/games"), pc);
        m_lib->remove(path);
    });
    menu.exec(pos);
}

void MainWindow::debugShow(const QString& what) {
    if (what == QLatin1String("overlay")) { // capture de l'afficheur de performance, à côté de la capture principale
        m_overlay->start(QCoreApplication::applicationPid(), QStringLiteral("Hoshi Odyssey"));
        QTimer::singleShot(2600, this, [this] {
            m_overlay->grab().save(qEnvironmentVariable("HOSHI_SCREENSHOT") + QStringLiteral("-overlay.png"));
        });
        return;
    }
    if (what.startsWith(QLatin1String("fshint:"))) { // capture de la bulle « Pour quitter le plein écran »
        m_fsHint->showKey(what.mid(7), 0, 60000);
        QTimer::singleShot(1200, this, [this] {
            m_fsHint->grab().save(qEnvironmentVariable("HOSHI_SCREENSHOT") + QStringLiteral("-fshint.png"));
        });
        return;
    }
    if (what == QLatin1String("organize")) {
        openOrganizer();
        return;
    }
    if (what.startsWith(QLatin1String("lang:"))) {
        changeLanguage(what.mid(5));
        return;
    }
    if (what.startsWith(QLatin1String("coop:"))) {
        for (const Game& g : m_lib->games())
            if (g.displayTitle().startsWith(what.mid(5)))
                return playCoop(g.path);
        return;
    }
    if (what.startsWith(QLatin1String("select:"))) {
        for (const Game& g : m_lib->games())
            if (g.displayTitle().startsWith(what.mid(7)))
                return goToGame(g.path);
        return;
    }
    m_sidebar->selectCategory(what);
}

void MainWindow::updateHero() {
    // Projecteur : le dernier jeu lancé sur l'accueil, le jeu sélectionné dans la bibliothèque.
    // Le fond de la fenêtre reprend l'image du jeu mis en avant.
    const bool library = m_pages->currentIndex() == LibraryPage;
    bool shown = false;
    if (library && m_lib->count() > 0) {
        if (m_onHome) {
            shown = m_search->text().trimmed().isEmpty() && height() >= 640 && m_hero->showResume();
            m_home->setSkipPath(shown ? m_hero->path() : QString());
        } else {
            const bool ok = m_hero->showGame(currentPath());
            shown = ok && height() >= 780 && m_stack->currentIndex() == 0;
        }
    }
    m_hero->setVisible(shown);
    const bool art = library && (shown || (!m_onHome && !currentPath().isEmpty()));
    const QString cat = m_onHome ? QStringLiteral("__home") : m_filter->category();
    m_backdrop->setScene(art ? m_hero->image() : QString(),
                         library ? Theme::categoryColor(art ? m_hero->path().isEmpty() ? cat : systemOf(m_hero->path()) : cat) : Theme::Color::aurora1);
}

QString MainWindow::systemOf(const QString& path) const {
    const Game* g = m_lib->find(path);
    return g ? g->system() : QString();
}

namespace {
bool isEmulatorFile(const QString& f) {
    for (const char* ext : {".zip", ".7z", ".exe", ".msi"})
        if (f.endsWith(QLatin1String(ext), Qt::CaseInsensitive))
            return true;
    return false;
}
QStringList droppedPaths(const QMimeData* md) {
    QStringList out;
    if (md && md->hasUrls())
        for (const QUrl& u : md->urls())
            if (u.isLocalFile())
                out << u.toLocalFile();
    return out;
}
} // namespace

// Glisser sur la fenêtre : des jeux (ou un dossier de jeux) → ajoutés et rangés ;
// l'archive ou l'installateur d'un émulateur → mise à jour de cet émulateur.
void MainWindow::dragEnterEvent(QDragEnterEvent* e) {
    if (!droppedPaths(e->mimeData()).isEmpty())
        e->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent* e) {
    const QStringList paths = droppedPaths(e->mimeData());
    if (paths.isEmpty())
        return;
    e->acceptProposedAction();
    QStringList games, pcGames;
    QString emuFile;
    for (const QString& p : paths) {
        if (QFileInfo(p).isDir() && RomDetector::detectPcGame(p, true)) { // dossier d'un fan game
            pcGames << RomDetector::detectPcGame(p, true)->path;
        } else if (p.endsWith(QLatin1String(".exe"), Qt::CaseInsensitive) &&
                   EmulatorManager::instance().classifyFile(p).kind == EmulatorManager::FileKind::Unknown) {
            pcGames << p; // un .exe qui n'est pas un émulateur : un jeu PC
        } else if (isEmulatorFile(p)) {
            emuFile = p;
        } else {
            games << p;
        }
    }
    if (!pcGames.isEmpty())
        addPcGames(pcGames);
    if (!games.isEmpty()) {
        importGames(games);
        return;
    }
    if (!pcGames.isEmpty())
        return;
    if (!emuFile.isEmpty() && EmulatorsPage::installFromFile(this, emuFile))
        showPage(EmulatorsPageIdx);
}

// Jeux PC et fan games : ajoutés là où ils sont (ils gardent leurs sauvegardes et leurs raccourcis).
void MainWindow::addPcGames(const QStringList& exes) {
    QStringList list = Settings::instance().value(QStringLiteral("pc/games")).toStringList();
    QStringList titles, added;
    for (const QString& e : exes) {
        const auto r = RomDetector::detectPcGame(e, false);
        if (!r)
            continue;
        titles << r->title + (r->internalTitle.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(r->internalTitle));
        if (!list.contains(r->path, Qt::CaseInsensitive)) {
            list << r->path;
            added << r->path;
        }
    }
    if (titles.isEmpty()) {
        notify(tr("Aucun jeu trouvé dans ce que tu as déposé."), true);
        return;
    }
    if (QMessageBox::question(this, tr("Ajouter des jeux PC"),
                              tr("Ajouter à « Jeux PC et fan games » ?\n\n• %1\n\nIls se lanceront directement, sans émulateur, depuis leur dossier actuel.")
                                  .arg(titles.join(QStringLiteral("\n• ")))) != QMessageBox::Yes)
        return;
    Settings::instance().setValue(QStringLiteral("pc/games"), list);
    Settings::instance().sync();
    m_selectAfterScan = added.isEmpty() ? QString() : added.first();
    startScan();
}

void MainWindow::chooseGamesToImport() {
    const QStringList exts = Registry::instance().allExtensions();
    QStringList patterns;
    for (const QString& x : exts)
        patterns << QStringLiteral("*.") + x;
    const QStringList files = QFileDialog::getOpenFileNames(this, tr("Ajouter des jeux"),
                                                            QStandardPaths::writableLocation(QStandardPaths::DownloadLocation),
                                                            tr("Jeux, mises à jour et DLC (%1)").arg(patterns.join(QLatin1Char(' '))));
    if (!files.isEmpty())
        importGames(files);
}

void MainWindow::importGames(const QStringList& paths) {
    if (m_org->isRunning()) {
        notify(tr("Un rangement est déjà en cours, réessaie dans un instant."), true);
        return;
    }
    Organizer::Plan plan = m_org->planImport(paths, false);
    if (plan.moves.isEmpty()) {
        if (plan.alreadyInPlace > 0) {
            m_selectAfterScan = plan.importedPaths.value(0);
            startScan();
            notify(tr("Ces jeux sont déjà dans « %1 » : ils apparaissent dans ta bibliothèque.").arg(QFileInfo(plan.options.root).fileName()));
        } else {
            notify(tr("Aucun jeu reconnu dans ce que tu as déposé."), true);
        }
        return;
    }
    // Aperçu : où va chaque fichier.
    QStringList lines;
    for (int i = 0; i < plan.moves.size() && i < 8; ++i) {
        const auto& m = plan.moves[i];
        lines << QStringLiteral("• %1  →  %2\\%3").arg(m.label, Organizer::kindFolder(m.kind), m.group);
    }
    if (plan.moves.size() > 8)
        lines << tr("… et %n autre(s)", nullptr, int(plan.moves.size() - 8));
    if (plan.unknown > 0)
        lines << QString() << tr("%n fichier(s) ignoré(s) : ce ne sont pas des jeux reconnus.", nullptr, plan.unknown);
    if (!plan.warnings.isEmpty())
        lines << QString() << plan.warnings;
    QMessageBox box(QMessageBox::Question, tr("Ajouter des jeux"),
                    tr("Ajouter %n élément(s) à ta bibliothèque ? Ils seront rangés dans « %1 ».", nullptr, int(plan.moves.size()))
                        .arg(QDir::toNativeSeparators(plan.options.root)),
                    QMessageBox::NoButton, this);
    box.setInformativeText(lines.join(QLatin1Char('\n')));
    QPushButton* move = box.addButton(tr("Déplacer"), QMessageBox::AcceptRole);
    QPushButton* copy = box.addButton(tr("Copier"), QMessageBox::ActionRole);
    box.addButton(tr("Annuler"), QMessageBox::RejectRole);
    move->setToolTip(tr("Sur le même disque, c'est instantané."));
    copy->setToolTip(tr("L'original reste où il est (utile depuis une clé USB)."));
    box.setDefaultButton(move);
    box.exec();
    if (box.clickedButton() != move && box.clickedButton() != copy)
        return;
    if (box.clickedButton() == copy)
        plan = m_org->planImport(paths, true);
    m_importing = true;
    m_copyClock.start();
    m_copyRefresh.invalidate();
    m_cancelCopy->setEnabled(true);
    m_cancelCopy->setVisible(plan.copyBytes > 0 || plan.options.keepSource); // simple renommage : instantané, rien à arrêter
    setStatus(tr("Ajout des jeux…"));
    m_statusProgress->setRange(0, 1000);
    m_statusProgress->setValue(0);
    m_statusProgress->show(); refreshActivity();
    m_org->run(plan);
}

void MainWindow::resizeEvent(QResizeEvent* e) {
    QMainWindow::resizeEvent(e);
    if (m_hero)
        updateHero();
}

void MainWindow::goToGame(const QString& path) {
    const Game* g = m_lib->find(path);
    if (!g)
        return;
    showPage(LibraryPage);
    const QModelIndex idx = m_filter->mapFromSource(m_model->index(m_lib->indexOf(path), 0));
    if (m_onHome || !idx.isValid()) { // depuis l'accueil, on ouvre la liste des jeux pour montrer celui-ci
        m_search->clear();
        const QString cat = g->isAddon && Settings::instance().hideAddons() ? QStringLiteral("__addons") : QStringLiteral("__all");
        m_sidebar->selectCategory(cat);
        setCategory(cat);
    }
    selectPath(path);
}

void MainWindow::openOrganizer() {
    if (m_launcher->isRunning()) {
        notify(tr("Ferme le jeu en cours avant de ranger tes fichiers."), true);
        return;
    }
    if (m_scanner->isRunning())
        m_scanner->cancel();
    const QString keep = currentPath();
    OrganizeDialog dlg(m_org, this);
    dlg.exec();
    SaveManager::instance().reload();
    m_sidebar->refreshCounts();
    if (m_home)
        m_home->refresh();
    m_emuPage->refresh();
    selectPath(keep);
}

void MainWindow::toggleFullscreen() {
    if (isFullScreen())
        showNormal();
    else
        showFullScreen();
}

void MainWindow::relayoutGrid() {
    // Colonnes qui remplissent toute la largeur : l'espace restant est réparti entre les cartes.
    // On réserve toujours la place de la barre de défilement pour éviter les oscillations.
    const int sb = m_view->verticalScrollBar()->isVisible() ? 0 : m_view->verticalScrollBar()->sizeHint().width();
    const int avail = m_view->viewport()->width() - sb - 4;
    const QSize card = m_delegate->cardSize();
    const int cols = qMax(1, avail / card.width());
    const int cellW = qMax(card.width(), avail / cols);
    const QSize grid(cellW, card.height());
    if (m_view->gridSize() != grid)
        m_view->setGridSize(grid);
}

void MainWindow::sendKey(QWidget* target, int key, Qt::KeyboardModifiers mods) {
    if (!target)
        return;
    QKeyEvent press(QEvent::KeyPress, key, mods);
    QKeyEvent release(QEvent::KeyRelease, key, mods);
    QApplication::sendEvent(target, &press);
    QApplication::sendEvent(target, &release);
}

void MainWindow::onGamepad(Gamepad::Action a) {
    // Menu contextuel ouvert : la manette le pilote.
    if (QWidget* popup = QApplication::activePopupWidget()) {
        switch (a) {
        case Gamepad::Up: sendKey(popup, Qt::Key_Up); break;
        case Gamepad::Down: sendKey(popup, Qt::Key_Down); break;
        case Gamepad::Left: sendKey(popup, Qt::Key_Left); break;
        case Gamepad::Right: sendKey(popup, Qt::Key_Right); break;
        case Gamepad::Accept: sendKey(popup, Qt::Key_Return); break;
        case Gamepad::Back:
        case Gamepad::Menu: sendKey(popup, Qt::Key_Escape); break;
        default: break;
        }
        return;
    }
    if (QWidget* modal = QApplication::activeModalWidget()) {
        if (a == Gamepad::Back)
            sendKey(modal, Qt::Key_Escape);
        return;
    }
    // Pages Émulateurs / Sauvegardes / Paramètres : navigation entre les boutons.
    if (m_pages->currentIndex() != LibraryPage) {
        QWidget* focus = QApplication::focusWidget();
        switch (a) {
        case Gamepad::Up:
        case Gamepad::Left: focusNextPrevChild(false); break;
        case Gamepad::Down:
        case Gamepad::Right: focusNextPrevChild(true); break;
        case Gamepad::Accept:
            if (auto* b = qobject_cast<QAbstractButton*>(focus))
                b->click();
            break;
        case Gamepad::Back: showPage(LibraryPage); break;
        case Gamepad::PrevCategory:
        case Gamepad::NextCategory:
            showPage(LibraryPage);
            m_sidebar->step(a == Gamepad::NextCategory ? 1 : -1);
            break;
        case Gamepad::Options: toggleFullscreen(); break;
        default: break;
        }
        return;
    }
    if (m_onHome && m_stack->currentIndex() == 3) { // accueil : la manette parcourt le mur des consoles
        if (!m_home->hasFocus())
            m_home->setFocus();
        switch (a) {
        case Gamepad::Up: sendKey(m_home, Qt::Key_Up); break;
        case Gamepad::Down: sendKey(m_home, Qt::Key_Down); break;
        case Gamepad::Left: sendKey(m_home, Qt::Key_Left); break;
        case Gamepad::Right: sendKey(m_home, Qt::Key_Right); break;
        case Gamepad::Accept: sendKey(m_home, Qt::Key_Return); break;
        case Gamepad::PrevCategory: m_sidebar->step(-1); break;
        case Gamepad::NextCategory: m_sidebar->step(+1); break;
        case Gamepad::Options: toggleFullscreen(); break;
        default: break;
        }
        return;
    }
    if (!m_view->hasFocus())
        m_view->setFocus();
    switch (a) {
    case Gamepad::Up: sendKey(m_view, Qt::Key_Up); break;
    case Gamepad::Down: sendKey(m_view, Qt::Key_Down); break;
    case Gamepad::Left: sendKey(m_view, Qt::Key_Left); break;
    case Gamepad::Right: sendKey(m_view, Qt::Key_Right); break;
    case Gamepad::PageUp: sendKey(m_view, Qt::Key_PageUp); break;
    case Gamepad::PageDown: sendKey(m_view, Qt::Key_PageDown); break;
    case Gamepad::Accept: launchGame(currentPath()); break;
    case Gamepad::Back:
        if (!m_search->text().isEmpty())
            m_search->clear();
        else if (isFullScreen())
            showNormal();
        break;
    case Gamepad::PrevCategory: m_sidebar->step(-1); break;
    case Gamepad::NextCategory: m_sidebar->step(+1); break;
    case Gamepad::Favorite: toggleFavorite(currentPath()); break;
    case Gamepad::Menu: {
        const QModelIndex idx = m_view->currentIndex();
        if (idx.isValid())
            showGameMenu(currentPath(), m_view->viewport()->mapToGlobal(m_view->visualRect(idx).center()));
        break;
    }
    case Gamepad::Options: toggleFullscreen(); break;
    }
}
