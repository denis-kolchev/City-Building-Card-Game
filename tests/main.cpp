#include <catch2/catch_session.hpp>

#include <QCoreApplication>

// The card data reader needs a QCoreApplication (it finds the INI through
// applicationDirPath), so the tests use their own main.
int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    return Catch::Session().run(argc, argv);
}
