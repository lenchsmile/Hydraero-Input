#include "KeyboardPanel.h"

#include <QFont>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QtGlobal>

namespace {

constexpr int kKeyHeight = 62;
constexpr int kKeyGap = 8;
constexpr int kCandidateRowHeight = 52;
constexpr int kCandidateButtonHeight = 44;
constexpr int kRepeatDelayMs = 450;
constexpr int kRepeatIntervalMs = 70;
constexpr QLatin1String kLeftSentinel("\x01");
constexpr QLatin1String kRightSentinel("\x02");
constexpr int kCodeLength = 16;

QString codeText(const QString& raw) {
    QString plain;
    for (const QChar ch : raw) {
        if (ch == QLatin1Char('-')) {
            continue;
        }
        plain += ch.toUpper();
        if (plain.size() >= kCodeLength) {
            break;
        }
    }
    QString out;
    for (int i = 0; i < plain.size(); ++i) {
        if (i > 0 && i % 4 == 0) {
            out += QLatin1Char('-');
        }
        out += plain.at(i);
    }
    return out;
}

} // namespace

KeyboardPanel::KeyboardPanel(QWidget* parent) : QWidget(parent) {
    setStyleSheet(QStringLiteral(
        "KeyboardPanel { background-color: rgba(8, 26, 48, 246);"
        " border: 1px solid #2b6ea8; border-radius: 16px; }"));
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(28, 14, 28, 18);
    m_layout->setSpacing(kKeyGap);

    m_candidateBar = new QWidget(this);
    m_candidateBar->setFixedHeight(kCandidateRowHeight);
    auto* row = new QHBoxLayout(m_candidateBar);
    row->setContentsMargins(0, 4, 0, 4);
    row->setSpacing(8);
    m_barLabel = new QLabel(this);
    {
        QFont f = m_barLabel->font();
        f.setPixelSize(20);
        f.setBold(true);
        m_barLabel->setFont(f);
    }
    m_barLabel->setStyleSheet(QStringLiteral("QLabel { color: #9db8d2; background: transparent; }"));
    row->addWidget(m_barLabel);
    m_candidateLayout = new QHBoxLayout;
    m_candidateLayout->setSpacing(8);
    row->addLayout(m_candidateLayout, 1);
    m_layout->addWidget(m_candidateBar);

    m_gridWidget = new QWidget(this);
    m_gridWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_grid = new QGridLayout(m_gridWidget);
    m_grid->setContentsMargins(0, 0, 0, 0);
    m_grid->setHorizontalSpacing(kKeyGap);
    m_grid->setVerticalSpacing(kKeyGap);
    for (int r = 0; r < 5; ++r) {
        m_grid->setRowStretch(r, 1);
    }
    m_layout->addWidget(m_gridWidget, 1);

    m_repeatTimer = new QTimer(this);
    m_repeatTimer->setInterval(kRepeatIntervalMs);
    connect(m_repeatTimer, &QTimer::timeout, this,
            [this] { handleKey(KeyAction::Backspace, QString()); });

    rebuildKeys();
    hide();
}

void KeyboardPanel::attachField(QLineEdit* field, FieldKind kind) {
    if (m_activeField && m_activeField != field) {
        clearComposition();
    }
    m_activeField = field;
    m_kind = kind;
    if (field) {
        if (!field->hasFocus()) {
            field->setFocus(Qt::OtherFocusReason);
        }
        m_snapshotText = field->text();
        m_snapshotCursor = field->cursorPosition();
    }
    rebuildKeys();
    updateBarState();
    updateEnterLabel();
    show();
    raise();
}

void KeyboardPanel::detach() {
    if (m_repeatTimer) {
        m_repeatTimer->stop();
    }
    clearComposition();
    m_activeField = nullptr;
    hide();
}

KeyboardPanel::LangMode KeyboardPanel::effectiveLangMode() const {
    return fieldForcesEnglish() ? LangMode::English : m_langMode;
}

