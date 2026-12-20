#include "KeyboardPanel.h"
#include "PinyinEngine.h"

#include <QApplication>
#include <QGridLayout>
#include <QLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QTest>
#include <QtTest>

class HydraeroInputTest : public QObject {
    Q_OBJECT
private slots:
    void engineOrdersExactFirst();
    void enginePagingWraps();
    void panelComposesAndCommits();
    void panelEnglishIsLiteral();
    void panelForcesEnglishForPasswordAndCode();
    void panelGeometryTwoCells();
};

namespace {

QPushButton* keyByText(QWidget& root, const QString& text) {
    for (QPushButton* b : root.findChildren<QPushButton*>()) {
        if (b->text() == text && b->isVisible()) {
            return b;
        }
    }
    return nullptr;
}

} // namespace

void HydraeroInputTest::engineOrdersExactFirst() {
    PinyinEngine engine;
    const QStringList cands = engine.appendLetter(QChar('z'));
    engine.appendLetter(QChar('e'));
    engine.appendLetter(QChar('n'));
    engine.appendLetter(QChar('g'));
    QVERIFY(!engine.candidates().isEmpty());
    QCOMPARE(engine.candidates().constFirst(), QStringLiteral("曾"));
    QVERIFY(engine.candidates().contains(QStringLiteral("赠")));
    QCOMPARE(engine.commitText(0), QStringLiteral("曾"));
    QCOMPARE(engine.commitText(99), QStringLiteral("曾")); // fallback
    Q_UNUSED(cands);
}

void HydraeroInputTest::enginePagingWraps() {
    PinyinEngine engine;
    for (const QChar ch : QStringLiteral("zhong")) {
        engine.appendLetter(ch);
    }
    QVERIFY(engine.pageCount() >= 1);
    const int pages = engine.pageCount();
    const int firstPage = engine.page();
    engine.nextPage();
    if (pages > 1) {
        QVERIFY(engine.page() != firstPage);
    }
    engine.prevPage();
    QCOMPARE(engine.page(), firstPage);
}

void HydraeroInputTest::panelComposesAndCommits() {
    QWidget host;
    auto* user = new QLineEdit(&host);
    user->setObjectName(QStringLiteral("user"));
    KeyboardPanel panel(&host);
    panel.attachField(user, KeyboardPanel::FieldKind::Username);
    host.show();
    QVERIFY(QTest::qWaitForWindowExposed(&host));

    for (const QChar ch : QStringLiteral("zhanghu")) {
        QPushButton* key = keyByText(panel, QString(ch));
        QVERIFY2(key, qPrintable(QStringLiteral("no key %1").arg(ch)));
        key->click();
        QCoreApplication::processEvents();
    }
    QCOMPARE(user->text(), QStringLiteral("zhanghu")); // rendered buffer

    QPushButton* space = keyByText(panel, QStringLiteral("空格"));
    QVERIFY(space);
    space->click();
    QCoreApplication::processEvents();
    QCOMPARE(user->text(), QStringLiteral("账户"));
}

void HydraeroInputTest::panelEnglishIsLiteral() {
    QWidget host;
    auto* user = new QLineEdit(&host);
    user->setObjectName(QStringLiteral("user"));
    KeyboardPanel panel(&host);
    panel.attachField(user, KeyboardPanel::FieldKind::Username);
    host.show();
    QVERIFY(QTest::qWaitForWindowExposed(&host));

    QPushButton* lang = keyByText(panel, QStringLiteral("中"));
    QVERIFY(lang);
    lang->click();
    QCoreApplication::processEvents();
    QCOMPARE(panel.langMode(), KeyboardPanel::LangMode::English);

    for (const QChar ch : QStringLiteral("admin")) {
        QPushButton* key = keyByText(panel, QString(ch));
        QVERIFY(key);
        key->click();
        QCoreApplication::processEvents();
    }
    QCOMPARE(user->text(), QStringLiteral("admin"));
    QPushButton* space = keyByText(panel, QStringLiteral("空格"));
    QVERIFY(space);
    space->click();
    QCoreApplication::processEvents();
    QCOMPARE(user->text(), QStringLiteral("admin "));
}

