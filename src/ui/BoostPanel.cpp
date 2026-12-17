#include "BoostPanel.h"

#include "../core/FpsMonitor.h"
#include "../core/GameBoost.h"
#include "../core/HardwareInfo.h"
#include "Theme.h"

#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QGridLayout>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QUrl>
#include <QHBoxLayout>
#include <QLabel>
#include <QLinearGradient>
#include <QPainter>
#include <QSlider>
#include <QVBoxLayout>
#include <QVariantAnimation>

// ===========================================================================
Switch::Switch(QWidget* parent) : QAbstractButton(parent) {
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    setFixedSize(46, 26);
    m_anim = new QVariantAnimation(this);
    m_anim->setDuration(160);
    m_anim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        m_pos = v.toReal();
        update();
    });
    connect(this, &QAbstractButton::toggled, this, [this](bool on) {
        m_anim->stop();
        m_anim->setStartValue(m_pos);
        m_anim->setEndValue(on ? 1.0 : 0.0);
        m_anim->start();
    });
}

void Switch::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    if (!m_anim->state() && qAbs(m_pos - (isChecked() ? 1.0 : 0.0)) > 0.01)
        m_pos = isChecked() ? 1.0 : 0.0; // changé sans animation (setChecked avant affichage)
    const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, isEnabled() ? 30 : 12));
    p.drawRoundedRect(r, r.height() / 2, r.height() / 2);
    if (m_pos > 0.01) {
        QLinearGradient g(r.topLeft(), r.topRight());
        QColor a = Theme::Color::aurora1, b = Theme::Color::aurora2;
        a.setAlphaF(m_pos * (isEnabled() ? 1.0 : 0.4));
        b.setAlphaF(m_pos * (isEnabled() ? 1.0 : 0.4));
        g.setColorAt(0, a);
        g.setColorAt(1, b);
        p.setBrush(g);
        p.drawRoundedRect(r, r.height() / 2, r.height() / 2);
    }
    const qreal d = r.height() - 6;
    const QPointF c(r.left() + 3 + d / 2 + (r.width() - d - 6) * m_pos, r.center().y());
    p.setBrush(isEnabled() ? QColor(Qt::white) : Theme::Color::faint);
    p.drawEllipse(c, d / 2, d / 2);
    if (hasFocus()) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(Qt::white, 1.5));
        p.drawRoundedRect(r.adjusted(-1, -1, 1, 1), r.height() / 2 + 1, r.height() / 2 + 1);
    }
}

// ===========================================================================
namespace {
QComboBox* combo(QWidget* parent, const QList<QPair<QString, QVariant>>& items, const QVariant& current) {
    auto* c = new QComboBox(parent);
    for (const auto& [label, value] : items)
        c->addItem(label, value);
    c->setCurrentIndex(qMax(0, c->findData(current)));
    c->setMinimumWidth(180);
    c->setFixedHeight(34);
    c->setStyleSheet(QStringLiteral("QComboBox { border-radius: 17px; padding-left: 14px; }"));
    return c;
}
} // namespace