bool KeyboardPanel::fieldForcesEnglish() const {
    return m_kind == FieldKind::Password || m_kind == FieldKind::Code;
}

bool KeyboardPanel::isCodeField() const { return m_kind == FieldKind::Code; }

QString KeyboardPanel::committedText() const {
    if (!m_activeField) {
        return QString();
    }
    return m_rendering ? m_snapshotText : m_activeField->text();
}

void KeyboardPanel::rebuildKeys() {
    if (!m_grid) {
        return;
    }
    while (QLayoutItem* item = m_grid->takeAt(0)) {
        if (QWidget* w = item->widget()) {
            delete w;
        }
        delete item;
    }
    m_keys.clear();
    m_enterKey = nullptr;
    m_langKey = nullptr;
    if (m_repeatTimer) {
        m_repeatTimer->stop();
    }

    const QString normalQss = QStringLiteral(
        "QPushButton { background-color: rgba(16, 44, 74, 235); color: #edf7ff;"
        " border: 1px solid #2b6ea8; border-radius: 12px; padding: 0px;"
        " min-height: 32px; outline: none; font-size: 22px; }"
        "QPushButton:pressed { background-color: rgba(10, 80, 140, 245); }"
        "QPushButton:checked { background-color: rgba(10, 95, 208, 245); color: #ffffff; }");
    const QString primaryQss = QStringLiteral(
        "QPushButton { background-color: #0a5fd0; color: #ffffff;"
        " border: 1px solid #3aa0ff; border-radius: 12px; padding: 0px;"
        " min-height: 32px; outline: none; font-size: 22px; }"
        "QPushButton:pressed { background-color: #084ea8; }");

    auto makeKey = [this, &normalQss, &primaryQss](const QString& label, KeyAction action,
                                                   const QString& payload, bool primary = false) {
        auto* key = new QPushButton(label, this);
        key->setFixedHeight(kKeyHeight);
        key->setCursor(Qt::PointingHandCursor);
        key->setFocusPolicy(Qt::NoFocus);
        key->setStyleSheet(primary ? primaryQss : normalQss);
        QFont font = key->font();
        font.setPixelSize(22);
        font.setBold(true);
        key->setFont(font);
        if (action == KeyAction::Backspace) {
            key->setProperty("backspaceKey", true);
            connect(key, &QPushButton::pressed, this, [this] {
                if (m_repeatTimer) {
                    m_repeatTimer->start(kRepeatDelayMs);
                }
            });
            connect(key, &QPushButton::released, this, [this] {
                if (m_repeatTimer) {
                    m_repeatTimer->stop();
                }
            });
        }
        connect(key, &QPushButton::clicked, this,
                [this, action, payload] { handleKey(action, payload); });
        m_keys.append(key);
        return key;
    };

    const bool codeActive = isCodeField();
    const bool upperFace = m_capsLock || m_shift || codeActive;
    auto face = [upperFace, codeActive](const QString& letter) {
        if (codeActive) {
            return letter.toUpper();
        }
        return upperFace ? letter.toUpper() : letter.toLower();
    };

    const QStringList rowA = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"};
    const QStringList rowB = {"Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P"};
    const QStringList rowC = {"A", "S", "D", "F", "G", "H", "J", "K", "L"};
    const QStringList rowD = {"Z", "X", "C", "V", "B", "N", "M"};

    if (codeActive) {
        // Narrowed layout: digits + letters only, no symbol layer.
        for (int i = 0; i < rowA.size(); ++i) {
            m_grid->addWidget(makeKey(rowA.at(i), KeyAction::Char, rowA.at(i)), 0, i);
        }
        for (int i = 0; i < rowB.size(); ++i) {
            const QString label = face(rowB.at(i));
            m_grid->addWidget(makeKey(label, KeyAction::Char, label), 1, i);
        }
        for (int i = 0; i < rowC.size(); ++i) {
            const QString label = face(rowC.at(i));
            m_grid->addWidget(makeKey(label, KeyAction::Char, label), 2, i + 1);
        }
        m_grid->addWidget(makeKey(tr("空格"), KeyAction::Space, QString()), 2, 0);
        for (int i = 0; i < rowD.size(); ++i) {
            const QString label = face(rowD.at(i));
            m_grid->addWidget(makeKey(label, KeyAction::Char, label), 3, 2 + i);
        }
        m_grid->addWidget(makeKey(tr("⌫"), KeyAction::Backspace, QString()), 3, 9);
        m_grid->addWidget(makeKey(tr("←"), KeyAction::Char, QString(kLeftSentinel)), 4, 0);
        m_grid->addWidget(makeKey(tr("→"), KeyAction::Char, QString(kRightSentinel)), 4, 1);
        m_grid->addWidget(makeKey(tr("空格"), KeyAction::Space, QString()), 4, 2, 1, 2);
        m_enterKey = makeKey(tr("Enter"), KeyAction::Enter, QString(), true);
        m_grid->addWidget(m_enterKey, 4, 4, 1, 6);
        return;
    }

    if (!m_symbolsMode) {
        for (int i = 0; i < rowA.size(); ++i) {
            m_grid->addWidget(makeKey(rowA.at(i), KeyAction::Char, rowA.at(i)), 0, i);
        }
        for (int i = 0; i < rowB.size(); ++i) {
            const QString label = face(rowB.at(i));
            m_grid->addWidget(makeKey(label, KeyAction::Char, label), 1, i);
        }
        auto* caps = makeKey(tr("Caps"), KeyAction::Caps, QString());
        caps->setCheckable(true);
        caps->setChecked(m_capsLock);
        m_grid->addWidget(caps, 2, 0);
        for (int i = 0; i < rowC.size(); ++i) {
            const QString label = face(rowC.at(i));
            m_grid->addWidget(makeKey(label, KeyAction::Char, label), 2, i + 1);
        }
        auto* shift = makeKey(tr("Shift"), KeyAction::Shift, QString());
        shift->setCheckable(true);
        shift->setChecked(m_shift);
        m_grid->addWidget(shift, 3, 0);
        for (int i = 0; i < rowD.size(); ++i) {
            const QString label = face(rowD.at(i));
            m_grid->addWidget(makeKey(label, KeyAction::Char, label), 3, 1 + i);
        }
        // Backspace: exactly two cells (columns 8-9), flush right.
        m_grid->addWidget(makeKey(tr("⌫"), KeyAction::Backspace, QString()), 3, 8, 1, 2);

        const bool langToggleable = (m_kind == FieldKind::Username);
        if (langToggleable) {
            m_langKey = makeKey(effectiveLangMode() == LangMode::Chinese ? tr("中") : tr("EN"),
                                KeyAction::ToggleLang, QString());
            m_langKey->setCheckable(true);
            m_langKey->setChecked(effectiveLangMode() == LangMode::Chinese);
            m_grid->addWidget(m_langKey, 4, 0, 1, 2);
            m_grid->addWidget(makeKey(tr("符号"), KeyAction::ToggleSymbols, QString()), 4, 2, 1, 2);
            m_grid->addWidget(makeKey(tr("空格"), KeyAction::Space, QString()), 4, 4, 1, 2);
        } else {
            m_grid->addWidget(makeKey(tr("符号"), KeyAction::ToggleSymbols, QString()), 4, 0, 1, 2);
            m_grid->addWidget(makeKey(tr("空格"), KeyAction::Space, QString()), 4, 2, 1, 4);
        }
        m_grid->addWidget(makeKey(tr("←"), KeyAction::Char, QString(kLeftSentinel)), 4, 6);
        m_grid->addWidget(makeKey(tr("→"), KeyAction::Char, QString(kRightSentinel)), 4, 7);
        // Enter: exactly two cells (columns 8-9).
        m_enterKey = makeKey(tr("Enter"), KeyAction::Enter, QString(), true);
        m_grid->addWidget(m_enterKey, 4, 8, 1, 2);
    } else {
        const QStringList row1 = {"-", "_", "=", "+", "!", "@", "#", "$", "%", "^"};
        const QStringList row2 = {"&", "*", "(", ")", "[", "]", "{", "}", ":", ";"};
        const QStringList row3 = {"<", ">", "/", "\\", "|", "~", "`", "\"", "'", "?"};
        const QStringList row4 = {".", ",", "。", "，", "·", "•", "—", "…"};
        for (int i = 0; i < row1.size(); ++i) {
            m_grid->addWidget(makeKey(row1.at(i), KeyAction::Char, row1.at(i)), 0, i);
        }
        for (int i = 0; i < row2.size(); ++i) {
            m_grid->addWidget(makeKey(row2.at(i), KeyAction::Char, row2.at(i)), 1, i);
        }
        for (int i = 0; i < row3.size(); ++i) {
            m_grid->addWidget(makeKey(row3.at(i), KeyAction::Char, row3.at(i)), 2, i);
        }
        for (int i = 0; i < row4.size(); ++i) {
            m_grid->addWidget(makeKey(row4.at(i), KeyAction::Char, row4.at(i)), 3, i + 1);
        }
        m_grid->addWidget(makeKey(tr("⌫"), KeyAction::Backspace, QString()), 4, 0, 1, 2);
        m_grid->addWidget(makeKey(tr("字母"), KeyAction::ToggleSymbols, QString()), 4, 2, 1, 2);
        m_grid->addWidget(makeKey(tr("空格"), KeyAction::Space, QString()), 4, 4, 1, 4);
        m_enterKey = makeKey(tr("Enter"), KeyAction::Enter, QString(), true);
        m_grid->addWidget(m_enterKey, 4, 8, 1, 2);
    }
    updateEnterLabel();
}

