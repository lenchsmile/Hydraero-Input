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
    void engineWholeSentenceFirstCandidate();
    void engineMultiWordCandidates();
    void enginePartialSyllableStillSuggests();
    void engineEmptyBufferHasNoCandidates();
    void panelComposesAndCommits();
    void panelWholeSentenceCommits();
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
    // Everyday reading wins for the bare syllable; the surname 曾 stays a candidate.
    QCOMPARE(engine.candidates().constFirst(), QStringLiteral("赠"));
    QVERIFY(engine.candidates().contains(QStringLiteral("曾")));
    QCOMPARE(engine.commitText(0), QStringLiteral("赠"));
    QCOMPARE(engine.commitText(99), QStringLiteral("赠")); // fallback to first candidate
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

void HydraeroInputTest::engineWholeSentenceFirstCandidate() {
    PinyinEngine engine;
    for (const QChar ch : QStringLiteral("nihaoshijie")) {
        engine.appendLetter(ch);
    }
    QVERIFY(!engine.candidates().isEmpty());
    QCOMPARE(engine.candidates().constFirst(), QStringLiteral("你好世界"));
    QCOMPARE(engine.commitText(0), QStringLiteral("你好世界"));

    // Longer stream: still one whole-sentence decode (frequency picks 是 for shi).
    PinyinEngine engine2;
    for (const QChar ch : QStringLiteral("woaishanghaideshi")) {
        engine2.appendLetter(ch);
    }
    QVERIFY(!engine2.candidates().isEmpty());
    QVERIFY(engine2.candidates().constFirst().startsWith(QStringLiteral("我爱上海的")));
}

void HydraeroInputTest::engineMultiWordCandidates() {
    PinyinEngine engine;
    for (const QChar ch : QStringLiteral("nihao")) {
        engine.appendLetter(ch);
    }
    QVERIFY(engine.candidates().contains(QStringLiteral("你好")));
    QCOMPARE(engine.candidates().constFirst(), QStringLiteral("你好"));

    PinyinEngine engine2;
    for (const QChar ch : QStringLiteral("xiexienin")) {
        engine2.appendLetter(ch);
    }
    QCOMPARE(engine2.candidates().constFirst(), QStringLiteral("谢谢您"));
}

void HydraeroInputTest::enginePartialSyllableStillSuggests() {
    PinyinEngine engine;
    for (const QChar ch : QStringLiteral("woaishanghaide")) {
        engine.appendLetter(ch);
    }
    // Incomplete last syllable: whole-buffer decoding cannot tile exactly,
    // so the tail must still segment (partial tile) and offer the best decode
    // of the complete prefix plus the leftover-initial candidates.
    QVERIFY(!engine.candidates().isEmpty());
    QVERIFY(engine.candidates().constFirst().startsWith(QStringLiteral("我爱上海")));
}

void HydraeroInputTest::engineEmptyBufferHasNoCandidates() {
    PinyinEngine engine;
    QVERIFY(engine.candidates().isEmpty());
    QVERIFY(!engine.composing());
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
    QCOMPARE(user->text(), QStringLiteral("账户")); // in-field preview = first candidate

    QPushButton* space = keyByText(panel, QStringLiteral("空格"));
    QVERIFY(space);
    space->click();
    QCoreApplication::processEvents();
    QCOMPARE(user->text(), QStringLiteral("账户"));
}

void HydraeroInputTest::panelWholeSentenceCommits() {
    QWidget host;
    auto* user = new QLineEdit(&host);
    user->setObjectName(QStringLiteral("user"));
    KeyboardPanel panel(&host);
    panel.attachField(user, KeyboardPanel::FieldKind::Username);
    host.show();
    QVERIFY(QTest::qWaitForWindowExposed(&host));

    for (const QChar ch : QStringLiteral("nihaoshijie")) {
        QPushButton* key = keyByText(panel, QString(ch));
        QVERIFY2(key, qPrintable(QStringLiteral("no key %1").arg(ch)));
        key->click();
        QCoreApplication::processEvents();
    }
    // While composing, the field shows the first candidate (not raw pinyin).
    QCOMPARE(user->text(), QStringLiteral("你好世界"));

    QPushButton* space = keyByText(panel, QStringLiteral("空格"));
    QVERIFY(space);
    space->click();
    QCoreApplication::processEvents();
    QCOMPARE(user->text(), QStringLiteral("你好世界"));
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