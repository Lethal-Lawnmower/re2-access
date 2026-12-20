// SPDX-License-Identifier: GPL-3.0-only
// A document or a page of help, gone through line by line as in MK11 Access: right stick down and up for the next and
// the previous line, its click for all of it. No game and no Windows in here, so it can be tested alone.
#pragma once
#include <string>
#include <vector>

namespace re2a {

// The lines of a text as the game stores it. The game breaks lines to fit the page; only breaks that mean something
// count here: an empty line, one that ends early, one before a button. Long lines are cut into sentences.
std::vector<std::string> text_lines(const std::string& raw);

class LineReader {
public:
    // The same lines again change nothing. Others begin anew.
    void set(std::vector<std::string> lines);
    bool empty() const { return lines_.empty(); }
    size_t count() const { return lines_.size(); }
    std::string move(int step);  // "Lion statue: lion, branch, eagle. 2 of 4". Stays on the first and the last line
    std::string all() const;

private:
    std::vector<std::string> lines_;
    int at_ = -1;
};

}  // namespace re2a