void HydraeroInputTest::panelForcesEnglishForPasswordAndCode() {
    QWidget host;
    auto* password = new QLineEdit(&host);
    password->setEchoMode(QLineEdit::Password);
    password->setObjectName(QStringLiteral("password"));
    auto* code = new QLineEdit(&host);
    code->setObjectName(QStringLiteral("code"));
    KeyboardPanel panel(&host);
    host.show();
    QVERIFY(QTest::qWaitForWindowExposed(&host));

    panel.attachField(password, KeyboardPanel::FieldKind::Password);
    QCoreApplication::processEvents();
    QVERIFY(!keyByText(panel, QStringLiteral("中")));
    QVERIFY(!keyByText(panel, QStringLiteral("EN")));
    for (const QChar ch : QStringLiteral("abc")) {
        QPushButton* key = keyByText(panel, QString(ch));
        QVERIFY(key);
        key->click();
        QCoreApplication::processEvents();
    }
    QCOMPARE(password->text(), QStringLiteral("abc"));

    panel.attachField(code, KeyboardPanel::FieldKind::Code);
    QCoreApplication::processEvents();
    QVERIFY(!keyByText(panel, QStringLiteral("符号")));
    for (const QChar ch : QStringLiteral("AB12")) {
        QPushButton* key = keyByText(panel, QString(ch));
        QVERIFY2(key, qPrintable(QStringLiteral("no narrowed key %1").arg(ch)));
        key->click();
        QCoreApplication::processEvents();
    }
    QCOMPARE(code->text(), QStringLiteral("AB12"));
}

void HydraeroInputTest::panelGeometryTwoCells() {
    QWidget host;
    auto* user = new QLineEdit(&host);
    KeyboardPanel panel(&host);
    panel.attachField(user, KeyboardPanel::FieldKind::Username);
    host.resize(1920, 1080);
    host.show();
    QVERIFY(QTest::qWaitForWindowExposed(&host));
    QCoreApplication::processEvents();
    QCoreApplication::processEvents();

    int digitWidth = 0;
    QPushButton* backspace = nullptr;
    QPushButton* enter = nullptr;
    for (QPushButton* b : panel.findChildren<QPushButton*>()) {
        if (!b->isVisible()) {
            continue;
        }
        if (b->text().size() == 1 && b->text().at(0).isDigit()) {
            digitWidth = qMax(digitWidth, b->width());
        }
        if (b->property("backspaceKey").toBool()) {
            backspace = b;
        }
        if (b->text() == QStringLiteral("Enter")) {
            enter = b;
        }
    }
    QVERIFY(digitWidth > 0);
    QVERIFY(backspace);
    QVERIFY(enter);
    // Two-cell assertion in grid-span terms (stable under offscreen):
    // pixel widths lag one layout round behind a rebuild there, so pin
    // the grid spans instead: Backspace/Enter must each span exactly
    // two columns of the key grid.
    QVERIFY(backspace);
    QVERIFY(enter);
    const auto gridSpan = [this](QPushButton* key) {
        if (!key || !key->parentWidget()) {
            return -1;
        }
        auto* grid = key->parentWidget()->layout();
        if (!grid || !grid->inherits("QGridLayout")) {
            return -1;
        }
        int row = -1;
        int col = -1;
        int rowSpan = -1;
        int colSpan = -1;
        static_cast<QGridLayout*>(grid)->getItemPosition(grid->indexOf(key), &row, &col, &rowSpan,
                                                         &colSpan);
        return colSpan;
    };
    QCOMPARE(gridSpan(backspace), 2);
    QCOMPARE(gridSpan(enter), 2);
}

QTEST_MAIN(HydraeroInputTest)
#include "tst_hydraeroinput.moc"
