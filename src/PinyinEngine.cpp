#include "PinyinEngine.h"

#include "PinyinData.h"

#include <QHash>
#include <QPair>
#include <QVector>
#include <algorithm>
#include <limits>

namespace {

// One dictionary entry plus its declaration-order rank (frequency band).
struct DictEntry {
    QString pinyin;
    QString word;
    int rank = 0;
};

// Indexed lexicon for whole-sentence decoding:
//   - byPinyin: exact pinyin -> entries (rank order preserved);
//   - syllables: every distinct pinyin that is also a single-character
//     reading, used to tile the buffer into syllables.
struct Lexicon {
    QHash<QString, QVector<DictEntry>> byPinyin;
    QVector<QString> syllables;
    int maxPinyinLen = 0;

    Lexicon() {
        const auto& entries = PinyinData::entries();
        int rank = 0;
        for (const auto& [pinyin, word] : entries) {
            byPinyin[pinyin].append({pinyin, word, rank});
            maxPinyinLen = qMax(maxPinyinLen, pinyin.size());
            ++rank;
        }
        for (auto it = byPinyin.constBegin(); it != byPinyin.constEnd(); ++it) {
            for (const DictEntry& e : it.value()) {
                if (e.word.size() == 1) {
                    syllables.append(it.key());
                    break;
                }
            }
        }
        std::sort(syllables.begin(), syllables.end(),
                  [](const QString& a, const QString& b) { return a.size() > b.size(); });
    }
};

const Lexicon& lexicon() {
    static const Lexicon kLexicon;
    return kLexicon;
}

// Decode score for one candidate: fewer segments and earlier-ranked
// segments win. Segment penalty dominates: a 2-word decode always beats
// a 3-word decode regardless of ranks.
struct Scored {
    QString text;
    int segments = 0;
    int rankSum = 0;
    int consumed = 0; // buffer letters covered (== buffer size for exact tiles)
};

bool lessScored(const Scored& a, const Scored& b) {
    if (a.segments != b.segments) {
        return a.segments < b.segments;
    }
    if (a.rankSum != b.rankSum) {
        return a.rankSum < b.rankSum;
    }
    return a.text < b.text;
}

// Top-K whole-buffer decodes via DP over buffer positions.
// dp[pos] holds the best K decodes covering buffer[0..pos). Transitions
// extend by every dictionary entry whose pinyin equals buffer[pos..pos+len).
// Only exact dictionary pinyin may extend; incomplete trailing syllables
// are handled by the caller (see PinyinEngine::candidatesFor).
void decodeExact(const QString& buffer, int keep, QVector<Scored>& out) {
    const Lexicon& lex = lexicon();
    const int n = buffer.size();
    QVector<QVector<Scored>> dp(n + 1);
    dp[0].append({QString(), 0, 0, 0});
    for (int pos = 0; pos < n; ++pos) {
        if (dp[pos].isEmpty()) {
            continue;
        }
        const int maxLen = qMin(lex.maxPinyinLen, n - pos);
        for (int len = 1; len <= maxLen; ++len) {
            const QString piece = buffer.mid(pos, len);
            const auto it = lex.byPinyin.constFind(piece);
            if (it == lex.byPinyin.constEnd()) {
                continue;
            }
            QVector<Scored>& dest = dp[pos + len];
            for (const Scored& base : dp[pos]) {
                for (const DictEntry& e : it.value()) {
                    dest.append({base.text + e.word, base.segments + 1,
                                 base.rankSum + e.rank, pos + len});
                }
            }
            std::sort(dest.begin(), dest.end(), lessScored);
            if (dest.size() > keep) {
                dest.resize(keep);
            }
        }
    }
    out = dp[n];
    std::sort(out.begin(), out.end(), lessScored);
}

// All buffer positions reachable by tiling with valid syllables
// (single-character pinyins). Used to find the longest exactly-decodable
// prefix when the trailing syllable is incomplete.
QVector<int> syllableReach(const QString& buffer) {
    const Lexicon& lex = lexicon();
    const int n = buffer.size();
    QVector<char> reach(n + 1, 0);
    reach[0] = 1;
    for (int pos = 0; pos <= n; ++pos) {
        if (!reach[pos]) {
            continue;
        }
        for (const QString& syl : lex.syllables) {
            const int len = syl.size();
            if (pos + len <= n && buffer.mid(pos, len) == syl) {
                reach[pos + len] = 1;
            }
        }
    }
    QVector<int> positions;
    for (int pos = 0; pos <= n; ++pos) {
        if (reach[pos]) {
            positions.append(pos);
        }
    }
    return positions;
}

void appendUnique(QStringList& out, const QString& text) {
    if (!text.isEmpty() && !out.contains(text)) {
        out.append(text);
    }
}

} // namespace