BoostPanel::BoostPanel(QWidget* parent) : QWidget(parent) {
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(14);
    const bool win = GameBoost::isWindows();
    outer->addWidget(buildAllGames());
    auto* grid = new QHBoxLayout;
    grid->setSpacing(14);
    outer->addLayout(grid);

    // --- Pendant le jeu ---------------------------------------------------------------------
    QWidget* play = card(QStringLiteral("boostPlay"), tr("Pendant le jeu"));
    auto* overlay = new Switch(play);
    overlay->setChecked(GameBoost::overlay());
    connect(overlay, &Switch::toggled, this, [](bool on) { GameBoost::set(QStringLiteral("overlay"), on); });
    addRow(play, tr("Afficheur de performance"),
           tr("Petite fenêtre dans un coin de l'écran : FPS quand l'émulateur le donne, processeur, carte graphique, mémoire. "
              "Ctrl+Maj+F l'affiche ou la cache en pleine partie."),
           overlay);
    auto* corner = combo(play, {{tr("En haut à gauche"), 0}, {tr("En haut à droite"), 1}, {tr("En bas à gauche"), 2}, {tr("En bas à droite"), 3}},
                         GameBoost::overlayCorner());
    connect(corner, qOverload<int>(&QComboBox::activated), this, [corner](int) { GameBoost::set(QStringLiteral("overlayCorner"), corner->currentData()); });
    addRow(play, tr("Position de l'afficheur"), QString(), corner);
    // FPS de tous les jeux : PresentMon (officiel, open source), installé et autorisé une fois.
    m_fpsButton = new QPushButton(play);
    m_fpsButton->setCursor(Qt::PointingHandCursor);
    m_fpsButton->setStyleSheet(Theme::primaryButtonStyle(Theme::Color::gold, true));
    connect(m_fpsButton, &QPushButton::clicked, this, [this] {
        m_fpsButton->setEnabled(false);
        if (FpsMonitor::presentMonPath().isEmpty()) {
            m_fpsButton->setText(tr("Téléchargement…"));
            FpsMonitor::instance().installPresentMon();
        } else {
            m_fpsButton->setText(tr("Réponds à Windows…"));
            FpsMonitor::instance().requestAccess(); // fenêtre d'autorisation, sans bloquer Hoshi
        }
    });
    connect(&FpsMonitor::instance(), &FpsMonitor::installFinished, this, [this](bool ok, const QString& msg) {
        emit message(msg, !ok);
        refresh();
    });
    connect(&FpsMonitor::instance(), &FpsMonitor::accessFinished, this, [this](int code) {
        if (code == 0)
            emit message(tr("C'est autorisé. Ferme ta session Windows et rouvre-la (ou redémarre le PC) une fois : "
                            "les FPS s'afficheront ensuite dans tous les jeux."),
                         false);
        else if (code == 1223)
            emit message(tr("Windows a demandé ton accord et la réponse a été Non : rien n'a changé. Clique sur « Autoriser » et réponds Oui."), true);
        else
            emit message(tr("Windows n'a pas pu ajouter ta session au groupe (code %1). Active « Demander à chaque partie » "
                            "juste en dessous : les FPS marchent aussi comme ça.")
                             .arg(code),
                         true);
        refresh();
    });
    m_fpsHelp = addRow(play, tr("FPS de tous les jeux"), QString(), m_fpsButton);
    {
        // Sans fermer la session (ou si Windows refuse le groupe) : PresentMon lancé en administrateur à chaque partie.
        m_fpsAdminRow = new QWidget(play);
        auto* row = new QHBoxLayout(m_fpsAdminRow);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(14);
        auto* texts = new QVBoxLayout;
        texts->setSpacing(2);
        auto* t = new QLabel(tr("Demander à chaque partie"), m_fpsAdminRow);
        t->setFont(Theme::font(14, QFont::DemiBold));
        t->setWordWrap(true);
        auto* h = new QLabel(tr("Sans attendre de rouvrir ta session : Windows demande ton accord au lancement de chaque jeu, "
                                "puis Hoshi mesure les FPS de la partie."),
                             m_fpsAdminRow);
        h->setProperty("role", "faint");
        h->setFont(Theme::font(12));
        h->setWordWrap(true);
        texts->addWidget(t);
        texts->addWidget(h);
        row->addLayout(texts, 1);
        auto* sw = new Switch(m_fpsAdminRow);
        sw->setChecked(GameBoost::fpsAdmin());
        connect(sw, &Switch::toggled, this, [](bool on) { GameBoost::set(QStringLiteral("fpsAdmin"), on); });
        row->addWidget(sw, 0, Qt::AlignVCenter);
        static_cast<QVBoxLayout*>(play->layout())->addWidget(m_fpsAdminRow);
        m_fpsAdminRow->hide();
    }
    auto* fps = new Switch(play);
    fps->setChecked(GameBoost::fpsCounter());
    connect(fps, &Switch::toggled, this, [](bool on) { GameBoost::set(QStringLiteral("fps"), on); });
    addRow(play, tr("Compteur intégré de l'émulateur"),
           win ? tr("Dolphin et VIctory affichent alors leur propre compteur dans le jeu.")
               : tr("Dolphin et VIctory affichent leur compteur ; les autres émulateurs passent par MangoHud s'il est installé."),
           fps);
    auto* prio = combo(play, {{tr("Normale"), 0}, {tr("Supérieure à la normale"), 1}, {tr("Haute"), 2}}, GameBoost::priority());
    connect(prio, qOverload<int>(&QComboBox::activated), this, [prio](int) { GameBoost::set(QStringLiteral("priority"), prio->currentData()); });
    prio->setEnabled(win);
    addRow(play, tr("Priorité de l'émulateur"), tr("Donne plus de temps processeur au jeu qu'aux autres programmes."), prio);
    auto* power = new Switch(play);
    power->setChecked(GameBoost::powerPlan());
    power->setEnabled(win);
    connect(power, &Switch::toggled, this, [](bool on) { GameBoost::set(QStringLiteral("powerPlan"), on); });
    addRow(play, tr("Hautes performances pendant le jeu"),
           tr("Passe Windows en mode d'alimentation « Hautes performances » le temps de la partie, puis remet ton mode habituel."), power);
    auto* sleep = new Switch(play);
    sleep->setChecked(GameBoost::noSleep());
    sleep->setEnabled(win);
    connect(sleep, &Switch::toggled, this, [](bool on) { GameBoost::set(QStringLiteral("noSleep"), on); });
    addRow(play, tr("Pas de mise en veille"), tr("L'écran reste allumé pendant une partie à la manette."), sleep);
    static_cast<QVBoxLayout*>(play->layout())->addStretch(1);
    grid->addWidget(play, 1);

    // --- Image ----------------------------------------------------------------------------
    QWidget* image = card(QStringLiteral("boostImage"), tr("Image"));
    auto* dlss = combo(image, {{tr("Réglage de VIctory"), QString()}, {tr("Qualité"), QStringLiteral("quality")}, {tr("Équilibré"), QStringLiteral("balanced")},
                               {tr("Performance"), QStringLiteral("performance")}, {tr("DLAA (natif)"), QStringLiteral("dlaa")}, {tr("Désactivé"), QStringLiteral("off")}},
                       GameBoost::dlssMode());
    connect(dlss, qOverload<int>(&QComboBox::activated), this, [dlss](int) { GameBoost::set(QStringLiteral("dlss"), dlss->currentData()); });
    m_dlssHelp = addRow(image, tr("DLSS (jeux qui l'intègrent : GTA VI avec VIctory)"), QString(), dlss);
    auto* fg = combo(image, {{tr("Réglage de VIctory"), QString()}, {tr("Désactivée"), QStringLiteral("0")}, {tr("×2"), QStringLiteral("2")},
                             {tr("×3"), QStringLiteral("3")}, {tr("×4"), QStringLiteral("4")}},
                     GameBoost::frameGen());
    connect(fg, qOverload<int>(&QComboBox::activated), this, [fg](int) { GameBoost::set(QStringLiteral("frameGen"), fg->currentData()); });
    addRow(image, tr("Génération d'images"), tr("Ajoute des images calculées entre les vraies : plus fluide, un peu plus de latence."), fg);
    auto* fgType = combo(image, {{tr("Automatique"), QStringLiteral("auto")}, {tr("DLSS (cartes RTX 40 et plus)"), QStringLiteral("dlss")},
                                 {tr("FSR 3 (toutes les cartes)"), QStringLiteral("fsr")}},
                         GameBoost::frameGenType());
    connect(fgType, qOverload<int>(&QComboBox::activated), this, [fgType](int) { GameBoost::set(QStringLiteral("frameGenType"), fgType->currentData()); });
    addRow(image, tr("Type de génération"), QString(), fgType);
    auto* fsr = new Switch(image);
    fsr->setChecked(GameBoost::fsr());
    connect(fsr, &Switch::toggled, this, [](bool on) { GameBoost::set(QStringLiteral("fsr"), on); });
    addRow(image, tr("AMD FSR (Ryujinx, Switch)"), tr("Agrandit l'image en gardant des contours nets. Marche avec toutes les cartes graphiques."), fsr);
    auto* sharp = new QSlider(Qt::Horizontal, image);
    sharp->setRange(0, 100);
    sharp->setValue(GameBoost::fsrSharpness());
    sharp->setFixedWidth(180);
    connect(sharp, &QSlider::valueChanged, this, [](int v) { GameBoost::set(QStringLiteral("fsrSharpness"), v); });
    addRow(image, tr("Netteté du FSR"), QString(), sharp);
    auto* res = combo(image, {{tr("Réglage de l'émulateur"), 0}, {tr("Native"), 1}, {tr("×2 (1080p)"), 2}, {tr("×3 (1440p)"), 3}, {tr("×4 (4K)"), 4}},
                      GameBoost::resolutionScale());
    connect(res, qOverload<int>(&QComboBox::activated), this, [res](int) { GameBoost::set(QStringLiteral("resScale"), res->currentData()); });
    addRow(image, tr("Résolution interne (Dolphin, Ryujinx)"), tr("Plus haut = plus net, mais demande une carte graphique plus puissante."), res);
    static_cast<QVBoxLayout*>(image->layout())->addStretch(1);
    grid->addWidget(image, 1);

    // --- Écran et Windows -----------------------------------------------------------------
    QWidget* screen = card(QStringLiteral("boostScreen"), tr("Écran et Windows"));
    m_hdr = new Switch(screen);
    connect(m_hdr, &Switch::clicked, this, [this](bool on) {
        if (!GameBoost::setHdr(on)) {
            emit message(tr("Windows a refusé de changer le HDR."), true);
            m_hdr->setChecked(GameBoost::hdrEnabled());
        }
    });
    m_hdrHelp = addRow(screen, tr("HDR de Windows"), QString(), m_hdr);
    auto* hdrPlay = new Switch(screen);
    hdrPlay->setChecked(GameBoost::hdrDuringPlay());
    hdrPlay->setEnabled(win);
    connect(hdrPlay, &Switch::toggled, this, [](bool on) { GameBoost::set(QStringLiteral("hdrDuringPlay"), on); });
    addRow(screen, tr("HDR seulement pendant le jeu"), tr("Allume le HDR au lancement d'un jeu et l'éteint à la fin."), hdrPlay);
    m_autoHdr = new Switch(screen);
    connect(m_autoHdr, &Switch::clicked, this, [](bool on) { GameBoost::setAutoHdr(on); });
    addRow(screen, tr("Auto HDR"), tr("Windows ajoute le HDR aux jeux DirectX 11 et 12 qui n'en ont pas."), m_autoHdr);
    auto* gpu = new Switch(screen);
    gpu->setChecked(GameBoost::highPerfGpu());
    gpu->setEnabled(win);
    connect(gpu, &Switch::toggled, this, [](bool on) { GameBoost::set(QStringLiteral("highPerfGpu"), on); });
    addRow(screen, tr("Carte graphique la plus puissante"),
           tr("Les émulateurs utilisent la carte dédiée plutôt que le graphique intégré (portables à deux cartes)."), gpu);
    m_windowed = new Switch(screen);
    connect(m_windowed, &Switch::clicked, this, [](bool on) { GameBoost::setWindowedOptimizations(on); });
    addRow(screen, tr("Optimisations des jeux en fenêtre"), tr("Moins de latence pour les jeux en fenêtre ou en plein écran sans bordure."), m_windowed);
    m_gameMode = new Switch(screen);
    connect(m_gameMode, &Switch::clicked, this, [](bool on) { GameBoost::setGameMode(on); });
    addRow(screen, tr("Mode Jeu de Windows"), tr("Windows donne la priorité au jeu et repousse ses mises à jour pendant la partie."), m_gameMode);
    for (Switch* s : {m_hdr, m_autoHdr, m_windowed, m_gameMode})
        s->setEnabled(win);
    static_cast<QVBoxLayout*>(screen->layout())->addStretch(1);
    grid->addWidget(screen, 1);

    connect(&HardwareInfo::instance(), &HardwareInfo::detected, this, &BoostPanel::refresh);
    refresh();
}

