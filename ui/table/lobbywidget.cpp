#include "lobbywidget.h"
#include "tablestyle.h"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace {

const QString kPortKey = QStringLiteral("network/port");
const QString kNameKey = QStringLiteral("network/name");
const QString kAddressKey = QStringLiteral("network/address");

/// A rounded panel, as a grouped form on the Mac.
class Panel : public QWidget
{
public:
    explicit Panel(QWidget *parent)
        : QWidget(parent)
    {
        setFixedWidth(480);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(palette().color(QPalette::Base));
        p.drawRoundedRect(QRectF(rect()), 10, 10);
    }
};

QLabel *title(const QString& text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    tablestyle::setTitleFont(label, 26);
    return label;
}

QLabel *hint(const QString& text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setForegroundRole(QPalette::PlaceholderText);
    label->setWordWrap(true);
    label->setAlignment(Qt::AlignHCenter);
    label->setFixedWidth(480);
    return label;
}

void clear(QLayout *layout)
{
    while (QLayoutItem *item = layout->takeAt(0)) {
        delete item->widget();
        delete item;
    }
}

} // namespace

quint16 LobbyWidget::hostPort()
{
    return quint16(QSettings().value(kPortKey, netmsg::kDefaultPort).toUInt());
}

LobbyWidget::LobbyWidget(QWidget *parent)
    : QWidget(parent)
    , m_pages(new QStackedWidget(this))
{
    setAutoFillBackground(true);
    QPalette background = palette();
    background.setColor(QPalette::Window, tablestyle::secondaryBackground(palette()));
    setPalette(background);

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(40, 40, 40, 40);
    outer->addWidget(m_pages);

    // -------------------------------------------------------- host page ---
    auto *hostPage = new QWidget(m_pages);
    auto *hostLayout = new QVBoxLayout(hostPage);
    hostLayout->addStretch();
    hostLayout->addWidget(title(tr("Network Game"), hostPage), 0, Qt::AlignHCenter);
    m_address = hint(QString(), hostPage);
    m_address->setTextInteractionFlags(Qt::TextSelectableByMouse);
    hostLayout->addWidget(m_address, 0, Qt::AlignHCenter);
    hostLayout->addSpacing(20);
    auto *hostPanel = new Panel(hostPage);
    m_hostSeats = new QVBoxLayout(hostPanel);
    m_hostSeats->setContentsMargins(16, 12, 16, 12);
    m_hostSeats->setSpacing(10);
    hostLayout->addWidget(hostPanel, 0, Qt::AlignHCenter);
    hostLayout->addSpacing(20);
    auto *hostButtons = new QHBoxLayout();
    hostButtons->addStretch();
    auto *cancel = new QPushButton(tr("Cancel"), hostPage);
    m_start = new QPushButton(tr("Start Game"), hostPage);
    m_start->setDefault(true);
    for (QPushButton *button : { cancel, m_start }) {
        button->setMinimumSize(140, 36);
        hostButtons->addWidget(button);
    }
    hostButtons->addStretch();
    hostLayout->addLayout(hostButtons);
    hostLayout->addStretch();
    connect(cancel, &QPushButton::clicked, this, &LobbyWidget::back);
    connect(m_start, &QPushButton::clicked, this, [this]() {
        if (m_host) {
            m_host->start();
        }
    });
    m_pages->addWidget(hostPage);

    // -------------------------------------------------------- join page ---
    auto *joinPage = new QWidget(m_pages);
    auto *joinLayout = new QVBoxLayout(joinPage);
    joinLayout->addStretch();
    joinLayout->addWidget(title(tr("Join a Network Game"), joinPage), 0, Qt::AlignHCenter);
    joinLayout->addWidget(hint(tr("Ask the host for the address of their computer."), joinPage), 0, Qt::AlignHCenter);
    joinLayout->addSpacing(20);

    auto *form = new Panel(joinPage);
    auto *formLayout = new QFormLayout(form);
    formLayout->setContentsMargins(16, 12, 16, 12);
    formLayout->setSpacing(10);
    m_name = new QLineEdit(QSettings().value(kNameKey).toString(), form);
    m_name->setPlaceholderText(tr("Your name"));
    m_name->setMaxLength(24);
    m_hostAddress = new QLineEdit(QSettings().value(kAddressKey).toString(), form);
    m_hostAddress->setPlaceholderText(QStringLiteral("192.168.1.20"));
    m_port = new QSpinBox(form);
    m_port->setRange(1, 65535);
    m_port->setValue(hostPort());
    m_port->setGroupSeparatorShown(false);
    formLayout->addRow(tr("Name"), m_name);
    formLayout->addRow(tr("Host address"), m_hostAddress);
    formLayout->addRow(tr("Port"), m_port);
    joinLayout->addWidget(form, 0, Qt::AlignHCenter);
    for (QLineEdit *edit : { m_name, m_hostAddress }) {
        connect(edit, &QLineEdit::returnPressed, this, &LobbyWidget::join);
        connect(edit, &QLineEdit::textChanged, this, &LobbyWidget::refreshJoin);
    }

    joinLayout->addSpacing(12);
    m_status = hint(QString(), joinPage);
    joinLayout->addWidget(m_status, 0, Qt::AlignHCenter);
    m_joinSeatsPanel = new Panel(joinPage);
    m_joinSeats = new QVBoxLayout(m_joinSeatsPanel);
    m_joinSeats->setContentsMargins(16, 12, 16, 12);
    m_joinSeats->setSpacing(10);
    joinLayout->addWidget(m_joinSeatsPanel, 0, Qt::AlignHCenter);
    joinLayout->addSpacing(20);

    auto *joinButtons = new QHBoxLayout();
    joinButtons->addStretch();
    auto *leave = new QPushButton(tr("Back"), joinPage);
    m_join = new QPushButton(tr("Join"), joinPage);
    m_join->setDefault(true);
    for (QPushButton *button : { leave, m_join }) {
        button->setMinimumSize(140, 36);
        joinButtons->addWidget(button);
    }
    joinButtons->addStretch();
    joinLayout->addLayout(joinButtons);
    joinLayout->addStretch();
    connect(leave, &QPushButton::clicked, this, &LobbyWidget::back);
    connect(m_join, &QPushButton::clicked, this, &LobbyWidget::join);
    m_pages->addWidget(joinPage);
}