void KeyboardPanel::handleKey(KeyAction action, const QString& payload) {
    if (!m_activeField) {
        return;
    }
    switch (action) {
    case KeyAction::Char: {
        QString text = payload;
        if (text == QString(kLeftSentinel)) {
            clearComposition();
            m_activeField->cursorBackward(false);
            return;
        }
        if (text == QString(kRightSentinel)) {
            clearComposition();
            m_activeField->cursorForward(false);
            return;
        }
        const bool composes = (m_kind == FieldKind::Username) &&
                              effectiveLangMode() == LangMode::Chinese && text.size() == 1 &&
                              text.at(0).isLetter();
        if (composes) {
            if (m_shift) {
                m_shift = false;
                rebuildKeys();
            }
            if (!m_engine.composing()) {
                m_snapshotText = m_activeField->text();
                m_snapshotCursor = m_activeField->cursorPosition();
            }
            m_engine.appendLetter(text.at(0));
            refreshCandidates();
            renderComposition();
            return;
        }
        if (m_engine.composing()) {
            commitRaw();
        }
        if (text.size() == 1 && text.at(0).isLetter() && !isCodeField()) {
            const bool upper = (m_capsLock != m_shift);
            text = upper ? text.toUpper() : text.toLower();
            if (m_shift) {
                m_shift = false;
                rebuildKeys();
            }
        }
        insertText(text);
        break;
    }
    case KeyAction::Backspace:
        if (m_engine.composing()) {
            if (m_engine.backspace()) {
                refreshCandidates();
                renderComposition();
            } else {
                clearComposition();
            }
        } else {
            backspaceActive();
        }
        break;
    case KeyAction::Shift:
        m_shift = !m_shift;
        rebuildKeys();
        updateBarState();
        break;
    case KeyAction::Caps:
        m_capsLock = !m_capsLock;
        rebuildKeys();
        updateBarState();
        break;
    case KeyAction::ToggleSymbols:
        if (m_engine.composing()) {
            commitRaw();
        }
        m_symbolsMode = !m_symbolsMode;
        if (m_symbolsMode) {
            m_shift = false;
        }
        rebuildKeys();
        updateBarState();
        break;
    case KeyAction::ToggleLang:
        if (m_kind != FieldKind::Username) {
            break;
        }
        clearComposition();
        m_langMode = (m_langMode == LangMode::Chinese) ? LangMode::English : LangMode::Chinese;
        rebuildKeys();
        updateBarState();
        break;
    case KeyAction::Space:
        if (m_engine.composing()) {
            commitCandidate(0);
        } else {
            insertText(QStringLiteral(" "));
        }
        break;
    case KeyAction::Enter:
        if (m_engine.composing()) {
            commitCandidate(0);
        } else {
            emit submitRequested(m_activeField);
        }
        break;
    case KeyAction::Candidate:
        commitCandidate(payload.toInt());
        break;
    case KeyAction::NextPage:
        m_engine.nextPage();
        refreshCandidates();
        break;
    case KeyAction::PrevPage:
        m_engine.prevPage();
        refreshCandidates();
        break;
    }
}

