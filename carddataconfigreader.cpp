#include "carddataconfigreader.h"

#include <QCoreApplication>
#include <QFile>
#include <QRegularExpression>
#include <QTimer>

CardDataConfigReader::CardDataConfigReader(QString configFilePath)
    : m_settings(configFilePath, QSettings::IniFormat)
    , m_configFilePath(configFilePath)
    , m_isConfigDataReady(false)
{
    // Still needs to change this code somehow
    m_configFilePath = QCoreApplication::applicationDirPath() + "/CardsDataConfig.ini";
    if (QFile::exists(m_configFilePath)) {
        qDebug() << "Config file has found: " << m_configFilePath;
        m_isConfigDataReady = true;
        // Call timer, cause slot might not be created yet
    } else {
        m_isConfigDataReady = false;
        qDebug() << "File not found!";
    }

    if (m_settings.status() != QSettings::NoError) {
        qDebug() << "Error loading file!";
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

void CardDataConfigReader::handleReadFromRange(CardId begin, CardId end)
{
    emit sendCardData(readFromRange(begin, end));
}

void CardDataConfigReader::handleRequestCardData(CardId begin,
                                                 CardId end,
                                                 std::shared_ptr<CardDataHandler> handler)
{
    auto cards = readFromRange(begin, end);

    handler->handleCardData(cards);
}

namespace {

CardType cardTypeFromString(const QString& typeStr)
{
    // "Agricultiral" is the spelling the INI used before; keep reading it.
    if (typeStr == "Agricultural" || typeStr == "Agricultiral") {
        return CardType::Agricultural;
    } else if (typeStr == "Business") {
        return CardType::Business;
    } else if (typeStr == "Dining") {
        return CardType::Dining;
    } else if (typeStr == "Farm") {
        return CardType::Farm;
    } else if (typeStr == "Fruit") {
        return CardType::Fruit;
    } else if (typeStr == "Landmark") {
        return CardType::Landmark;
    } else if (typeStr == "Mining") {
        return CardType::Mining;
    } else if (typeStr == "Production") {
        return CardType::Production;
    } else if (typeStr == "Ship") {
        return CardType::Ship;
    } else if (typeStr == "Shop") {
        return CardType::Shop;
    }

    qWarning() << "Unknown card type in the INI:" << typeStr;
    return CardType::Agricultural;
}

} // namespace

std::shared_ptr<Card> CardDataConfigReader::createCard(int cardNumber, const QMap<QString, QString>& data)
{
    const QString title = data.value("title", "Unknown");
    const QString description = data.value("description", "No description");
    const QString imagePath = data.value("image", "");

    QSet<int> activationValues;
    for (const QString& value : data.value("activationValue", "").split(' ', Qt::SkipEmptyParts)) {
        activationValues.insert(value.toUShort());
    }

    const CardType type = cardTypeFromString(data.value("type", "Agricultural"));
    const int pack = data.value("pack", "0").toUShort();
    const int price = data.value("price", "0").toUShort();

    return m_factory.createCard(title, description, imagePath, activationValues, type, pack, price, CardId(cardNumber));
}

QVector<std::shared_ptr<Card>> CardDataConfigReader::readFromRange(CardId begin, CardId end)
{
    QVector<std::shared_ptr<Card>> cards;

    QFile file(m_configFilePath);

    if (!file.exists()) {
        qDebug() << "Error: INI file not found at" << m_configFilePath;
        return cards;
    }

    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qDebug() << "Error: Cannot open INI file.";
        return cards;
    }

    QTextStream in(&file);

    QRegularExpression sectionRegex(R"(\[Card_(\d+)\])"); // Matches [Card_XX]
    QRegularExpression keyValueRegex(R"((\w+)\s*=\s*(.*))"); // Matches key=value

    QString currentSection;
    QMap<QString, QString> currentCardData;

    auto finishSection = [&]() {
        if (currentSection.isEmpty()) {
            return;
        }
        // The section number is the card id: [Card_07] is CardId::Cafe.
        const int cardNumber = currentSection.toInt();
        if (cardNumber >= int(begin) && cardNumber <= int(end)) {
            cards.append(createCard(cardNumber, currentCardData));
        }
    };

    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith(';') || line.startsWith('#')) continue;

        QRegularExpressionMatch sectionMatch = sectionRegex.match(line);
        if (sectionMatch.hasMatch()) {
            finishSection();
            currentSection = sectionMatch.captured(1);
            currentCardData.clear();
            continue;
        }

        QRegularExpressionMatch keyValueMatch = keyValueRegex.match(line);
        if (keyValueMatch.hasMatch() && !currentSection.isEmpty()) {
            currentCardData[keyValueMatch.captured(1)] = keyValueMatch.captured(2);
        }
    }
    finishSection();

    file.close();
    return cards;
}
