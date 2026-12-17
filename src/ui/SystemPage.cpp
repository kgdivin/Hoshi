#include "SystemPage.h"

#include "../core/HardwareInfo.h"
#include "../core/Library.h"
#include "../core/Registry.h"
#include "../core/Settings.h"
#include "../core/PcChecker.h"
#include "../core/Tools.h"
#include "BoostPanel.h"
#include "Theme.h"

#include <QConicalGradient>
#include <QDesktopServices>
#include <QHelpEvent>
#include <QDir>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QUrl>
#include <QVBoxLayout>

#include <tuple>

namespace {
QString gb(double v) { return QStringLiteral("%1 Go").arg(qRound(v)); }

QColor verdictColor(HardwareInfo::Verdict v) {
    switch (v) {
    case HardwareInfo::Great: return Theme::Color::teal;
    case HardwareInfo::Playable: return Theme::Color::gold;
    case HardwareInfo::Insufficient: return Theme::Color::danger;
    case HardwareInfo::Unknown: break;
    }
    return Theme::Color::faint;
}

QString reqText(const Requirement& r) {
    QStringList parts;
    if (r.cores)
        parts << QObject::tr("%1 cœurs").arg(r.cores);
    if (r.ramGb > 0)
        parts << QObject::tr("%1 de RAM").arg(gb(r.ramGb));
    if (!r.gpuExample.isEmpty())
        parts << r.gpuExample;
    else if (r.gpuTier <= 1)
        parts << QObject::tr("toute carte graphique");
    if (r.vramGb > 0)
        parts << QObject::tr("%1 de mémoire vidéo").arg(gb(r.vramGb));
    if (r.dx12Mesh)
        parts << QObject::tr("DirectX 12 SM 6.6 + mesh shaders");
    else if (r.vulkan)
        parts << QObject::tr("Vulkan");
    if (r.windowsOnly)
        parts << QObject::tr("Windows");
    return parts.join(QStringLiteral(", "));
}
} // namespace

// ===========================================================================
// GaugeCard : un composant, avec un anneau qui se remplit selon sa puissance.
// ===========================================================================
class GaugeCard : public QWidget {
public:
    GaugeCard(const QString& title, QWidget* parent) : QWidget(parent), m_title(title) {
        setMinimumHeight(150);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }
    void set(const QString& value, const QString& detail, qreal ratio, const QString& ringText) {
        m_value = value;
        m_detail = detail;
        m_ratio = qBound(0.0, ratio, 1.0);
        m_ring = ringText;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
        p.setPen(QPen(QColor(255, 255, 255, 22), 1));
        p.setBrush(QColor(20, 16, 44, 185));
        p.drawRoundedRect(r, 18, 18);
        // Anneau : fond discret, puis arc d'aurore proportionnel.
        const qreal d = 74;
        const QRectF ring(r.right() - d - 20, r.top() + 22, d, d);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(255, 255, 255, 26), 7, Qt::SolidLine, Qt::RoundCap));
        p.drawEllipse(ring);
        if (m_ratio > 0) {
            QConicalGradient cg(ring.center(), 90);
            cg.setColorAt(0, Theme::Color::aurora1);
            cg.setColorAt(0.5, Theme::Color::aurora2);
            cg.setColorAt(1, Theme::Color::aurora1);
            p.setPen(QPen(QBrush(cg), 7, Qt::SolidLine, Qt::RoundCap));
            p.drawArc(ring, 90 * 16, -int(m_ratio * 360 * 16));
        }
        p.setPen(Theme::Color::text);
        p.setFont(Theme::font(17, QFont::Bold, true));
        p.drawText(ring, Qt::AlignCenter, m_ring);
        // Textes à gauche de l'anneau.
        const qreal left = r.left() + 20, w = ring.left() - left - 12;
        p.setPen(Theme::Color::muted);
        p.setFont(Theme::font(13, QFont::DemiBold));
        p.drawText(QRectF(left, r.top() + 18, w, 20), Qt::AlignLeft | Qt::AlignVCenter, m_title);
        p.setPen(Theme::Color::text);
        p.setFont(Theme::font(16, QFont::Bold));
        const QRectF vr(left, r.top() + 42, w, 44);
        p.drawText(vr, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, m_value);
        p.setPen(Theme::Color::faint);
        p.setFont(Theme::font(13, QFont::Medium));
        p.drawText(QRectF(left, r.bottom() - 52, r.width() - 40, 40), Qt::AlignLeft | Qt::AlignBottom | Qt::TextWordWrap, m_detail);
    }

