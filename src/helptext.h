// Silk - the text of Help > Using Silk: the English pages in helptext.cpp,
// a translation of them per language in helptext_<language>.cpp. All in one
// place, so they can be updated together with the features they describe.
#pragma once

#include <string>
#include <vector>

namespace silk {

// One page of Help > Using Silk.
struct HelpTopic {
    const char* title;   // shown in the index
    const char* html;    // simple HTML for wxHtmlWindow (headings, lists, tables)
};

// All help topics, in the order of the index, in a language ("pt", or
// "pt_PT": only the language counts); English when there is no translation.
// Every translation has the same topics, in the same order, as English.
const std::vector<HelpTopic>& helpTopics(const std::string& language = "");

// The translations, one per file.
const std::vector<HelpTopic>& helpTopicsDe();
const std::vector<HelpTopic>& helpTopicsEs();
const std::vector<HelpTopic>& helpTopicsFr();
const std::vector<HelpTopic>& helpTopicsIt();
const std::vector<HelpTopic>& helpTopicsPt();

} // namespace silk
