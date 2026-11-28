// Silk - the text of Help > Using Silk. All of it is in helptext.cpp, in
// one place, so it can be updated together with the features it describes.
#pragma once

#include <vector>

namespace silk {

// One page of Help > Using Silk.
struct HelpTopic {
    const char* title;   // shown in the index
    const char* html;    // simple HTML for wxHtmlWindow (headings, lists, tables)
};

// All help topics, in the order of the index.
const std::vector<HelpTopic>& helpTopics();

} // namespace silk