void KeyboardPanel::insertText(const QString& text) {
    if (!m_activeField || text.isEmpty()) {
        return;
    }
    if (isCodeField()) {
        insertCode(text);
        return;
    }
    const int pos = m_activeField->cursorPosition();
    m_activeField->insert(text);
    m_activeField->setCursorPosition(pos + text.size());
    if (!m_rendering && !m_engine.composing()) {
        m_snapshotText = m_activeField->text();
        m_snapshotCursor = m_activeField->cursorPosition();
    }
}

void KeyboardPanel::insertCode(const QString& text) {
    QString incoming;
    for (const QChar ch : text) {
        if (ch.isLetterOrNumber()) {
            incoming += ch.toUpper();
        }
    }
    if (incoming.isEmpty()) {
        return;
    }
    QString plain;
    for (const QChar ch : m_activeField->text()) {
        if (ch != QLatin1Char('-')) {
            plain += ch;
        }
    }
    const int plainPos = qMin(m_activeField->cursorPosition(), plain.size());
    const QString merged = (plain.left(plainPos) + incoming + plain.mid(plainPos)).left(kCodeLength);
    const QString formatted = codeText(merged);
    const QSignalBlocker blocker(m_activeField);
    m_activeField->setText(formatted);
    m_activeField->setCursorPosition(formatted.size());
    if (!m_rendering && !m_engine.composing()) {
        m_snapshotText = formatted;
        m_snapshotCursor = formatted.size();
    }
}

