#include "PcChecker.h"

#include "Net.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QUrl>
#include <QUrlQuery>

PcChecker& PcChecker::instance() {
    static PcChecker c;
    return c;
}

// --- Processeur : indice de performance approximatif d'après le nom -----------------------------------
// Repère grossier : Core i5 de 4e génération ≈ 1,6 ; Ryzen 5 3600 ≈ 2,5 ; Ryzen 7 7800X3D ≈ 3,7.
double PcChecker::cpuScore(const QString& raw) {
    const QString n = raw.toLower();
    QRegularExpressionMatch m;
    // Intel Core i3/i5/i7/i9-NNNN(N)
    m = QRegularExpression(QStringLiteral("i([3579])[- ](\\d{4,5})")).match(n);
    if (m.hasMatch()) {
        const int tier = m.captured(1).toInt();
        const QString digits = m.captured(2);
        const int gen = digits.size() == 5 ? digits.left(2).toInt() : digits.left(1).toInt();
        const double base = tier == 3 ? 0.9 : tier == 5 ? 1.15 : tier == 7 ? 1.4 : 1.6;
        return base * (1.0 + 0.12 * qMax(0, gen - 2));
    }
    // Intel Core Ultra 5/7/9
    m = QRegularExpression(QStringLiteral("ultra\\s*([579])")).match(n);
    if (m.hasMatch())
        return (m.captured(1).toInt() == 5 ? 1.15 : m.captured(1).toInt() == 7 ? 1.4 : 1.6) * (1.0 + 0.12 * 12);
    // AMD Ryzen 3/5/7/9 NNNN
    m = QRegularExpression(QStringLiteral("ryzen\\s*([3579])\\s*(?:pro\\s*)?(\\d)(\\d{3})")).match(n);
    if (m.hasMatch()) {
        const int tier = m.captured(1).toInt();
        const int series = m.captured(2).toInt(); // 1 000 à 9 000
        static const QHash<int, double> genFactor = {{1, 1.25}, {2, 1.4}, {3, 1.75}, {4, 1.85}, {5, 2.2}, {6, 2.3}, {7, 2.6}, {8, 2.7}, {9, 2.9}};
        const double base = tier == 3 ? 1.0 : tier == 5 ? 1.25 : tier == 7 ? 1.45 : 1.6;
        return base * genFactor.value(series, 1.8);
    }
    if (n.contains(QLatin1String("threadripper")))
        return 3.0;
    m = QRegularExpression(QStringLiteral("fx[- ]?(\\d)\\d{3}")).match(n);
    if (m.hasMatch())
        return 0.75 + 0.05 * m.captured(1).toInt();
    if (n.contains(QLatin1String("phenom")) || n.contains(QLatin1String("athlon")) || n.contains(QLatin1String("core 2")) ||
        n.contains(QLatin1String("pentium")) || n.contains(QLatin1String("celeron")))
        return 0.6;
    if (n.contains(QLatin1String("apple m")))
        return 2.6;
    // Sinon : cœurs × fréquence, si la page les donne (« quad-core 3.0 GHz »).
    double ghz = 0;
    int cores = 0;
    m = QRegularExpression(QStringLiteral("(\\d(?:[.,]\\d+)?)\\s*ghz")).match(n);
    if (m.hasMatch())
        ghz = m.captured(1).replace(QLatin1Char(','), QLatin1Char('.')).toDouble();
    if (n.contains(QLatin1String("dual")))
        cores = 2;
    else if (n.contains(QLatin1String("quad")))
        cores = 4;
    else if (n.contains(QLatin1String("hexa")) || n.contains(QLatin1String("six")))
        cores = 6;
    else if (n.contains(QLatin1String("octa")) || n.contains(QLatin1String("eight")))
        cores = 8;
    m = QRegularExpression(QStringLiteral("(\\d+)\\s*(?:cores|cœurs|coeurs)")).match(n);
    if (m.hasMatch())
        cores = m.captured(1).toInt();
    if (ghz > 0 && cores > 0)
        return cores * ghz / 7.0;
    return 0;
}

