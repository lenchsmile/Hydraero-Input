#pragma once

#include <QString>
#include <QStringList>

// Pure pinyin composition engine (no widgets). The widget panel +
// host field own rendering/commit; this class owns the buffer,
// candidate ordering and paging.
//
// Ordering contract: exact full-length matches first, then prefix
// matches in declaration order (declaration order IS frequency order
// in PinyinData). Space/Enter commit candidate 0. Backspace edits the
// buffer before touching committed text. Cancel drops the buffer.

class PinyinEngine {
public:
    // Feeds one letter into the composition buffer (lowercased).
    // Returns the refreshed candidate list for the new buffer.
    [[nodiscard]] QStringList appendLetter(QChar ch);

    // Removes the last buffered letter. Returns false when the buffer
    // was already empty (caller should delete committed text instead).
    bool backspace();

    [[nodiscard]] bool composing() const { return !m_buffer.isEmpty(); }
    [[nodiscard]] QString buffer() const { return m_buffer; }
    [[nodiscard]] QStringList candidates() const { return m_candidates; }
    [[nodiscard]] static constexpr int candidatesPerPage() { return 8; }
    [[nodiscard]] int pageCount() const;
    [[nodiscard]] int page() const { return m_page; }

    // Current page slice [page*perPage, ...).
    [[nodiscard]] QStringList pageCandidates() const;

    // Advances/wraps the candidate page. No-op with <= 1 page.
    void nextPage();
    void prevPage();

    // Selected candidate text: index into the FULL candidate list;
    // out-of-range falls back to the first candidate, then the raw buffer.
    [[nodiscard]] QString commitText(int index) const;

    void reset();

private:
    [[nodiscard]] QStringList candidatesFor(const QString& buffer) const;
    void refresh();

    QString m_buffer;
    QStringList m_candidates;
    int m_page = 0;
};