void KeyboardPanel::backspaceActive() {
    if (!m_activeField) {
        return;
    }
    if (isCodeField()) {
        QString plain;
        for (const QChar ch : m_activeField->text()) {
            if (ch != QLatin1Char('-')) {
                plain += ch;
            }
        }
        if (plain.isEmpty()) {
            return;
        }
        plain.chop(1);
        const QString formatted = codeText(plain);
        const QSignalBlocker blocker(m_activeField);
        m_activeField->setText(formatted);
        m_activeField->setCursorPosition(formatted.size());
        if (!m_rendering && !m_engine.composing()) {
            m_snapshotText = formatted;
            m_snapshotCursor = formatted.size();
        }
        return;
    }
    const int pos = m_activeField->cursorPosition();
    if (pos <= 0) {
        return;
    }
    m_activeField->setText(m_activeField->text().remove(pos - 1, 1));
    m_activeField->setCursorPosition(pos - 1);
    if (!m_rendering && !m_engine.composing()) {
        m_snapshotText = m_activeField->text();
        m_snapshotCursor = m_activeField->cursorPosition();
    }
}

QString KeyboardPanel::compositionText() const {
    if (!m_engine.composing()) {
        return QString();
    }
    const QStringList candidates = m_engine.candidates();
    return candidates.isEmpty() ? m_engine.buffer() : candidates.constFirst();
}