void LobbyWidget::showHost(NetworkHost *host)
{
    if (m_host) {
        m_host->disconnect(this);
    }
    m_host = host;
    connect(host, &NetworkHost::lobbyChanged, this, &LobbyWidget::refreshHost);

    QStringList addresses = NetworkHost::localAddresses();
    if (addresses.isEmpty()) {
        addresses << QStringLiteral("127.0.0.1");
    }
    m_address->setText(tr("Others join at %1, port %2.").arg(addresses.join(tr(" or ")), QString::number(host->port())));
    refreshHost();
    m_pages->setCurrentIndex(0);
}

void LobbyWidget::showJoin(NetworkClient *client)
{
    if (m_client) {
        m_client->disconnect(this);
    }
    m_client = client;
    connect(client, &NetworkClient::statusChanged, this, &LobbyWidget::refreshJoin);
    connect(client, &NetworkClient::lobbyChanged, this, &LobbyWidget::refreshJoin);
    refreshJoin();
    m_pages->setCurrentIndex(1);
    (m_hostAddress->text().isEmpty() ? m_hostAddress : m_name)->setFocus();
}

void LobbyWidget::refreshHost()
{
    if (!m_host) {
        return;
    }
    fillSeats(m_hostSeats, m_host->lobby(), -1);
    m_start->setEnabled(m_host->canStart());
}

void LobbyWidget::join()
{
    if (!m_client || !m_join->isEnabled()) {
        return;
    }
    QSettings settings;
    settings.setValue(kNameKey, m_name->text().trimmed());
    settings.setValue(kAddressKey, m_hostAddress->text().trimmed());
    m_client->join(m_hostAddress->text(), quint16(m_port->value()), m_name->text());
}

void LobbyWidget::refreshJoin()
{
    if (!m_client) {
        return;
    }
    using Status = NetworkClient::Status;
    const Status status = m_client->status();
    const bool busy = status == Status::Connecting || status == Status::Waiting;
    for (QWidget *field : std::initializer_list<QWidget *>{ m_name, m_hostAddress, m_port }) {
        field->setEnabled(!busy);
    }
    m_join->setEnabled(!busy && !m_hostAddress->text().trimmed().isEmpty());

    m_status->setText(m_client->message());
    m_status->setVisible(!m_client->message().isEmpty());

    const bool seated = status == Status::Waiting && !m_client->lobby().isEmpty();
    m_joinSeatsPanel->setVisible(seated);
    if (seated) {
        fillSeats(m_joinSeats, m_client->lobby(), m_client->seat());
    }
}

void LobbyWidget::fillSeats(QVBoxLayout *list, const QVector<netmsg::LobbySeat>& seats, int you)
{
    clear(list);
    QWidget *panel = list->parentWidget();
    for (int index = 0; index < seats.size(); ++index) {
        const netmsg::LobbySeat& seat = seats[index];
        auto *row = new QWidget(panel);
        auto *rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 0, 0);

        auto *icon = new QLabel(row);
        icon->setPixmap(tablestyle::playerIcon(seat.bot.has_value(), index == you, palette(), 22, devicePixelRatioF()));
        rowLayout->addWidget(icon);

        auto *name = new QLabel(seat.open ? GameSession::defaultName(index) : seat.name, row);
        name->setEnabled(!seat.open);
        rowLayout->addWidget(name, 1);

        QString state;
        if (seat.open) {
            state = tr("Waiting for a player…");
        } else if (seat.bot) {
            state = GameSession::botName(*seat.bot);
        } else if (index == you) {
            state = tr("You");
        } else {
            state = tr("Ready");
        }
        auto *status = new QLabel(state, row);
        status->setForegroundRole(QPalette::PlaceholderText);
        rowLayout->addWidget(status);
        list->addWidget(row);
    }
}
