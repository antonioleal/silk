// Silk - merging a configuration file with its .new version (see merge.h).
#include "merge.h"
#include "i18n.h"
#include "common.h"

#include <fstream>
#include <sstream>

namespace silk {

std::vector<MergeBlock> parseTaggedDiff(const std::vector<std::string>& lines) {
    std::vector<MergeBlock> blocks;
    for (const auto& l : lines) {
        if (l.empty()) continue;   // every real line has its marker
        char tag = l[0];
        std::string text = l.substr(1);
        bool isChange = tag == '-' || tag == '+';
        if (tag != ' ' && !isChange) continue;
        if (blocks.empty() || blocks.back().change != isChange) {
            blocks.emplace_back();
            blocks.back().change = isChange;
        }
        MergeBlock& b = blocks.back();
        if (tag == ' ') b.same.push_back(text);
        else if (tag == '-') b.mine.push_back(text);
        else b.theirs.push_back(text);
    }
    return blocks;
}

bool readFile(const std::string& path, std::string& text) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::stringstream ss;
    ss << in.rdbuf();
    text = ss.str();
    return true;
}

bool diffForMerge(const std::string& mine, const std::string& theirs, std::vector<MergeBlock>& blocks,
                  std::string& err) {
    std::string a, b;
    if (!readFile(mine, a)) {
        err = fmt(tr("%s cannot be read as your user"), mine);
        return false;
    }
    if (!readFile(theirs, b)) {
        err = fmt(tr("%s cannot be read as your user"), theirs);
        return false;
    }
    return diffTextsForMerge(a, b, blocks, err);
}

bool diffTextsForMerge(const std::string& mineText, const std::string& theirsText,
                       std::vector<MergeBlock>& blocks, std::string& err) {
    // Compare copies that always end with a newline: otherwise diff treats a
    // last line without one as different from the same line with one.
    auto withNewline = [](std::string text) {
        if (!text.empty() && text.back() != '\n') text += '\n';
        return text;
    };
    TempFile mine("silk-merge", withNewline(mineText)), theirs("silk-merge", withNewline(theirsText));
    if (!mine.ok() || !theirs.ok()) {
        err = tr("cannot create a temporary file");
        return false;
    }
    // %l is the line without its newline; the newline is added explicitly.
    std::vector<std::string> out;
    int code = runAndCapture({"/usr/bin/diff", "--unchanged-line-format= %l\n", "--old-line-format=-%l\n",
                              "--new-line-format=+%l\n", mine.path(), theirs.path()},
                             out);
    if (code > 1) {   // 0 same, 1 different, 2 trouble
        err = tr("diff failed");
        for (const auto& l : out) err += ": " + l;
        return false;
    }
    blocks = parseTaggedDiff(out);
    return true;
}

Pick defaultPick(const MergeBlock& b) { return b.mine.empty() ? Pick::New : Pick::Mine; }

std::string mergeText(const std::vector<MergeBlock>& blocks, const std::vector<Pick>& picks) {
    std::string out;
    size_t change = 0;
    auto add = [&out](const std::vector<std::string>& lines) {
        for (const auto& l : lines) out += l + "\n";
    };
    for (const auto& b : blocks) {
        if (!b.change) {
            add(b.same);
            continue;
        }
        Pick p = change < picks.size() ? picks[change] : defaultPick(b);
        ++change;
        if (p == Pick::Mine || p == Pick::Both) add(b.mine);
        if (p == Pick::New || p == Pick::Both) add(b.theirs);
    }
    return out;
}

} // namespace silk