namespace {
double gigabytes(const QString& text) {
    const auto m = QRegularExpression(QStringLiteral("(\\d+(?:[.,]\\d+)?)\\s*(TB|GB|MB|Go|Mo|To)"), QRegularExpression::CaseInsensitiveOption).match(text);
    if (!m.hasMatch())
        return 0;
    double v = m.captured(1).replace(QLatin1Char(','), QLatin1Char('.')).toDouble();
    const QString u = m.captured(2).toUpper();
    if (u == QLatin1String("MB") || u == QLatin1String("MO"))
        v /= 1024.0;
    else if (u == QLatin1String("TB") || u == QLatin1String("TO"))
        v *= 1024.0;
    return v;
}
QString stripTags(QString s) {
    s.replace(QRegularExpression(QStringLiteral("<br\\s*/?>")), QStringLiteral(" "));
    s.remove(QRegularExpression(QStringLiteral("<[^>]+>")));
    s.replace(QStringLiteral("&amp;"), QStringLiteral("&")).replace(QStringLiteral("&nbsp;"), QStringLiteral(" ")).replace(QStringLiteral("&reg;"), QString())
        .replace(QStringLiteral("&trade;"), QString()).replace(QStringLiteral("®"), QString()).replace(QStringLiteral("™"), QString());
    return s.simplified();
}
QString normTitle(const QString& t) {
    QString s = t.toLower();
    s.remove(QRegularExpression(QStringLiteral("[^a-z0-9]")));
    return s;
}
} // namespace

// Exigences d'une page Steam (bloc HTML « Minimum » ou « Recommended »).
PcChecker::Spec PcChecker::parse(const QString& html) {
    Spec s;
    static const QRegularExpression li(QStringLiteral("<li>(.*?)</li>"), QRegularExpression::DotMatchesEverythingOption);
    auto it = li.globalMatch(html);
    while (it.hasNext()) {
        const QString item = it.next().captured(1);
        const auto km = QRegularExpression(QStringLiteral("<strong>\\s*([^<:]+?)\\s*:?\\s*</strong>\\s*:?(.*)"), QRegularExpression::DotMatchesEverythingOption).match(item);
        if (!km.hasMatch())
            continue;
        const QString key = km.captured(1).trimmed().toLower();
        const QString val = stripTags(km.captured(2));
        if (val.isEmpty())
            continue;
        s.valid = true;
        if (key.startsWith(QLatin1String("os")))
            s.os = val;
        else if (key.startsWith(QLatin1String("processor")) || key.startsWith(QLatin1String("cpu")))
            s.cpu = val;
        else if (key.startsWith(QLatin1String("memory")) || key == QLatin1String("ram"))
            s.ram = val;
        else if (key.startsWith(QLatin1String("graphics")) || key.startsWith(QLatin1String("video")) || key.startsWith(QLatin1String("gpu")))
            s.gpu = val;
        else if (key.startsWith(QLatin1String("directx")))
            s.directx = val;
        else if (key.contains(QLatin1String("storage")) || key.contains(QLatin1String("hard")) || key.contains(QLatin1String("disk")))
            s.storage = val;
    }
    s.ramGb = gigabytes(s.ram);
    s.storageGb = gigabytes(s.storage);
    // Processeur : le moins exigeant des modèles cités (« Core i5-8400 / Ryzen 5 2600 »).
    for (const QString& part : s.cpu.split(QRegularExpression(QStringLiteral("\\s*(?:/|\\bor\\b|\\||,)\\s*")), Qt::SkipEmptyParts)) {
        const double sc = cpuScore(part);
        if (sc > 0)
            s.cpuScore = s.cpuScore > 0 ? qMin(s.cpuScore, sc) : sc;
    }
    if (s.cpuScore <= 0)
        s.cpuScore = cpuScore(s.cpu);
    // Carte graphique : la moins exigeante des cartes citées ; mémoire vidéo si elle est donnée.
    for (const QString& part : s.gpu.split(QRegularExpression(QStringLiteral("\\s*(?:/|\\bor\\b|\\||,)\\s*")), Qt::SkipEmptyParts)) {
        const bool named = QRegularExpression(QStringLiteral("(?i)(rtx|gtx|rx\\s*\\d|radeon|arc|geforce|iris|uhd)")).match(part).hasMatch();
        if (!named)
            continue;
        const int t = HardwareInfo::tierForGpu(part, 0);
        if (t > 0)
            s.gpuTier = s.gpuTier > 0 ? qMin(s.gpuTier, t) : t;
    }
    const auto vm = QRegularExpression(QStringLiteral("(\\d+(?:[.,]\\d+)?)\\s*(GB|Go)\\b(?:\\s*(?:of\\s*)?(?:VRAM|video|dedicated))?"),
                                       QRegularExpression::CaseInsensitiveOption).match(s.gpu);
    if (vm.hasMatch())
        s.vramGb = vm.captured(1).replace(QLatin1Char(','), QLatin1Char('.')).toDouble();
    const auto dx = QRegularExpression(QStringLiteral("(\\d{1,2})")).match(s.directx);
    if (dx.hasMatch())
        s.dx = dx.captured(1).toInt();
    return s;
}