QStringList PinyinEngine::appendLetter(QChar ch) {
    m_buffer += ch.toLower();
    m_page = 0;
    refresh();
    return m_candidates;
}

bool PinyinEngine::backspace() {
    if (m_buffer.isEmpty()) {
        return false;
    }
    m_buffer.chop(1);
    m_page = 0;
    refresh();
    return true;
}

int PinyinEngine::pageCount() const {
    if (m_candidates.isEmpty()) {
        return 1;
    }
    return (m_candidates.size() + candidatesPerPage() - 1) / candidatesPerPage();
}

QStringList PinyinEngine::pageCandidates() const {
    const int start = m_page * candidatesPerPage();
    const int end = qMin(m_candidates.size(), start + candidatesPerPage());
    QStringList out;
    for (int i = start; i < end; ++i) {
        out.append(m_candidates.at(i));
    }
    return out;
}

void PinyinEngine::nextPage() {
    const int pages = pageCount();
    if (pages > 1) {
        m_page = (m_page + 1) % pages;
    }
}

void PinyinEngine::prevPage() {
    const int pages = pageCount();
    if (pages > 1) {
        m_page = (m_page - 1 + pages) % pages;
    }
}

QString PinyinEngine::commitText(int index) const {
    if (index >= 0 && index < m_candidates.size()) {
        return m_candidates.at(index);
    }
    if (!m_candidates.isEmpty()) {
        return m_candidates.constFirst();
    }
    return m_buffer;
}

void PinyinEngine::reset() {
    m_buffer.clear();
    m_candidates.clear();
    m_page = 0;
}

QStringList PinyinEngine::candidatesFor(const QString& buffer) const {
    QStringList out;
    if (buffer.isEmpty()) {
        return out;
    }
    const Lexicon& lex = lexicon();
    constexpr int kKeep = 32;

    // 1) Exact whole-buffer decodes: best first.
    QVector<Scored> exact;
    decodeExact(buffer, kKeep, exact);
    for (const Scored& s : exact) {
        appendUnique(out, s.text);
    }
    if (!exact.isEmpty()) {
        return out;
    }

    // 2) Trailing syllable incomplete: decode the longest exactly
    //    decodable prefix, then extend with prefix suggestions from the
    //    leftover letters so the bar (and the in-field preview) never
    //    goes empty mid-syllable.
    const int n = buffer.size();
    int cut = 0;
    for (const int pos : syllableReach(buffer)) {
        if (pos > cut && pos < n) {
            cut = pos;
        }
    }
    QVector<Scored> prefix;
    if (cut > 0) {
        decodeExact(buffer.left(cut), kKeep, prefix);
    }
    const QString tail = buffer.mid(cut);

    // Prefix suggestions for the leftover tail, in rank order.
    QVector<DictEntry> tailHits;
    for (auto it = lex.byPinyin.constBegin(); it != lex.byPinyin.constEnd(); ++it) {
        if (!it.key().startsWith(tail)) {
            continue;
        }
        for (const DictEntry& e : it.value()) {
            tailHits.append(e);
        }
    }
    std::sort(tailHits.begin(), tailHits.end(),
              [](const DictEntry& a, const DictEntry& b) { return a.rank < b.rank; });

    if (prefix.isEmpty()) {
        // No decodable prefix at all: plain prefix suggestions, as before.
        for (const DictEntry& e : tailHits) {
            appendUnique(out, e.word);
        }
        return out;
    }
    for (const Scored& p : prefix) {
        for (const DictEntry& e : tailHits) {
            const QString combined = p.text + e.word;
            // Keep the suggestion list focused: at most the top few
            // completions per decodable prefix.
            appendUnique(out, combined);
            if (out.size() >= kKeep) {
                break;
            }
        }
        if (out.size() >= kKeep) {
            break;
        }
    }
    return out;
}

void PinyinEngine::refresh() {
    m_candidates = candidatesFor(m_buffer);
    m_page = qBound(0, m_page, pageCount() - 1);
}
