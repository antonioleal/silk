// Silk - merging a configuration file with its .new version, change by
// change. The changes come from GNU diff's line formats (every line marked
// as unchanged, only in mine, or only in the new file). Plain C++.
#pragma once

#include <string>
#include <vector>

namespace silk {

// A run of unchanged lines, or one change: lines only in my file and/or only
// in the new file.
struct MergeBlock {
    bool change = false;
    std::vector<std::string> same;     // unchanged lines (change == false)
    std::vector<std::string> mine;     // change: lines only in my file
    std::vector<std::string> theirs;   // change: lines only in the new file
};

enum class Pick { Mine, New, Both };   // Both: my lines, then the new ones

// Lines of "diff --unchanged-line-format=' %l\n' --old-line-format='-%l\n'
// --new-line-format='+%l\n' mine new" -> blocks in file order.
std::vector<MergeBlock> parseTaggedDiff(const std::vector<std::string>& lines);

// Runs diff (as the current user) on the two files. Returns false and sets
// err when it cannot (e.g. a file is not readable).
bool diffForMerge(const std::string& mine, const std::string& theirs, std::vector<MergeBlock>& blocks,
                  std::string& err);

// The same for contents already read (e.g. by the root helper). The texts
// go to private temporary files (mode 0600) that are removed right after.
bool diffTextsForMerge(const std::string& mineText, const std::string& theirsText,
                       std::vector<MergeBlock>& blocks, std::string& err);

// Reads a whole file; false when it cannot be read.
bool readFile(const std::string& path, std::string& text);

// The default choice: lines only added by the new file (usually new options)
// are taken; anything that changes or removes my lines keeps mine.
Pick defaultPick(const MergeBlock& b);

// The merged text; picks has one entry per change block, in order.
std::string mergeText(const std::vector<MergeBlock>& blocks, const std::vector<Pick>& picks);

} // namespace silk