PcChecker::Result PcChecker::compare(const Result& in) const {
    Result r = in;
    r.lines.clear();
    const HardwareSpec& me = HardwareInfo::instance().spec();
    auto okIf = [](bool known, bool ok) { return known ? (ok ? 1 : 0) : -1; };
    const double myCpu = cpuScore(me.cpuName);
    {
        Line l{tr("Processeur"), r.min.cpu, r.rec.cpu, me.cpuName};
        l.minOk = okIf(myCpu > 0 && r.min.cpuScore > 0, myCpu >= r.min.cpuScore * 0.95);
        l.recOk = okIf(myCpu > 0 && r.rec.cpuScore > 0, myCpu >= r.rec.cpuScore * 0.95);
        r.lines << l;
    }
    {
        Line l{tr("Mémoire"), r.min.ram, r.rec.ram, tr("%1 Go").arg(qRound(me.ramGb()))};
        l.minOk = okIf(r.min.ramGb > 0 && me.ramBytes > 0, me.ramGb() + 0.6 >= r.min.ramGb);
        l.recOk = okIf(r.rec.ramGb > 0 && me.ramBytes > 0, me.ramGb() + 0.6 >= r.rec.ramGb);
        r.lines << l;
    }
    {
        Line l{tr("Carte graphique"), r.min.gpu, r.rec.gpu,
               me.gpuName + (me.vramBytes > 0 ? tr(" (%1 Go)").arg(qRound(me.vramGb())) : QString())};
        auto gpuOk = [&](const Spec& s) {
            if (s.gpuTier <= 0 && s.vramGb <= 0)
                return -1;
            bool ok = true;
            if (s.gpuTier > 0 && me.gpuTier > 0)
                ok = ok && me.gpuTier >= s.gpuTier;
            if (s.vramGb > 0 && me.vramBytes > 0)
                ok = ok && me.vramGb() + 0.3 >= s.vramGb;
            return ok ? 1 : 0;
        };
        l.minOk = gpuOk(r.min);
        l.recOk = gpuOk(r.rec);
        r.lines << l;
    }
    {
        const int myDx = me.d3d12 ? 12 : (me.windows ? 11 : 0);
        Line l{tr("DirectX"), r.min.directx, r.rec.directx, myDx ? tr("Version %1").arg(myDx) : tr("Inconnu")};
        l.minOk = okIf(r.min.dx > 0 && myDx > 0, myDx >= r.min.dx);
        l.recOk = okIf(r.rec.dx > 0 && myDx > 0, myDx >= r.rec.dx);
        r.lines << l;
    }
    {
        const double freeGb = me.diskFreeBytes / 1073741824.0;
        Line l{tr("Espace disque"), r.min.storage, r.rec.storage, me.diskFreeBytes > 0 ? tr("%1 Go libres").arg(qRound(freeGb)) : tr("Inconnu")};
        l.minOk = okIf(r.min.storageGb > 0 && me.diskFreeBytes > 0, freeGb >= r.min.storageGb);
        l.recOk = okIf(r.rec.storageGb > 0 && me.diskFreeBytes > 0, freeGb >= r.rec.storageGb);
        r.lines << l;
    }
    // Verdict : un composant sous le minimum suffit à le rendre « trop juste ».
    bool anyMin = false, minFail = false, recFail = false, anyRec = false;
    for (const Line& l : r.lines) {
        if (l.component == tr("Espace disque"))
            continue; // l'espace libre se libère : il ne décide pas du verdict
        anyMin |= l.minOk >= 0;
        anyRec |= l.recOk >= 0;
        minFail |= l.minOk == 0;
        recFail |= l.recOk == 0;
    }
    if (!anyMin && !anyRec)
        r.verdict = HardwareInfo::Unknown;
    else if (minFail)
        r.verdict = HardwareInfo::Insufficient;
    else if (recFail || !anyRec)
        r.verdict = HardwareInfo::Playable;
    else
        r.verdict = HardwareInfo::Great;
    return r;
}

