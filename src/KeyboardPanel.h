#pragma once

#include "PinyinEngine.h"

#include <QWidget>

class QGridLayout;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QTimer;
class QVBoxLayout;

// Touch keyboard panel, bound to one active QLineEdit at a time.
//
// Behaviour contract (mirrors the proven login-keyboard semantics):
//  - shown only while a field is active (attach/detach drive visibility);
//  - field kind decides composition: Username composes pinyin in Chinese
//    mode, Password/Code fields are forced English literal input;
//  - composition renders underlined inside the field over a snapshot of
//    the committed text; commit restores the snapshot then inserts,
//    cancel restores it verbatim and drops the buffer;
//  - candidate bar is fixed-height with in-row paging (8/page);
//  - Backspace deletes the buffer first, then committed text, and
//    long-press auto-repeats;
//  - Enter advances through fields (submitRequested on the last when
//    wired by the host) or commits the first candidate while composing.
class KeyboardPanel : public QWidget {
    Q_OBJECT
public:
    enum class FieldKind { Username, Password, Code, Plain };
    enum class LangMode { Chinese, English };

    explicit KeyboardPanel(QWidget* parent = nullptr);

    void attachField(QLineEdit* field, FieldKind kind);
    void detach();

    [[nodiscard]] QLineEdit* activeField() const { return m_activeField; }
    [[nodiscard]] LangMode langMode() const { return effectiveLangMode(); }
    [[nodiscard]] bool composing() const { return m_engine.composing(); }

    // Physical-keyboard parity: returns true when consumed.
    bool handlePhysicalKey(class QKeyEvent* event);

signals:
    // Enter pressed on the last field (or Space/Enter commit semantics
    // exhausted): the host decides next-field / submit.
    void submitRequested(QLineEdit* field);

private:
    enum class KeyAction {
        Char,
        Backspace,
        Shift,
        Caps,
        ToggleSymbols,
        ToggleLang,
        Space,
        Enter,
        Candidate,
        NextPage,
        PrevPage
    };

    void rebuildKeys();
    void handleKey(KeyAction action, const QString& payload);
    void insertText(const QString& text);
    void insertCode(const QString& text);
    void backspaceActive();
    void renderComposition();
    void restoreCommitted();
    void clearComposition();
    [[nodiscard]] QString compositionText() const;
    void refreshCandidates();
    void commitCandidate(int index);
    void commitRaw();
    void updateBarState();
    void updateEnterLabel();
    [[nodiscard]] LangMode effectiveLangMode() const;
    [[nodiscard]] bool fieldForcesEnglish() const;
    [[nodiscard]] bool isCodeField() const;
    [[nodiscard]] QString committedText() const;

    PinyinEngine m_engine;
    QLineEdit* m_activeField = nullptr;
    FieldKind m_kind = FieldKind::Plain;
    LangMode m_langMode = LangMode::Chinese; // session memory (username fields)
    bool m_symbolsMode = false;
    bool m_shift = false;
    bool m_capsLock = false;

    // Snapshot baseline for composition rendering.
    QString m_snapshotText;
    int m_snapshotCursor = 0;
    bool m_rendering = false;

    QVBoxLayout* m_layout = nullptr;
    QWidget* m_candidateBar = nullptr;
    QLabel* m_barLabel = nullptr;
    QHBoxLayout* m_candidateLayout = nullptr;
    QList<QPushButton*> m_candidateButtons;
    QWidget* m_gridWidget = nullptr;
    QGridLayout* m_grid = nullptr;
    QList<QPushButton*> m_keys;
    QPushButton* m_enterKey = nullptr;
    QPushButton* m_langKey = nullptr;
    QTimer* m_repeatTimer = nullptr;
};