void KeyboardPanel::renderComposition() {
    if (!m_activeField || !m_engine.composing()) {
        return;
    }
    const int ins = qBound(0, m_snapshotCursor, m_snapshotText.size());
    const QString preview = compositionText();
    const QString rendered = m_snapshotText.left(ins) + preview + m_snapshotText.mid(ins);
    const QSignalBlocker blocker(m_activeField);
    m_rendering = true;
    m_activeField->setText(rendered);
    m_activeField->setCursorPosition(ins + preview.size());
    m_rendering = false;
}

void KeyboardPanel::restoreCommitted() {
    if (!m_activeField || !m_engine.composing()) {
        return;
    }
    const QSignalBlocker blocker(m_activeField);
    m_rendering = true;
    m_activeField->setText(m_snapshotText);
    m_activeField->setCursorPosition(qBound(0, m_snapshotCursor, m_snapshotText.size()));
    m_rendering = false;
}

void KeyboardPanel::clearComposition() {
    restoreCommitted();
    m_engine.reset();
    for (QPushButton* b : m_candidateButtons) {
        if (m_candidateLayout) {
            m_candidateLayout->removeWidget(b);
        }
        delete b;
    }
    m_candidateButtons.clear();
    updateBarState();
}

void KeyboardPanel::commitCandidate(int index) {
    if (!m_engine.composing()) {
        return;
    }
    const QString text = m_engine.commitText(index);
    clearComposition();
    insertText(text);
}

void KeyboardPanel::commitRaw() {
    if (!m_engine.composing()) {
        return;
    }
    const QString text = m_engine.buffer();
    clearComposition();
    insertText(text);
}

void KeyboardPanel::refreshCandidates() {
    if (!m_candidateLayout) {
        return;
    }
    for (QPushButton* b : m_candidateButtons) {
        m_candidateLayout->removeWidget(b);
        delete b;
    }
    m_candidateButtons.clear();
    updateBarState();
    if (!m_engine.composing()) {
        return;
    }
    const QStringList page = m_engine.pageCandidates();
    const int start = m_engine.page() * PinyinEngine::candidatesPerPage();
    for (int i = 0; i < page.size(); ++i) {
        auto* button = new QPushButton(page.at(i), m_candidateBar);
        button->setFixedHeight(kCandidateButtonHeight);
        button->setMinimumWidth(72);
        button->setCursor(Qt::PointingHandCursor);
        button->setFocusPolicy(Qt::NoFocus);
        const bool isDefault = (start + i == 0);
        button->setStyleSheet(
            isDefault
                ? QStringLiteral("QPushButton { background-color: #0a5fd0; color: #ffffff;"
                                 " border: 1px solid #3aa0ff; border-radius: 12px;"
                                 " padding: 0px 10px; outline: none; }"
                                 "QPushButton:pressed { background-color: #084ea8; }")
                : QStringLiteral("QPushButton { background-color: rgba(16,44,74,235);"
                                 " color: #edf7ff; border: 1px solid #2b6ea8;"
                                 " border-radius: 12px; padding: 0px 10px; outline: none; }"
                                 "QPushButton:pressed { background-color: rgba(10,80,140,245); }"));
        QFont font = button->font();
        font.setPixelSize(22);
        font.setBold(true);
        button->setFont(font);
        const int index = start + i;
        connect(button, &QPushButton::clicked, this,
                [this, index] { handleKey(KeyAction::Candidate, QString::number(index)); });
        m_candidateButtons.append(button);
        m_candidateLayout->addWidget(button);
    }
    if (m_engine.pageCount() > 1) {
        auto makePager = [this](const QString& glyph, KeyAction action) {
            auto* pager = new QPushButton(glyph, m_candidateBar);
            pager->setFixedHeight(kCandidateButtonHeight);
            pager->setMinimumWidth(48);
            pager->setCursor(Qt::PointingHandCursor);
            pager->setFocusPolicy(Qt::NoFocus);
            pager->setStyleSheet(QStringLiteral(
                "QPushButton { background-color: transparent; color: #7cc7ff;"
                " border: 1px solid #2b6ea8; border-radius: 12px;"
                " padding: 0px 6px; outline: none; }"
                "QPushButton:pressed { background-color: rgba(10,80,140,245); color: #ffffff; }"));
            QFont font = pager->font();
            font.setPixelSize(22);
            font.setBold(true);
            pager->setFont(font);
            connect(pager, &QPushButton::clicked, this,
                    [this, action] { handleKey(action, QString()); });
            return pager;
        };
        m_candidateLayout->addWidget(makePager(tr("‹"), KeyAction::PrevPage));
        m_candidateLayout->addWidget(makePager(tr("›"), KeyAction::NextPage));
    }
    m_candidateLayout->addStretch(1);
}

