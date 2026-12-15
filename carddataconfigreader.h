#ifndef CARDDATACONFIGREADER_H
#define CARDDATACONFIGREADER_H

#include "logic/cards/card.h"

#include <QMap>
#include <QString>

#include <memory>

using CardCatalog = QMap<CardId, std::shared_ptr<Card>>;

/// Reads the texts and pictures of the cards from CardsDataConfig.ini.
/// Prices and dice come from the rules (cbcg::kCards), not from the file.
class CardDataConfigReader
{
public:
    CardDataConfigReader(QString configFilePath = "");

    bool isConfigDataReady();

    /// One display card for each card of the game.
    CardCatalog readCatalog() const;

private:
    QString m_configFilePath;
    bool m_isConfigDataReady;
};

#endif // CARDDATACONFIGREADER_H
