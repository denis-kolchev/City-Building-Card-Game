#include "carddataconfigreader.h"

#include <QCoreApplication>
#include <QDebug>
#include <QFile>
#include <QRegularExpression>
#include <QTextStream>

CardDataConfigReader::CardDataConfigReader(QString configFilePath)
    : m_configFilePath(configFilePath)
    , m_isConfigDataReady(false)
{
    if (m_configFilePath.isEmpty()) {
        // A file next to the executable wins, so the texts can be edited;
        // otherwise the copy built into the app, so a deployed app on any
        // system finds its cards without installing the INI beside it.
        m_configFilePath = QCoreApplication::applicationDirPath() + "/CardsDataConfig.ini";
        if (!QFile::exists(m_configFilePath) && QFile::exists(":/CardsDataConfig.ini")) {
            m_configFilePath = ":/CardsDataConfig.ini";
        }
    }

    m_isConfigDataReady = QFile::exists(m_configFilePath);
    if (!m_isConfigDataReady) {
        qWarning() << "Card data file not found:" << m_configFilePath;
    }
}

bool CardDataConfigReader::isConfigDataReady()
{
    return m_isConfigDataReady;
}

void CardDataConfigReader::notifyConfigReady()
{
    if (m_isConfigDataReady) {
        emit configDataReadyToRead();
    }
}

CardCatalog CardDataConfigReader::readCatalog() const
{
    // [Card_07] holds the texts of CardId 7, the Cafe.
    QMap<int, QMap<QString, QString>> sections;

    QFile file(m_configFilePath);
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&file);
        const QRegularExpression sectionRegex(R"(\[Card_(\d+)\])");
        const QRegularExpression keyValueRegex(R"((\w+)\s*=\s*(.*))");

        int currentSection = -1;
        while (!in.atEnd()) {
            const QString line = in.readLine().trimmed();
            if (line.isEmpty() || line.startsWith(';') || line.startsWith('#')) {
                continue;
            }

            const auto sectionMatch = sectionRegex.match(line);
            if (sectionMatch.hasMatch()) {
                currentSection = sectionMatch.captured(1).toInt();
                continue;
            }

            const auto keyValueMatch = keyValueRegex.match(line);
            if (keyValueMatch.hasMatch() && currentSection >= 0) {
                sections[currentSection][keyValueMatch.captured(1)] = keyValueMatch.captured(2);
            }
        }
    } else {
        qWarning() << "Cannot open the card data file:" << m_configFilePath;
    }

    CardCatalog catalog;
    for (const cbcg::CardInfo& info : cbcg::kCards) {
        const auto data = sections.value(cbcg::index(info.id));
        const QString title = QCoreApplication::translate(
            "Cards", data.value("title", QString("Card %1").arg(cbcg::index(info.id))).toUtf8().constData());
        const QString description = QCoreApplication::translate(
            "Cards", data.value("description").toUtf8().constData());
        catalog.insert(info.id, std::make_shared<Card>(title,
                                                       description,
                                                       data.value("image"),
                                                       displayActivationValues(info.id),
                                                       displayCardType(info.id),
                                                       data.value("pack", "0").toInt(),
                                                       info.price,
                                                       info.id));
    }
    return catalog;
}