private:
    QString m_title, m_value, m_detail, m_ring;
    qreal m_ratio = 0;
};

// ===========================================================================
// RequirementsTable : une ligne par console, avec le verdict pour ce PC.
// ===========================================================================
class RequirementsTable : public QWidget {
public:
    RequirementsTable(Library* lib, QWidget* parent) : QWidget(parent), m_lib(lib) {}
    void refresh() {
        m_rows.clear();
        for (const SystemInfo& s : Registry::instance().systems())
            if (HardwareInfo::instance().requirements(s.id).valid)
                m_rows << s.id;
        setFixedHeight(int(kHead + m_rows.size() * kRow + 12));
        update();
    }

protected:
    static constexpr int kRow = 62;
    static constexpr int kHead = 40;
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
        p.setPen(QPen(QColor(255, 255, 255, 22), 1));
        p.setBrush(QColor(20, 16, 44, 185));
        p.drawRoundedRect(r, 18, 18);
        const qreal colName = r.left() + 22, colMin = r.left() + r.width() * 0.22, colRec = r.left() + r.width() * 0.50,
                    colVerdict = r.right() - 150;
        p.setFont(Theme::font(12, QFont::DemiBold));
        p.setPen(Theme::Color::faint);
        p.drawText(QRectF(colName, r.top(), 200, kHead), Qt::AlignLeft | Qt::AlignVCenter, tr("Console"));
        p.drawText(QRectF(colMin, r.top(), 300, kHead), Qt::AlignLeft | Qt::AlignVCenter, tr("Minimum"));
        p.drawText(QRectF(colRec, r.top(), 300, kHead), Qt::AlignLeft | Qt::AlignVCenter, tr("Recommandé"));
        p.drawText(QRectF(colVerdict, r.top(), 130, kHead), Qt::AlignLeft | Qt::AlignVCenter, tr("Ton PC"));
        const bool addons = !Settings::instance().hideAddons();
        for (int i = 0; i < m_rows.size(); ++i) {
            const SystemInfo* s = Registry::instance().system(m_rows[i]);
            if (!s)
                continue;
            const qreal y = r.top() + kHead + i * kRow;
            p.setPen(QPen(QColor(255, 255, 255, 14), 1));
            p.drawLine(QPointF(r.left() + 16, y), QPointF(r.right() - 16, y));
            const SystemRequirements req = HardwareInfo::instance().requirements(s->id);
            const HardwareInfo::Check c = HardwareInfo::instance().check(s->id);
            // Console : point à sa couleur, nom, nombre de jeux.
            QColor halo = s->color;
            halo.setAlpha(70);
            p.setPen(Qt::NoPen);
            p.setBrush(halo);
            p.drawEllipse(QPointF(colName + 5, y + 22), 7, 7);
            p.setBrush(s->color);
            p.drawEllipse(QPointF(colName + 5, y + 22), 3.5, 3.5);
            p.setPen(Theme::Color::text);
            p.setFont(Theme::font(14, QFont::DemiBold));
            p.drawText(QRectF(colName + 20, y + 10, colMin - colName - 24, 24), Qt::AlignLeft | Qt::AlignVCenter,
                       QFontMetrics(p.font()).elidedText(s->name, Qt::ElideRight, int(colMin - colName - 24)));
            const int games = m_lib->countForSystem(s->id, addons);
            p.setPen(Theme::Color::faint);
            p.setFont(Theme::font(12, QFont::Medium));
            p.drawText(QRectF(colName + 20, y + 32, colMin - colName - 24, 18), Qt::AlignLeft | Qt::AlignVCenter,
                       games == 1 ? tr("%1 jeu").arg(games) : tr("%1 jeux").arg(games));
            p.setFont(Theme::font(13, QFont::Medium));
            p.setPen(Theme::Color::muted);
            p.drawText(QRectF(colMin, y + 8, colRec - colMin - 16, kRow - 16), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap, reqText(req.min));
            p.drawText(QRectF(colRec, y + 8, colVerdict - colRec - 16, kRow - 16), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap, reqText(req.rec));
            // Verdict : pastille colorée.
            const QColor vc = verdictColor(c.verdict);
            const QString vt = HardwareInfo::verdictText(c.verdict);
            const QFont vf = Theme::font(13, QFont::Bold);
            const qreal vw = QFontMetricsF(vf).horizontalAdvance(vt) + 34;
            const QRectF pill(colVerdict, y + kRow / 2.0 - 14, vw, 28);
            QColor bg = vc;
            bg.setAlpha(40);
            p.setPen(Qt::NoPen);
            p.setBrush(bg);
            p.drawRoundedRect(pill, 14, 14);
            p.setBrush(vc);
            p.drawEllipse(QPointF(pill.left() + 13, pill.center().y()), 4, 4);
            p.setPen(vc.lighter(110));
            p.setFont(vf);
            p.drawText(pill.adjusted(24, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, vt);
        }
    }
    bool event(QEvent* e) override {
        // Infobulle : ce qui manque pour atteindre le recommandé (ou le minimum).
        if (e->type() == QEvent::ToolTip) {
            auto* he = static_cast<QHelpEvent*>(e);
            const int i = int((he->pos().y() - kHead) / kRow);
            if (he->pos().y() > kHead && i >= 0 && i < m_rows.size()) {
                const HardwareInfo::Check c = HardwareInfo::instance().check(m_rows[i]);
                const SystemRequirements req = HardwareInfo::instance().requirements(m_rows[i]);
                QString tip;
                if (c.verdict == HardwareInfo::Insufficient)
                    tip = tr("Sous le minimum : %1").arg(c.missing.join(QStringLiteral(", ")));
                else if (c.verdict == HardwareInfo::Playable)
                    tip = tr("Jouable. Pour le confort recommandé : %1").arg(c.missing.join(QStringLiteral(", ")));
                else if (c.verdict == HardwareInfo::Great)
                    tip = tr("Ton PC dépasse le recommandé.");
                if (!req.note.isEmpty())
                    tip += QStringLiteral("\n") + req.note;
                setToolTip(tip);
            } else {
                setToolTip(QString());
            }
        }
        return QWidget::event(e);
    }

private:
    Library* m_lib;
    QStringList m_rows;
};