void KeyboardPanel::updateBarState() {
    if (!m_barLabel) {
        return;
    }
    QFont font = m_barLabel->font();
    font.setBold(m_engine.composing());
    m_barLabel->setFont(font);
    if (m_engine.composing()) {
        m_barLabel->setText(QStringLiteral("<u>%1</u>").arg(m_engine.buffer()));
        m_barLabel->setStyleSheet(QStringLiteral("QLabel { color: #7cc7ff; background: transparent; }"));
        return;
    }
    if (m_symbolsMode) {
        m_barLabel->setText(tr("符号"));
    } else if (!m_activeField) {
        m_barLabel->setText(tr("触摸键盘"));
    } else if (isCodeField()) {
        m_barLabel->setText(tr("恢复码 · 大写"));
    } else if (m_kind == FieldKind::Username) {
        m_barLabel->setText(effectiveLangMode() == LangMode::Chinese ? tr("用户名 · 中文")
                                                                     : tr("用户名 · 英文"));
    } else if (m_kind == FieldKind::Password) {
        m_barLabel->setText((m_capsLock != m_shift) ? tr("密码 · 大写锁定已开") : tr("密码 · 英文"));
    } else {
        m_barLabel->setText(tr("英文"));
    }
    m_barLabel->setStyleSheet(QStringLiteral("QLabel { color: #9db8d2; background: transparent; }"));
}

void KeyboardPanel::updateEnterLabel() {
    if (m_enterKey) {
        m_enterKey->setText(tr("Enter"));
    }
}

bool KeyboardPanel::handlePhysicalKey(QKeyEvent* event) {
    if (!m_activeField || !event || event->isAutoRepeat()) {
        return false;
    }
    switch (event->key()) {
    case Qt::Key_Escape:
        if (m_engine.composing()) {
            clearComposition();
            return true;
        }
        return false;
    case Qt::Key_Backspace:
        handleKey(KeyAction::Backspace, QString());
        return true;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (m_engine.composing()) {
            commitCandidate(0);
            return true;
        }
        return false;
    case Qt::Key_Space:
        if (m_engine.composing()) {
            commitCandidate(0);
            return true;
        }
        return false;
    case Qt::Key_Left:
        clearComposition();
        m_activeField->cursorBackward(false);
        return true;
    case Qt::Key_Right:
        clearComposition();
        m_activeField->cursorForward(false);
        return true;
    case Qt::Key_Tab:
    case Qt::Key_Backtab:
        return false;
    default:
        break;
    }
    const QString text = event->text();
    if (text.size() == 1) {
        const QChar ch = text.at(0);
        if (ch.isLetter() && m_kind == FieldKind::Username &&
            effectiveLangMode() == LangMode::Chinese) {
            if (!m_engine.composing()) {
                m_snapshotText = m_activeField->text();
                m_snapshotCursor = m_activeField->cursorPosition();
            }
            m_engine.appendLetter(ch);
            refreshCandidates();
            renderComposition();
            return true;
        }
        if (m_engine.composing()) {
            commitRaw();
        }
        return false;
    }
    return false;
}