// « Pour tous les jeux » : agrandissement et génération d'images sur l'image finale, quel que soit le jeu.
QWidget* BoostPanel::buildAllGames() {
    auto* c = new QWidget(this);
    c->setObjectName(QStringLiteral("boostAll"));
    c->setAttribute(Qt::WA_StyledBackground, true);
    c->setStyleSheet(QStringLiteral("#boostAll { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 rgba(155,107,255,0.20),"
                                    " stop:1 rgba(79,216,255,0.10)); border: 1px solid rgba(255,255,255,0.12); border-radius: 18px; }"));
    auto* v = new QVBoxLayout(c);
    v->setContentsMargins(20, 16, 20, 18);
    v->setSpacing(6);
    auto* t = new QLabel(tr("Pour tous les jeux"), c);
    t->setFont(Theme::font(18, QFont::Bold, true));
    v->addWidget(t);
    auto* intro = new QLabel(tr("Le vrai DLSS n'existe que dans les jeux qui l'intègrent (comme GTA VI avec VIctory). Pour tous les autres, ces outils "
                                "travaillent sur l'image finale : ils marchent avec n'importe quel émulateur ou jeu PC."), c);
    intro->setWordWrap(true);
    intro->setProperty("role", "muted");
    v->addWidget(intro);
    v->addSpacing(6);
    auto* cols = new QHBoxLayout;
    cols->setSpacing(22);
    v->addLayout(cols);
    const bool win = GameBoost::isWindows();

    auto column = [&](const QString& title, const QString& help, Switch* sw, QLabel** status, QHBoxLayout** buttons) {
        auto* col = new QVBoxLayout;
        col->setSpacing(6);
        auto* head = new QHBoxLayout;
        auto* ht = new QLabel(title, c);
        ht->setFont(Theme::font(15, QFont::Bold));
        ht->setWordWrap(true);
        head->addWidget(ht, 1);
        if (sw)
            head->addWidget(sw, 0, Qt::AlignVCenter);
        col->addLayout(head);
        auto* h = new QLabel(help, c);
        h->setWordWrap(true);
        h->setProperty("role", "faint");
        h->setFont(Theme::font(12));
        col->addWidget(h);
        *status = new QLabel(c);
        (*status)->setWordWrap(true);
        (*status)->setFont(Theme::font(12, QFont::DemiBold));
        col->addWidget(*status);
        *buttons = new QHBoxLayout;
        (*buttons)->setSpacing(8);
        col->addLayout(*buttons);
        col->addStretch(1);
        cols->addLayout(col, 1);
        return h;
    };
    auto mkButton = [c](const QString& text) {
        auto* b = new QPushButton(text, c);
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet(Theme::ghostButtonStyle(15));
        return b;
    };
    auto chooseExe = [this](const QString& key, const QString& title) {
        const QString f = QFileDialog::getOpenFileName(this, title, QDir::homePath(), tr("Programmes (*.exe)"));
        if (!f.isEmpty()) {
            GameBoost::set(key, f);
            refresh();
        }
    };

    // Magpie : agrandissement.
    m_magpie = new Switch(c);
    m_magpie->setChecked(GameBoost::magpieWithGames());
    m_magpie->setEnabled(win);
    connect(m_magpie, &Switch::toggled, this, [](bool on) { GameBoost::set(QStringLiteral("magpie"), on); });
    QHBoxLayout* mb = nullptr;
    column(tr("Agrandissement FSR et NIS (Magpie)"),
           tr("Magpie, gratuit et open source, agrandit la fenêtre du jeu en plein écran avec AMD FSR, NVIDIA NIS ou d'autres filtres. "
              "Hoshi le lance avec chaque partie ; son raccourci active l'agrandissement en jeu."),
           m_magpie, &m_magpieStatus, &mb);
    auto* mGet = mkButton(tr("Télécharger Magpie"));
    connect(mGet, &QPushButton::clicked, this, [] { QDesktopServices::openUrl(QUrl(QStringLiteral("https://github.com/Blinue/Magpie/releases/latest"))); });
    auto* mPick = mkButton(tr("Choisir…"));
    connect(mPick, &QPushButton::clicked, this, [chooseExe] { chooseExe(QStringLiteral("magpiePath"), tr("Où est Magpie.exe ?")); });
    mb->addWidget(mGet);
    mb->addWidget(mPick);
    mb->addStretch(1);
    m_magpieGet = mGet;

    // Lossless Scaling : génération d'images.
    m_lossless = new Switch(c);
    m_lossless->setChecked(GameBoost::losslessWithGames());
    m_lossless->setEnabled(win);
    connect(m_lossless, &Switch::toggled, this, [](bool on) { GameBoost::set(QStringLiteral("lossless"), on); });
    QHBoxLayout* lb = nullptr;
    column(tr("Génération d'images (Lossless Scaling)"),
           tr("Lossless Scaling multiplie les images de n'importe quel jeu et sait aussi l'agrandir, avec toutes les cartes graphiques "
              "(application payante sur Steam). Hoshi la lance avec chaque partie, la règle pour ta carte et ton écran, puis l'active "
              "tout seul quand le jeu s'affiche."),
           m_lossless, &m_losslessStatus, &lb);
    {
        // Réglages automatiques et activation en jeu.
        auto* opts = new QGridLayout;
        opts->setHorizontalSpacing(10);
        opts->setVerticalSpacing(6);
        auto small = [c](const QString& t) {
            auto* l = new QLabel(t, c);
            l->setFont(Theme::font(12, QFont::DemiBold));
            l->setWordWrap(true);
            return l;
        };
        auto* autoCfg = new Switch(c);
        autoCfg->setChecked(GameBoost::losslessAutoConfig());
        autoCfg->setEnabled(win);
        connect(autoCfg, &Switch::toggled, this, [](bool on) { GameBoost::set(QStringLiteral("lsAuto"), on); });
        opts->addWidget(small(tr("Réglages automatiques")), 0, 0);
        opts->addWidget(autoCfg, 0, 1, Qt::AlignRight);
        auto* activate = new Switch(c);
        activate->setChecked(GameBoost::losslessAutoActivate());
        activate->setEnabled(win);
        connect(activate, &Switch::toggled, this, [](bool on) { GameBoost::set(QStringLiteral("lsActivate"), on); });
        opts->addWidget(small(tr("Activer tout seul en jeu")), 1, 0);
        opts->addWidget(activate, 1, 1, Qt::AlignRight);
        auto* mult = new QComboBox(c);
        mult->addItem(tr("Selon ta carte"), 0);
        mult->addItem(tr("×2"), 2);
        mult->addItem(tr("×3"), 3);
        mult->addItem(tr("×4"), 4);
        mult->setCurrentIndex(qMax(0, mult->findData(GameBoost::losslessMultiplier())));
        mult->setFixedHeight(30);
        mult->setStyleSheet(QStringLiteral("QComboBox { border-radius: 15px; padding-left: 12px; }"));
        connect(mult, qOverload<int>(&QComboBox::activated), this, [mult](int) { GameBoost::set(QStringLiteral("lsMultiplier"), mult->currentData()); });
        opts->addWidget(small(tr("Multiplicateur d'images")), 2, 0);
        opts->addWidget(mult, 2, 1, Qt::AlignRight);
        static_cast<QVBoxLayout*>(lb->parent())->insertLayout(static_cast<QVBoxLayout*>(lb->parent())->indexOf(lb), opts);
    }
    auto* lGet = mkButton(tr("Voir sur Steam"));
    connect(lGet, &QPushButton::clicked, this, [] { QDesktopServices::openUrl(QUrl(QStringLiteral("https://store.steampowered.com/app/993090/"))); });
    auto* lPick = mkButton(tr("Choisir…"));
    connect(lPick, &QPushButton::clicked, this, [chooseExe] { chooseExe(QStringLiteral("losslessPath"), tr("Où est LosslessScaling.exe ?")); });
    lb->addWidget(lGet);
    lb->addWidget(lPick);
    lb->addStretch(1);
    m_losslessGet = lGet;

    // Pilote de la carte graphique : génération d'images et agrandissement intégrés.
    QHBoxLayout* db = nullptr;
    m_driverHelp = column(tr("Dans le pilote de ta carte"), QString(), nullptr, &m_driverStatus, &db);
    m_driverButton = mkButton(tr("Ouvrir"));
    connect(m_driverButton, &QPushButton::clicked, this, [] {
        const auto vendor = GameBoost::vendorOf(HardwareInfo::instance().spec().gpuName);
        const QString app = GameBoost::driverAppPath(vendor);
        if (!app.isEmpty())
            QProcess::startDetached(app, {});
        else
            QDesktopServices::openUrl(QUrl(vendor == GameBoost::GpuVendor::Amd ? QStringLiteral("https://www.amd.com/fr/products/software/adrenalin.html")
                                                                              : QStringLiteral("https://www.nvidia.com/fr-fr/software/nvidia-app/")));
    });
    db->addWidget(m_driverButton);
    db->addStretch(1);
    return c;
}

