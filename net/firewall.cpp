#include "firewall.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QProcess>
#include <QSet>
#include <QThread>

#include <memory>
#include <optional>

namespace firewall {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("FirewallCheck", text);
}

struct Run {
    int exitCode = -1;
    QByteArray output;
};

/// Runs a program and waits for it; nothing if it is missing or hangs.
std::optional<Run> run(const QString& program, const QStringList& arguments, int timeout = 4000)
{
    QProcess process;
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start(program, arguments);
    if (!process.waitForStarted(timeout)) {
        return std::nullopt;
    }
    if (!process.waitForFinished(timeout)) {
        process.kill();
        process.waitForFinished(1000);
        return std::nullopt;
    }
    if (process.exitStatus() != QProcess::NormalExit) {
        return std::nullopt;
    }
    return Run{ process.exitCode(), process.readAll() };
}

const QStringList kWindowsProfiles{ QStringLiteral("Domain"), QStringLiteral("Private"), QStringLiteral("Public") };

[[maybe_unused]] QString windowsAdvice(quint16, quint16)
{
    // The app's inbound rules and the networks the computer is on. Reading
    // them needs no administrator.
    QString program = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
    program.replace(QLatin1Char('\''), QStringLiteral("''"));
    const QString script = QStringLiteral(
        "$ErrorActionPreference = 'SilentlyContinue'\n"
        "Get-NetFirewallProfile | ForEach-Object { \"firewall $($_.Name) $($_.Enabled)\" }\n"
        "Get-NetConnectionProfile | ForEach-Object { \"network $($_.NetworkCategory)\" }\n"
        "Get-NetFirewallApplicationFilter -Program '%1' | Get-NetFirewallRule"
        " | Where-Object { $_.Enabled -eq 'True' -and $_.Direction -eq 'Inbound' }"
        " | ForEach-Object { \"rule $($_.Action) $(($_.Profile.ToString()) -replace ' ', '')\" }\n")
                               .arg(program);
    const auto result = run(QStringLiteral("powershell.exe"),
                            { QStringLiteral("-NoProfile"), QStringLiteral("-NonInteractive"),
                              QStringLiteral("-ExecutionPolicy"), QStringLiteral("Bypass"),
                              QStringLiteral("-Command"), script },
                            10000);
    if (!result) {
        return {};
    }
    switch (windowsVerdict(result->output)) {
    case Verdict::Asks:
        return tr("If Windows asks whether City Builder may use the network, allow it on private networks; "
                  "otherwise the others cannot join.");
    case Verdict::Blocks:
        return tr("Windows Firewall blocks City Builder, so the others cannot join. Open Windows Security → "
                  "Firewall & network protection → Allow an app through firewall, and allow City Builder "
                  "on the network you are on.");
    case Verdict::Open:
    case Verdict::Unknown:
        break;
    }
    return {};
}

[[maybe_unused]] QString linuxAdvice(quint16 tcpPort, quint16 udpPort)
{
    const QString tcp = QString::number(tcpPort);
    const QString udp = QString::number(udpPort);

    // firewalld tells anyone whether a port is open.
    const auto state = run(QStringLiteral("firewall-cmd"), { QStringLiteral("--state") });
    if (state && state->exitCode == 0) {
        const auto tcpOpen = run(QStringLiteral("firewall-cmd"), { QStringLiteral("--query-port=%1/tcp").arg(tcp) });
        const auto udpOpen = run(QStringLiteral("firewall-cmd"), { QStringLiteral("--query-port=%1/udp").arg(udp) });
        if (!(tcpOpen && tcpOpen->exitCode == 0 && udpOpen && udpOpen->exitCode == 0)) {
            return tr("The firewalld firewall may keep the others out. To let them in, run:")
                 + QStringLiteral("\nsudo firewall-cmd --permanent --add-port=%1/tcp --add-port=%2/udp"
                                  "\nsudo firewall-cmd --reload")
                       .arg(tcp, udp);
        }
        return {};
    }

    // ufw keeps its rules to root, but its switch is readable.
    QFile config(QStringLiteral("/etc/ufw/ufw.conf"));
    if (config.open(QIODevice::ReadOnly) && ufwEnabled(config.readAll())) {
        return tr("The ufw firewall is on and may keep the others out. To let them in, run:")
             + QStringLiteral("\nsudo ufw allow %1/tcp\nsudo ufw allow %2/udp").arg(tcp, udp);
    }
    return {};
}