// ===========================================================================
// PcCheckCard : le vérificateur de Hoshi pour les jeux PC.
// ===========================================================================
class PcResultTable : public QWidget {
public:
    explicit PcResultTable(QWidget* parent) : QWidget(parent) { hide(); }
    void set(const PcChecker::Result& r) {
        m_r = r;
        setFixedHeight(r.lines.isEmpty() ? 0 : int(36 + r.lines.size() * kRow));
        setVisible(!r.lines.isEmpty());
        update();
    }

protected:
    static constexpr int kRow = 58;
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal w = width();
        const qreal c0 = 0, c1 = w * 0.17, c2 = w * 0.42, c3 = w * 0.67;
        p.setFont(Theme::font(12, QFont::DemiBold));
        p.setPen(Theme::Color::faint);
        p.drawText(QRectF(c1, 0, c2 - c1, 30), Qt::AlignLeft | Qt::AlignVCenter, tr("Minimum"));
        p.drawText(QRectF(c2, 0, c3 - c2, 30), Qt::AlignLeft | Qt::AlignVCenter, tr("Recommandé"));
        p.drawText(QRectF(c3, 0, w - c3, 30), Qt::AlignLeft | Qt::AlignVCenter, tr("Ton PC"));
        auto mark = [&](qreal x, qreal y, int ok) {
            const QColor col = ok == 1 ? Theme::Color::teal : ok == 0 ? Theme::Color::danger : Theme::Color::faint;
            QColor bg = col;
            bg.setAlpha(46);
            p.setPen(Qt::NoPen);
            p.setBrush(bg);
            p.drawEllipse(QPointF(x + 9, y), 9, 9);
            p.setPen(QPen(col, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);
            if (ok == 1) {
                p.drawPolyline(QPolygonF{QPointF(x + 5, y), QPointF(x + 8, y + 3.5), QPointF(x + 13.5, y - 3.5)});
            } else if (ok == 0) {
                p.drawLine(QPointF(x + 5.5, y - 3.5), QPointF(x + 12.5, y + 3.5));
                p.drawLine(QPointF(x + 12.5, y - 3.5), QPointF(x + 5.5, y + 3.5));
            } else {
                p.drawText(QRectF(x, y - 9, 18, 18), Qt::AlignCenter, QStringLiteral("?"));
            }
        };
        for (int i = 0; i < m_r.lines.size(); ++i) {
            const PcChecker::Line& l = m_r.lines[i];
            const qreal y = 34 + i * kRow;
            p.setPen(QPen(QColor(255, 255, 255, 16), 1));
            p.drawLine(QPointF(0, y), QPointF(w, y));
            p.setPen(Theme::Color::text);
            p.setFont(Theme::font(14, QFont::DemiBold));
            p.drawText(QRectF(c0, y, c1 - c0 - 8, kRow), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap, l.component);
            p.setFont(Theme::font(12));
            for (const auto& [x, x2, text, ok] : {std::tuple{c1, c2, l.minText, l.minOk}, std::tuple{c2, c3, l.recText, l.recOk}}) {
                mark(x, y + kRow / 2.0, text.isEmpty() ? -1 : ok);
                p.setPen(Theme::Color::muted);
                p.setFont(Theme::font(12));
                const QString t = text.isEmpty() ? tr("Non précisé") : text;
                p.drawText(QRectF(x + 24, y + 4, x2 - x - 32, kRow - 8), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap,
                           QFontMetrics(p.font()).elidedText(t, Qt::ElideRight, int((x2 - x - 32) * 3)));
            }
            p.setPen(Theme::Color::text);
            p.setFont(Theme::font(12, QFont::DemiBold));
            p.drawText(QRectF(c3, y + 4, w - c3, kRow - 8), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap, l.mine);
        }
    }

private:
    PcChecker::Result m_r;
};