QWidget* BoostPanel::card(const QString& name, const QString& title) {
    auto* c = new QWidget(this);
    c->setObjectName(name);
    c->setAttribute(Qt::WA_StyledBackground, true);
    c->setStyleSheet(Theme::glassCardStyle(name, 18));
    auto* v = new QVBoxLayout(c);
    v->setContentsMargins(20, 16, 20, 18);
    v->setSpacing(12);
    auto* t = new QLabel(title, c);
    t->setFont(Theme::font(18, QFont::Bold, true));
    v->addWidget(t);
    return c;
}

QLabel* BoostPanel::addRow(QWidget* card, const QString& title, const QString& help, QWidget* control) {
    auto* row = new QHBoxLayout;
    row->setSpacing(14);
    auto* texts = new QVBoxLayout;
    texts->setSpacing(2);
    auto* t = new QLabel(title, card);
    t->setFont(Theme::font(14, QFont::DemiBold));
    t->setWordWrap(true);
    texts->addWidget(t);
    auto* h = new QLabel(help, card);
    h->setObjectName(QStringLiteral("rowHelp"));
    h->setProperty("role", "faint");
    h->setFont(Theme::font(12));
    h->setWordWrap(true);
    h->setVisible(!help.isEmpty());
    texts->addWidget(h);
    row->addLayout(texts, 1);
    row->addWidget(control, 0, Qt::AlignVCenter);
    static_cast<QVBoxLayout*>(card->layout())->addLayout(row);
    return h;
}

