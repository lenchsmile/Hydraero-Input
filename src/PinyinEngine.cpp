#include "PinyinEngine.h"

#include "PinyinData.h"

#include <QPair>
#include <QVector>
#include <algorithm>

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
    QVector<QPair<QString, QString>> hits;
    for (const auto& [py, word] : PinyinData::entries()) {
        if (py.startsWith(buffer)) {
            hits.append({py, word});
        }
    }
    // Stable: exact matches first, declaration (frequency) order within.
    std::stable_sort(hits.begin(), hits.end(), [&buffer](const auto& a, const auto& b) {
        const bool aExact = (a.first == buffer);
        const bool bExact = (b.first == buffer);
        if (aExact != bExact) {
            return aExact;
        }
        return false;
    });
    for (const auto& [py, word] : hits) {
        Q_UNUSED(py)
        if (!out.contains(word)) {
            out.append(word);
        }
    }
    return out;
}

void PinyinEngine::refresh() {
    m_candidates = candidatesFor(m_buffer);
    m_page = qBound(0, m_page, pageCount() - 1);
}