class PcCheckCard : public QWidget {
public:
    explicit PcCheckCard(QWidget* parent) : QWidget(parent) {
        setObjectName(QStringLiteral("pcCheck"));
        setAttribute(Qt::WA_StyledBackground, true);
        setStyleSheet(Theme::glassCardStyle(QStringLiteral("pcCheck"), 18));
        auto* v = new QVBoxLayout(this);
        v->setContentsMargins(22, 18, 22, 18);
        v->setSpacing(10);
        auto* h = new QLabel(tr("Ton PC peut-il le faire tourner ?"), this);
        h->setFont(Theme::font(17, QFont::Bold));
        v->addWidget(h);
        auto* intro = new QLabel(tr("Le vérificateur de Hoshi lit les exigences minimales et recommandées du jeu sur sa page Steam, puis "
                                    "les compare à ton processeur, ta mémoire, ta carte graphique et ton espace disque."), this);
        intro->setWordWrap(true);
        intro->setProperty("role", "muted");
        v->addWidget(intro);
        auto* row = new QHBoxLayout;
        m_query = new QLineEdit(this);
        m_query->setPlaceholderText(tr("Nom d'un jeu PC, par exemple Cyberpunk 2077"));
        m_query->setFixedHeight(38);
        m_query->setStyleSheet(QStringLiteral("QLineEdit { border-radius: 19px; padding-left: 14px; }"));
        row->addWidget(m_query, 1);
        m_go = new QPushButton(tr("Vérifier"), this);
        m_go->setCursor(Qt::PointingHandCursor);
        m_go->setStyleSheet(Theme::primaryButtonStyle(Theme::Color::gold, true));
        row->addWidget(m_go);
        v->addLayout(row);
        m_matches = new QListWidget(this);
        m_matches->setMaximumHeight(170);
        m_matches->hide();
        v->addWidget(m_matches);
        m_status = new QLabel(this);
        m_status->setWordWrap(true);
        m_status->hide();
        v->addWidget(m_status);
        auto* head = new QHBoxLayout;
        m_name = new QLabel(this);
        m_name->setFont(Theme::font(20, QFont::Bold, true));
        m_name->setWordWrap(true);
        head->addWidget(m_name, 1);
        m_verdict = new QLabel(this);
        m_verdict->hide();
        head->addWidget(m_verdict, 0, Qt::AlignVCenter);
        v->addLayout(head);
        m_table = new PcResultTable(this);
        v->addWidget(m_table);

        connect(m_go, &QPushButton::clicked, this, [this] { runSearch(); });
        connect(m_query, &QLineEdit::returnPressed, this, [this] { runSearch(); });
        connect(m_matches, &QListWidget::itemClicked, this, [this](QListWidgetItem* it) {
            m_matches->hide();
            setStatus(tr("Lecture des exigences de %1…").arg(it->text()), false);
            PcChecker::instance().check(it->data(Qt::UserRole).toInt());
        });
        connect(&PcChecker::instance(), &PcChecker::searchFinished, this, [this](const QVector<PcChecker::Match>& ms, const QString& err) {
            m_go->setEnabled(true);
            m_matches->clear();
            if (!err.isEmpty()) {
                setStatus(err, true);
                return;
            }
            if (ms.size() == 1) { // un seul résultat : on vérifie tout de suite
                setStatus(tr("Lecture des exigences de %1…").arg(ms.first().name), false);
                PcChecker::instance().check(ms.first().appId);
                return;
            }
            for (const auto& m : ms) {
                auto* it = new QListWidgetItem(m.name, m_matches);
                it->setData(Qt::UserRole, m.appId);
            }
            setStatus(tr("Choisis le bon jeu :"), false);
            m_matches->show();
        });
        connect(&PcChecker::instance(), &PcChecker::checkFinished, this, [this](const PcChecker::Result& r) {
            if (!r.error.isEmpty()) {
                setStatus(r.error, true);
                return;
            }
            m_status->hide();
            m_name->setText(r.name);
            const QColor vc = r.verdict == HardwareInfo::Great ? Theme::Color::teal
                              : r.verdict == HardwareInfo::Playable ? Theme::Color::gold
                              : r.verdict == HardwareInfo::Insufficient ? Theme::Color::danger : Theme::Color::faint;
            m_verdict->setText(HardwareInfo::verdictText(r.verdict));
            m_verdict->setStyleSheet(QStringLiteral("QLabel { color: %1; background: rgba(%2,%3,%4,0.16); border: 1px solid rgba(%2,%3,%4,0.5);"
                                                    " border-radius: 14px; padding: 4px 14px; font-weight: 700; }")
                                         .arg(vc.lighter(110).name())
                                         .arg(vc.red())
                                         .arg(vc.green())
                                         .arg(vc.blue()));
            m_verdict->show();
            m_table->set(r);
        });
    }

private:
    void runSearch() {
        const QString q = m_query->text().trimmed();
        if (q.size() < 2)
            return;
        if (!HardwareInfo::instance().ready())
            HardwareInfo::instance().detectAsync();
        m_go->setEnabled(false);
        m_matches->hide();
        setStatus(tr("Recherche sur Steam…"), false);
        PcChecker::instance().search(q);
    }
    void setStatus(const QString& t, bool error) {
        m_status->setText(t);
        m_status->setStyleSheet(QStringLiteral("color: %1;").arg((error ? Theme::Color::danger : Theme::Color::muted).name()));
        m_status->show();
    }
    QLineEdit* m_query;
    QPushButton* m_go;
    QListWidget* m_matches;
    QLabel* m_status;
    QLabel* m_name;
    QLabel* m_verdict;
    PcResultTable* m_table;
};

