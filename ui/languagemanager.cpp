#include "languagemanager.h"

#include <QApplication>
#include <QCoreApplication>
#include <QFile>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QSettings>

CatalogTranslator LanguageManager::s_translator;

bool CatalogTranslator::loadCatalog(const QString& locale)
{
    QFile file(QStringLiteral(":/translations/citybuilder_%1.json").arg(locale));
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject())
        return false;
    m_messages.clear();
    const QJsonObject object = document.object();
    for (auto it = object.begin(); it != object.end(); ++it)
        m_messages.insert(it.key(), it.value().toString());
    return true;
}

QString CatalogTranslator::translate(const char *, const char *sourceText,
                                     const char *, int) const
{
    return m_messages.value(QString::fromUtf8(sourceText));
}

QStringList LanguageManager::languages()
{
    return { QStringLiteral("en"), QStringLiteral("ar"), QStringLiteral("zh"),
             QStringLiteral("fr"), QStringLiteral("ru"), QStringLiteral("es") };
}

QString LanguageManager::displayName(const QString& locale)
{
    static const QHash<QString, QString> names{
        { QStringLiteral("en"), QStringLiteral("English") },
        { QStringLiteral("ar"), QStringLiteral("العربية") },
        { QStringLiteral("zh"), QStringLiteral("中文") },
        { QStringLiteral("fr"), QStringLiteral("Français") },
        { QStringLiteral("ru"), QStringLiteral("Русский") },
        { QStringLiteral("es"), QStringLiteral("Español") },
    };
    return names.value(locale, names.value(QStringLiteral("en")));
}

QString LanguageManager::systemLanguage()
{
    const QString language = QLocale::system().name().section(QLatin1Char('_'), 0, 0).toLower();
    return languages().contains(language) ? language : QStringLiteral("en");
}

QString LanguageManager::currentLanguage()
{
    QSettings settings;
    const QString saved = settings.value(QStringLiteral("interfaceLanguage")).toString();
    return languages().contains(saved) ? saved : systemLanguage();
}

bool LanguageManager::setLanguage(const QString& locale)
{
    if (!languages().contains(locale))
        return false;

    if (!s_translator.loadCatalog(locale))
        return false;
    qApp->removeTranslator(&s_translator);
    if (locale != QLatin1String("en"))
        qApp->installTranslator(&s_translator);
    qApp->setLayoutDirection(locale == QLatin1String("ar") ? Qt::RightToLeft : Qt::LeftToRight);

    QSettings settings;
    settings.setValue(QStringLiteral("interfaceLanguage"), locale);
    return true;
}
