#pragma once

#include <QString>
#include <QStringList>

// Whole-sentence pinyin composition engine (no widgets). The widget
// panel + host field own rendering/commit; this class owns the buffer,
// syllable segmentation, whole-sentence decoding and paging.
//
// Model: the buffer is the raw pinyin stream (no separators). Candidates
// are segmentations of the whole stream into dictionary words/characters
// (dynamic programming over the trailing syllable ambiguity), ranked by:
//   1. longer matched words first (fewer segments),
//   2. top-ranked word match,
//   3. declaration (frequency) order of the segments.
// The first candidate is always the best whole-sentence decode, so
// typing "woaishanghaideshi" continuously yields
// "我爱上海的市" and Space commits it in one keystroke.
//
// While the last syllable is still incomplete (e.g. buffer ends in
// "de" from "woaishanghaide"), no exact tiling exists: the complete
// prefix decodes fully and the leftover letters ride along as
// first-candidate prefix suggestions, so the candidate bar never goes
// empty mid-syllable.
//
// Ordering contract: Space/Enter commit candidate 0. Backspace edits
// the buffer before touching committed text. Cancel drops the buffer.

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