// ===========================================================================
SystemPage::SystemPage(Library* lib, QWidget* parent) : QWidget(parent), m_lib(lib) {
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; } QScrollArea > QWidget > QWidget { background: transparent; }"));
    outer->addWidget(scroll);
    auto* inner = new QWidget;
    scroll->setWidget(inner);
    auto* v = new QVBoxLayout(inner);
    v->setContentsMargins(32, 24, 32, 32);
    v->setSpacing(14);

    auto* head = new QHBoxLayout;
    auto* titles = new QVBoxLayout;
    auto* title = new QLabel(tr("Mon PC"), inner);
    title->setFont(Theme::font(40, QFont::ExtraBold, true));
    titles->addWidget(title);
    m_summary = new QLabel(inner);
    m_summary->setProperty("role", "muted");
    m_summary->setFont(Theme::font(15));
    m_summary->setWordWrap(true);
    titles->addWidget(m_summary);
    head->addLayout(titles, 1);
    m_rescan = new QPushButton(Theme::icon(QStringLiteral("refresh"), Theme::Color::text, 16), tr("Analyser à nouveau"), inner);
    m_rescan->setCursor(Qt::PointingHandCursor);
    head->addWidget(m_rescan, 0, Qt::AlignTop);
    v->addLayout(head);
    v->addSpacing(6);

    auto* gauges = new QHBoxLayout;
    gauges->setSpacing(14);
    m_cpu = new GaugeCard(tr("Processeur"), inner);
    m_ram = new GaugeCard(tr("Mémoire"), inner);
    m_gpu = new GaugeCard(tr("Carte graphique"), inner);
    m_api = new GaugeCard(tr("DirectX 12 et Vulkan"), inner);
    for (GaugeCard* g : {m_cpu, m_ram, m_gpu, m_api})
        gauges->addWidget(g);
    v->addLayout(gauges);

    // Réglages de jeu : performances, image, écran.
    v->addSpacing(14);
    auto* boostTitle = new QLabel(tr("Réglages de jeu"), inner);
    boostTitle->setFont(Theme::font(22, QFont::Bold, true));
    v->addWidget(boostTitle);
    auto* boostHint = new QLabel(tr("Appliqués à chaque lancement depuis Hoshi, et remis comme avant à la fin de la partie."), inner);
    boostHint->setProperty("role", "muted");
    boostHint->setWordWrap(true);
    v->addWidget(boostHint);
    m_boost = new BoostPanel(inner);
    connect(m_boost, &BoostPanel::message, this, &SystemPage::message);
    v->addWidget(m_boost);

    v->addSpacing(14);
    auto* consoles = new QLabel(tr("Tes consoles"), inner);
    consoles->setFont(Theme::font(22, QFont::Bold, true));
    v->addWidget(consoles);
    auto* hint = new QLabel(tr("Estimation de Hoshi d'après les recommandations des équipes des émulateurs. Passe la souris sur une ligne "
                               "pour voir ce qui manque."), inner);
    hint->setProperty("role", "muted");
    hint->setWordWrap(true);
    v->addWidget(hint);
    m_table = new RequirementsTable(lib, inner);
    v->addWidget(m_table);

    // Jeux PC : vérificateur de Hoshi (exigences de la page Steam du jeu) et 7-Zip.
    v->addSpacing(14);
    auto* pcTitle = new QLabel(tr("Jeux PC"), inner);
    pcTitle->setFont(Theme::font(22, QFont::Bold, true));
    v->addWidget(pcTitle);
    auto* cards = new QHBoxLayout;
    cards->setSpacing(14);
    cards->addWidget(new PcCheckCard(inner), 3);

    auto* zip = new QWidget(inner);
    zip->setObjectName(QStringLiteral("zipCard"));
    zip->setAttribute(Qt::WA_StyledBackground, true);
    zip->setStyleSheet(Theme::glassCardStyle(QStringLiteral("zipCard"), 18));
    auto* zv = new QVBoxLayout(zip);
    zv->setContentsMargins(22, 18, 22, 18);
    zv->setSpacing(8);
    auto* zh = new QLabel(tr("Archives en plusieurs parties"), zip);
    zh->setFont(Theme::font(17, QFont::Bold));
    zv->addWidget(zh);
    auto* zb = new QLabel(tr("Certains jeux sont livrés en plusieurs archives (.part1.rar, .part2.rar… ou .7z.001, .7z.002…). Mets toutes les parties "
                             "dans le même dossier et ouvre la première avec 7-Zip : il assemble le tout."),
                          zip);
    zb->setWordWrap(true);
    zb->setProperty("role", "muted");
    zv->addWidget(zb);
    m_zipStatus = new QLabel(zip);
    m_zipStatus->setWordWrap(true);
    m_zipStatus->setFont(Theme::font(13, QFont::DemiBold));
    zv->addWidget(m_zipStatus);
    zv->addStretch(1);
    m_zipButton = new QPushButton(tr("Télécharger 7-Zip"), zip);
    m_zipButton->setCursor(Qt::PointingHandCursor);
    m_zipButton->setStyleSheet(Theme::primaryButtonStyle(Theme::Color::gold, true));
    connect(m_zipButton, &QPushButton::clicked, zip, [] { QDesktopServices::openUrl(QUrl(QStringLiteral("https://www.7-zip.org/"))); });
    zv->addWidget(m_zipButton, 0, Qt::AlignLeft);
    cards->addWidget(zip, 2);
    v->addLayout(cards);
    v->addStretch(1);

    connect(m_rescan, &QPushButton::clicked, this, [] { HardwareInfo::instance().detectAsync(); });
    connect(&HardwareInfo::instance(), &HardwareInfo::detected, this, &SystemPage::refresh);
    refresh();
}

