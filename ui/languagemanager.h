#ifndef LANGUAGEMANAGER_H
#define LANGUAGEMANAGER_H

#include <QTranslator>
#include <QStringList>
#include <QHash>

class CatalogTranslator final : public QTranslator
{
public:
    bool loadCatalog(const QString& locale);
    QString translate(const char *context, const char *sourceText,
                      const char *disambiguation = nullptr, int n = -1) const override;

private:
    QHash<QString, QString> m_messages;
};

/// Persists the interface language and chooses the OS interface locale once.
class LanguageManager
{
public:
    static QStringList languages();
    static QString currentLanguage();
    static bool setLanguage(const QString& locale);
    static QString displayName(const QString& locale);
    static QString systemLanguage();

private:
    static CatalogTranslator s_translator;
};

#endif