void PcChecker::search(const QString& query) {
    QUrl url(QStringLiteral("https://store.steampowered.com/api/storesearch/"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("term"), query);
    q.addQueryItem(QStringLiteral("l"), QStringLiteral("french"));
    q.addQueryItem(QStringLiteral("cc"), QStringLiteral("FR"));
    url.setQuery(q);
    Net::instance().get(url, this, [this](bool ok, const QByteArray& data, const QString& err) {
        QVector<Match> out;
        if (!ok) {
            emit searchFinished(out, tr("Impossible de joindre Steam : %1").arg(err));
            return;
        }
        for (const QJsonValue v : QJsonDocument::fromJson(data).object().value(QStringLiteral("items")).toArray()) {
            const QJsonObject o = v.toObject();
            if (o.value(QStringLiteral("type")).toString() == QLatin1String("app"))
                out << Match{o.value(QStringLiteral("id")).toInt(), o.value(QStringLiteral("name")).toString()};
        }
        emit searchFinished(out, out.isEmpty() ? tr("Aucun jeu trouvé sur Steam pour cette recherche.") : QString());
    });
}

void PcChecker::check(int appId) {
    const QUrl url(QStringLiteral("https://store.steampowered.com/api/appdetails?appids=%1&l=english").arg(appId));
    Net::instance().get(url, this, [this, appId](bool ok, const QByteArray& data, const QString& err) {
        Result r;
        r.appId = appId;
        if (!ok) {
            r.error = tr("Impossible de joindre Steam : %1").arg(err);
            emit checkFinished(r);
            return;
        }
        const QJsonObject d = QJsonDocument::fromJson(data).object().value(QString::number(appId)).toObject().value(QStringLiteral("data")).toObject();
        r.name = d.value(QStringLiteral("name")).toString();
        r.image = d.value(QStringLiteral("header_image")).toString();
        const QJsonValue req = d.value(QStringLiteral("pc_requirements"));
        if (req.isObject()) {
            r.min = parse(req.toObject().value(QStringLiteral("minimum")).toString());
            r.rec = parse(req.toObject().value(QStringLiteral("recommended")).toString());
        }
        if (!r.min.valid && !r.rec.valid)
            r.error = tr("La page Steam de ce jeu ne donne pas d'exigences pour PC.");
        emit checkFinished(compare(r));
    });
}

HardwareInfo::Verdict PcChecker::verdictForTitle(const QString& title) {
    const QString key = normTitle(title);
    if (key.size() < 3 || !HardwareInfo::instance().ready())
        return HardwareInfo::Unknown;
    const int known = m_titleVerdicts.value(key, -3);
    if (known >= 0)
        return HardwareInfo::Verdict(known);
    if (known != -3)
        return HardwareInfo::Unknown; // recherche en cours ou jeu absent de Steam
    m_titleVerdicts.insert(key, -1);
    QUrl url(QStringLiteral("https://store.steampowered.com/api/storesearch/"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("term"), title);
    q.addQueryItem(QStringLiteral("l"), QStringLiteral("english"));
    q.addQueryItem(QStringLiteral("cc"), QStringLiteral("FR"));
    url.setQuery(q);
    Net::instance().get(url, this, [this, key, title](bool ok, const QByteArray& data, const QString&) {
        int appId = 0;
        if (ok) {
            for (const QJsonValue v : QJsonDocument::fromJson(data).object().value(QStringLiteral("items")).toArray()) {
                const QJsonObject o = v.toObject();
                if (normTitle(o.value(QStringLiteral("name")).toString()) == key) { // même nom : pas de devinette
                    appId = o.value(QStringLiteral("id")).toInt();
                    break;
                }
            }
        }
        if (!appId) {
            m_titleVerdicts.insert(key, -2);
            return;
        }
        auto* ctx = new QObject(this);
        connect(this, &PcChecker::checkFinished, ctx, [this, ctx, key, title, appId](const Result& r) {
            if (r.appId != appId)
                return;
            m_titleVerdicts.insert(key, r.error.isEmpty() ? int(r.verdict) : -2);
            ctx->deleteLater();
            emit titleVerdictReady(title);
        });
        check(appId);
    });
    return HardwareInfo::Unknown;
}