void SystemPage::activate() {
    if (!HardwareInfo::instance().ready())
        HardwareInfo::instance().detectAsync();
    // 7-Zip : déjà installé ? (Hoshi l'utilise aussi pour les archives .7z des émulateurs)
    const QString zip = Tools::instance().sevenZipPath();
    m_zipStatus->setText(zip.isEmpty() ? tr("7-Zip n'est pas installé sur ce PC.") : tr("7-Zip est installé : %1").arg(QDir::toNativeSeparators(zip)));
    m_zipStatus->setStyleSheet(QStringLiteral("color: %1;").arg((zip.isEmpty() ? Theme::Color::faint : Theme::Color::teal).name()));
    m_zipButton->setVisible(zip.isEmpty());
    m_table->refresh();
    m_boost->refresh();
}

void SystemPage::refresh() {
    const HardwareInfo& hw = HardwareInfo::instance();
    m_table->refresh();
    if (!hw.ready()) {
        m_summary->setText(tr("Analyse des composants…"));
        return;
    }
    const HardwareSpec& s = hw.spec();
    int great = 0, playable = 0, low = 0;
    for (const SystemInfo& sys : Registry::instance().systems()) {
        switch (hw.check(sys.id).verdict) {
        case HardwareInfo::Great: ++great; break;
        case HardwareInfo::Playable: ++playable; break;
        case HardwareInfo::Insufficient: ++low; break;
        default: break;
        }
    }
    QString sum = tr("%1 console(s) tournent parfaitement").arg(great);
    if (playable)
        sum += tr(", %1 sont jouables").arg(playable);
    if (low)
        sum += tr(", %1 demandent un PC plus puissant").arg(low);
    m_summary->setText(sum + QLatin1Char('.'));

    m_cpu->set(s.cpuName.isEmpty() ? tr("Inconnu") : s.cpuName,
               tr("%1 cœurs, %2 threads").arg(s.cores).arg(s.threads) + (s.cpuGhz > 0 ? tr(", %1 GHz").arg(s.cpuGhz, 0, 'f', 1) : QString()),
               s.cores / 8.0, QString::number(s.cores));
    m_ram->set(tr("%1 de RAM").arg(gb(s.ramGb())),
               s.diskFreeBytes > 0 ? tr("%1 libres sur le disque des jeux").arg(gb(s.diskFreeBytes / 1073741824.0)) : QString(),
               s.ramGb() / 32.0, QStringLiteral("%1").arg(qRound(s.ramGb())));
    QString gpuDetail = s.vramBytes > 0 ? tr("%1 de mémoire vidéo").arg(gb(s.vramGb())) : tr("Mémoire vidéo inconnue");
    if (s.gpuTier > 0)
        gpuDetail += tr(", niveau %1 sur 5").arg(s.gpuTier);
    m_gpu->set(s.gpuName.isEmpty() ? tr("Inconnue") : s.gpuName, gpuDetail, s.gpuTier / 5.0, s.gpuTier > 0 ? QString::number(s.gpuTier) : QStringLiteral("?"));
    QStringList feats;
    int score = 0;
    if (s.windows) {
        if (s.d3d12) {
            ++score;
            feats << (s.shaderModel ? tr("DirectX 12, Shader Model %1.%2").arg(s.shaderModel >> 4).arg(s.shaderModel & 0xF) : tr("DirectX 12"));
        } else {
            feats << tr("Pas de DirectX 12");
        }
        if (s.shaderModel >= 0x66)
            ++score;
        if (s.meshShaders) {
            ++score;
            feats << tr("mesh shaders");
        }
    }
    if (s.vulkan) {
        ++score;
        feats << tr("Vulkan");
    }
    const int maxScore = s.windows ? 4 : 1;
    m_api->set(s.os, feats.isEmpty() ? tr("Aucune API graphique récente détectée") : feats.join(QStringLiteral(", ")), qreal(score) / maxScore,
               QStringLiteral("%1/%2").arg(score).arg(maxScore));
}
