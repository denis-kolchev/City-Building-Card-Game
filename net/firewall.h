#pragma once

// What might keep the others from reaching this computer's table, and what to
// do about it. The host checks once it opens the table:
//
//   Windows  asks whether the app may use the network the first time it opens
//            a port; a "Cancel" there leaves block rules behind, so the check
//            reads the app's inbound rules for the networks it is on.
//   Linux    asks nothing; ufw and firewalld silently drop the players, so the
//            check finds them and gives the commands that open the ports.
//   macOS    asks like Windows when its firewall is on.

#include <QByteArray>
#include <QObject>
#include <QString>

namespace firewall {

enum class Verdict {
    Unknown, // nothing to go by
    Open,    // nothing stands in the way
    Asks,    // the system asks the person at the host
    Blocks,  // the system drops the players
};

/// Reads the lines of the Windows check (see firewall.cpp):
/// "firewall <profile> <True|False|NotConfigured>", "network <category>",
/// "rule <Allow|Block> <profiles>".
Verdict windowsVerdict(const QByteArray& output);
/// Whether /etc/ufw/ufw.conf turns ufw on.
bool ufwEnabled(const QByteArray& config);
/// Reads `socketfilterfw --getglobalstate` and `--getappblocked`.
Verdict macVerdict(const QByteArray& state, const QByteArray& app);

/// Looks at this computer's firewall and says what to do, or nothing. Blocks
/// for a few seconds at most: run it off the GUI thread, see FirewallCheck.
QString inspect(quint16 tcpPort, quint16 udpPort);

} // namespace firewall

/// firewall::inspect() in the background.
class FirewallCheck : public QObject
{
    Q_OBJECT

public:
    explicit FirewallCheck(QObject *parent = nullptr);

    /// Checks in a thread of its own; finished() follows unless this is gone.
    void start(quint16 tcpPort, quint16 udpPort);
    /// What to tell the host; empty when nothing stands in the way or nothing is known.
    QString advice() const { return m_advice; }

signals:
    void finished();

private:
    QString m_advice;
};