[[maybe_unused]] QString macAdvice(quint16, quint16)
{
    const QString tool = QStringLiteral("/usr/libexec/ApplicationFirewall/socketfilterfw");
    const auto state = run(tool, { QStringLiteral("--getglobalstate") });
    if (!state) {
        return {};
    }
    // The bundle, as the firewall lists apps: …/City Builder.app/Contents/MacOS/x.
    QDir bundle(QCoreApplication::applicationDirPath());
    bundle.cdUp();
    bundle.cdUp();
    const auto app = run(tool, { QStringLiteral("--getappblocked"), bundle.absolutePath() });
    switch (macVerdict(state->output, app ? app->output : QByteArray())) {
    case Verdict::Asks:
        return tr("If macOS asks whether City Builder may accept incoming connections, choose Allow.");
    case Verdict::Blocks:
        return tr("The macOS firewall blocks City Builder, so the others cannot join. Allow it in "
                  "System Settings → Network → Firewall → Options.");
    case Verdict::Open:
    case Verdict::Unknown:
        break;
    }
    return {};
}

} // namespace

Verdict windowsVerdict(const QByteArray& output)
{
    QHash<QString, bool> enabled; // profile -> the firewall is on
    QSet<QString> networks;       // the profiles of the networks the computer is on
    struct Rule {
        bool allow;
        QSet<QString> profiles;
    };
    QList<Rule> rules;

    for (const QByteArray& raw : output.split('\n')) {
        const QList<QByteArray> words = raw.trimmed().split(' ');
        if (words.size() < 2) {
            continue;
        }
        const QString kind = QString::fromLatin1(words[0]);
        const QString first = QString::fromLatin1(words[1]);
        if (kind == QLatin1String("firewall") && words.size() == 3) {
            // NotConfigured leaves the firewall on, as it is out of the box.
            enabled.insert(first, words[2] != "False");
        } else if (kind == QLatin1String("network")) {
            networks.insert(first == QLatin1String("DomainAuthenticated") ? QStringLiteral("Domain") : first);
        } else if (kind == QLatin1String("rule") && words.size() == 3) {
            Rule rule{ first == QLatin1String("Allow"), {} };
            for (const QString& profile : QString::fromLatin1(words[2]).split(QLatin1Char(','))) {
                if (profile == QLatin1String("Any")) {
                    for (const QString& each : kWindowsProfiles) {
                        rule.profiles.insert(each);
                    }
                } else {
                    rule.profiles.insert(profile);
                }
            }
            rules.push_back(rule);
        }
    }

    if (enabled.isEmpty() || networks.isEmpty()) {
        return Verdict::Unknown;
    }
    Verdict verdict = Verdict::Open;
    for (const QString& network : std::as_const(networks)) {
        if (!enabled.value(network, true)) {
            continue;
        }
        bool allowed = false;
        for (const Rule& rule : std::as_const(rules)) {
            if (!rule.profiles.contains(network)) {
                continue;
            }
            // A block rule wins over any allow rule.
            if (!rule.allow) {
                return Verdict::Blocks;
            }
            allowed = true;
        }
        if (!allowed) {
            verdict = Verdict::Asks;
        }
    }
    return verdict;
}

bool ufwEnabled(const QByteArray& config)
{
    for (const QByteArray& raw : config.split('\n')) {
        const QByteArray line = raw.trimmed();
        if (line.startsWith("ENABLED=")) {
            QByteArray value = line.mid(8).trimmed().toLower();
            value.replace('"', "").replace('\'', "");
            return value == "yes";
        }
    }
    return false;
}

Verdict macVerdict(const QByteArray& state, const QByteArray& app)
{
    if (state.contains("State = 0") || state.contains("disabled")) {
        return Verdict::Open;
    }
    if (!state.contains("enabled") && !state.contains("State = 1") && !state.contains("State = 2")) {
        return Verdict::Unknown;
    }
    if (app.contains("blocked")) {
        return Verdict::Blocks;
    }
    if (app.contains("permitted")) {
        return Verdict::Open;
    }
    return Verdict::Asks;
}

QString inspect(quint16 tcpPort, quint16 udpPort)
{
#if defined(Q_OS_WIN)
    return windowsAdvice(tcpPort, udpPort);
#elif defined(Q_OS_MACOS)
    return macAdvice(tcpPort, udpPort);
#elif defined(Q_OS_LINUX)
    return linuxAdvice(tcpPort, udpPort);
#else
    Q_UNUSED(tcpPort)
    Q_UNUSED(udpPort)
    return {};
#endif
}

} // namespace firewall

FirewallCheck::FirewallCheck(QObject *parent)
    : QObject(parent)
{
}

void FirewallCheck::start(quint16 tcpPort, quint16 udpPort)
{
    // The thread outlives this object if it has to; the result then goes nowhere.
    auto result = std::make_shared<QString>();
    QThread *thread = QThread::create([result, tcpPort, udpPort]() { *result = firewall::inspect(tcpPort, udpPort); });
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    connect(thread, &QThread::finished, this, [this, result]() {
        m_advice = *result;
        emit finished();
    });
    thread->start();
}
