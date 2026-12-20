// SPDX-License-Identifier: GPL-3.0-only
#include "line_reader.h"

#include <algorithm>

#include "announcer.h"

namespace re2a {
namespace {
bool blank(char c) { return c == ' ' || c == '\t' || c == '\r'; }
bool upper(char c) { return c >= 'A' && c <= 'Z'; }
bool letter(char c) { return upper(c) || (c >= 'a' && c <= 'z'); }

size_t letters(const std::string& text) {  // as wide as on the page, about
    return static_cast<size_t>(std::count_if(text.begin(), text.end(), [](unsigned char c) { return (c & 0xC0) != 0x80; }));
}

// Is the dot at this place only that of "Mr.", "S." or "a.m."?
bool short_word(const std::string& text, size_t dot) {
    size_t from = dot;
    while (from > 0 && (letter(text[from - 1]) || text[from - 1] == '.')) --from;
    const std::string word = text.substr(from, dot - from);
    static const char* const kShort[] = {"Mr", "Mrs", "Ms", "Dr", "St", "Lt", "Sgt", "Capt", "Prof", "No", "vs", "Jr", "Sr"};
    return (word.size() == 1 && word != "I") || word.find('.') != std::string::npos || std::find(std::begin(kShort), std::end(kShort), word) != std::end(kShort);
}

void sentences(const std::string& text, std::vector<std::string>& out) {
    size_t from = 0;
    const auto take = [&](size_t end) {
        while (from < end && text[from] == ' ') ++from;
        if (end > from) out.push_back(text.substr(from, end - from));
        from = end;
    };
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] != '.' && text[i] != '!' && text[i] != '?') continue;
        if (text[i] == '.' && short_word(text, i)) continue;
        size_t end = i + 1;
        while (end < text.size() && std::string(".!?\"')").find(text[end]) != std::string::npos) ++end;
        size_t next = end;
        while (next < text.size() && text[next] == ' ') ++next;
        if (next == end || next >= text.size() || !(upper(text[next]) || static_cast<unsigned char>(text[next]) >= 0x80 || text[next] == '"' || text[next] == '\'' || text[next] == '<')) continue;
        take(end);
        i = end - 1;
    }
    take(text.size());
}
}  // namespace

std::vector<std::string> text_lines(const std::string& raw) {
    std::vector<std::string> rows(1);
    for (const char c : raw) if (c == '\n') rows.emplace_back(); else rows.back() += c;
    size_t widest = 0;
    for (std::string& row : rows) {
        while (!row.empty() && blank(row.back())) row.pop_back();
        while (!row.empty() && blank(row.front())) row.erase(row.begin());
        widest = std::max(widest, letters(plain(row)));
    }
    std::vector<std::string> out;
    std::string whole;
    for (size_t i = 0; i < rows.size(); ++i) {
        whole += (whole.empty() || rows[i].empty() ? "" : " ") + rows[i];
        bool ends = i + 1 == rows.size() || rows[i + 1].empty() || rows[i + 1].rfind("<ICON", 0) == 0 || rows[i + 1].rfind("<icon", 0) == 0;
        if (!ends) {  // the next word would have had room here: this break is meant
            const std::string next = plain(rows[i + 1]);
            ends = 4 * (letters(plain(rows[i])) + 1 + letters(next.substr(0, next.find(' ')))) < 3 * widest;
        }
        if (!ends) continue;
        sentences(whole, out);
        whole.clear();
    }
    return out;
}

void LineReader::set(std::vector<std::string> lines) {
    if (lines == lines_) return;
    lines_ = std::move(lines);
    at_ = -1;
}

std::string LineReader::move(int step) {
    if (lines_.empty()) return {};
    at_ = std::clamp(at_ + step, 0, static_cast<int>(lines_.size()) - 1);
    const std::string& line = lines_[at_];
    return line + (std::string(".!?:,").find(line.back()) != std::string::npos ? " " : ", ") + std::to_string(at_ + 1) + " of " + std::to_string(lines_.size());
}

std::string LineReader::all() const {
    std::string out;
    for (const std::string& line : lines_) out += (out.empty() ? "" : std::string(".!?:,").find(out.back()) != std::string::npos ? " " : ". ") + line;
    return out;
}
}  // namespace re2a