void BoostPanel::refresh() {
    // FPS de tous les jeux : PresentMon installé ? autorisé ? (vérification instantanée, sans lancer de programme)
    if (m_fpsButton) {
        const bool win = GameBoost::isWindows();
        const bool installed = !FpsMonitor::presentMonPath().isEmpty();
        const FpsMonitor::Access access = win ? FpsMonitor::access() : FpsMonitor::Access::Missing;
        const bool allowed = win && installed && access == FpsMonitor::Access::Granted;
        const bool waitLogoff = win && installed && access == FpsMonitor::Access::NeedsLogoff;
        const bool busy = FpsMonitor::instance().installing() || FpsMonitor::instance().requesting();
        m_fpsButton->setVisible(win && !allowed && !waitLogoff);
        m_fpsButton->setEnabled(!busy);
        if (!busy)
            m_fpsButton->setText(!installed ? tr("Installer PresentMon") : tr("Autoriser"));
        m_fpsAdminRow->setVisible(win && installed && !allowed);
        QString help;
        if (!win)
            help = tr("Sous Linux, active « Compteur intégré » : Hoshi passe par MangoHud s'il est installé.");
        else if (!installed)
            help = tr("Hoshi télécharge PresentMon, l'outil officiel et open source d'Intel qui compte les images de n'importe quel jeu, "
                      "sans rien injecter. FPS en direct, min, max, moyenne et 1 % bas, enregistrés pour chaque jeu.");
        else if (waitLogoff)
            help = tr("C'est autorisé. Il reste à fermer ta session Windows et à la rouvrir (ou redémarrer le PC) une fois pour que ça marche.");
        else if (!allowed)
            help = tr("Windows demande ton accord une seule fois : Hoshi ajoute ta session au groupe "
                      "« Utilisateurs du journal de performances », puis il faut rouvrir ta session.");
        else
            help = tr("Prêt : les FPS de chaque partie sont mesurés, affichés dans l'afficheur et enregistrés pour le jeu.");
        m_fpsHelp->setText(help);
        m_fpsHelp->setVisible(true);
        m_fpsHelp->setStyleSheet(allowed || waitLogoff ? QStringLiteral("color: %1;").arg((allowed ? Theme::Color::teal : Theme::Color::gold).name())
                                                       : QString());
    }
    // Outils pour tous les jeux : trouvés ou non sur ce PC.
    if (m_magpieStatus) {
        const QString mp = GameBoost::magpiePath(), lp = GameBoost::losslessPath();
        auto setStatus = [](QLabel* l, const QString& path) {
            l->setText(path.isEmpty() ? tr("Pas trouvé sur ce PC.") : tr("Trouvé : %1").arg(QDir::toNativeSeparators(path)));
            l->setStyleSheet(QStringLiteral("color: %1;").arg((path.isEmpty() ? Theme::Color::faint : Theme::Color::teal).name()));
        };
        setStatus(m_magpieStatus, mp);
        setStatus(m_losslessStatus, lp);
        m_magpieGet->setVisible(mp.isEmpty());
        m_losslessGet->setVisible(lp.isEmpty());
        if (!GameBoost::isWindows()) {
            m_magpieStatus->setText(tr("Magpie et Lossless Scaling existent seulement sous Windows."));
            m_losslessStatus->clear();
        }
        // Pilote : ce que propose la carte détectée.
        const HardwareSpec& s = HardwareInfo::instance().spec();
        const auto vendor = GameBoost::vendorOf(s.gpuName);
        const QString n = s.gpuName.toLower();
        const bool rtx4050 = QRegularExpression(QStringLiteral("rtx\\s*(40|50)\\d\\d")).match(n).hasMatch();
        const bool rdna2 = QRegularExpression(QStringLiteral("rx\\s*(6|7|9)\\d\\d\\d")).match(n).hasMatch();
        QString help, status;
        switch (vendor) {
        case GameBoost::GpuVendor::Nvidia:
            help = tr("NVIDIA Smooth Motion ajoute la génération d'images aux jeux DirectX 11 et 12 (cartes RTX 40 et 50). NVIDIA Image Scaling "
                      "agrandit n'importe quel jeu, sur toutes les GeForce. Les deux se règlent dans l'application NVIDIA, onglet Graphismes.");
            status = rtx4050 ? tr("Ta carte prend en charge Smooth Motion.") : tr("Smooth Motion demande une RTX 40 ou 50 ; Image Scaling marche sur ta carte.");
            m_driverButton->setText(tr("Ouvrir l'application NVIDIA"));
            break;
        case GameBoost::GpuVendor::Amd:
            help = tr("AMD Fluid Motion Frames ajoute la génération d'images aux jeux DirectX 11 et 12 ; Radeon Super Resolution agrandit n'importe quel "
                      "jeu avec FSR. Les deux s'activent dans le logiciel AMD Adrenalin, onglet Jeux > Graphismes.");
            status = rdna2 ? tr("Ta carte prend en charge Fluid Motion Frames.") : tr("Fluid Motion Frames demande une Radeon RX 6000 ou plus récente.");
            m_driverButton->setText(tr("Ouvrir AMD Adrenalin"));
            break;
        case GameBoost::GpuVendor::Intel:
            help = tr("Les pilotes Intel Arc n'ont pas de génération d'images pour tous les jeux : utilise Lossless Scaling, et Magpie pour l'agrandissement.");
            status = QString();
            m_driverButton->hide();
            break;
        case GameBoost::GpuVendor::Unknown:
            help = tr("Hoshi n'a pas encore identifié ta carte graphique.");
            m_driverButton->hide();
            break;
        }
        m_driverHelp->setText(help);
        m_driverHelp->setVisible(!help.isEmpty());
        m_driverStatus->setText(status);
        m_driverStatus->setStyleSheet(QStringLiteral("color: %1;").arg(Theme::Color::teal.name()));
        if (vendor == GameBoost::GpuVendor::Nvidia || vendor == GameBoost::GpuVendor::Amd)
            m_driverButton->setVisible(GameBoost::isWindows());
    }
    // Carte NVIDIA RTX : le DLSS est possible ; sinon on oriente vers FSR 3.
    if (m_dlssHelp) {
        const HardwareSpec& s = HardwareInfo::instance().spec();
        const bool rtx = s.gpuName.contains(QLatin1String("RTX"), Qt::CaseInsensitive);
        m_dlssHelp->setText(!HardwareInfo::instance().ready() ? tr("Le DLSS demande une carte NVIDIA RTX.")
                            : rtx ? tr("Carte RTX détectée : le DLSS est disponible.")
                                  : tr("Pas de carte NVIDIA RTX détectée : choisis FSR 3 pour la génération d'images."));
        m_dlssHelp->setVisible(true);
    }
    if (!GameBoost::isWindows()) {
        if (m_hdrHelp) {
            m_hdrHelp->setText(tr("Réglages de Windows : disponibles dans la version Windows de Hoshi."));
            m_hdrHelp->setVisible(true);
        }
        return;
    }
    const bool hdrOk = GameBoost::hdrSupported();
    m_hdr->setEnabled(hdrOk);
    m_hdr->setChecked(hdrOk && GameBoost::hdrEnabled());
    if (m_hdrHelp) {
        m_hdrHelp->setText(hdrOk ? tr("Allume ou éteint le HDR de tes écrans compatibles, comme Win+Alt+B.") : tr("Aucun écran HDR détecté."));
        m_hdrHelp->setVisible(true);
    }
    m_autoHdr->setChecked(GameBoost::autoHdr());
    m_windowed->setChecked(GameBoost::windowedOptimizations());
    m_gameMode->setChecked(GameBoost::gameMode());
}
