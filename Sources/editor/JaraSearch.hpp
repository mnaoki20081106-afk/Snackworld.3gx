// C++ / JaraSearch.hpp / CTRPF 3gx / Snack World — list picker with search + replaceable text input
#pragma once

#include <3ds/types.h>
#include <functional>
#include <string>
#include <vector>

namespace sw {

// Text input used by search. Default = CTRPF Keyboard string input.
// Replace with your own keyboard: SetTextInput(MyKeyboard);
using TextInputFn = bool (*)(const std::string &title, std::string &out);
void SetTextInput(TextInputFn fn);
bool InputText(const std::string &title, std::string &out);

// Normalises for matching: ASCII lower-case, full-width ASCII -> ASCII, katakana -> hiragana,
// spaces (half/full) removed. Ruby markup is already stripped by the table generator.
std::string FoldForSearch(const std::string &utf8);

struct PickItem {
    std::string label;      // shown in the list
    std::string haystack;   // extra text searched besides the label (id, category, yomi ...)
};

// Shows `items` with a "[検索]" row at the top. Returns the chosen index into `items`, or -1.
// Search filters by every whitespace-separated word (AND), over label + haystack.
int PickWithSearch(const std::string &title, const std::vector<PickItem> &items);

// Same, without building every row up front: label(i) / haystack(i) are asked for when needed, and the list
// is shown kPickPage rows at a time (前のページ / 次のページ rows), so big tables fit in the plugin heap.
constexpr int kPickPage = 60;
int PickWithSearch(const std::string &title, size_t count, const std::function<std::string(size_t)> &label,
                   const std::function<std::string(size_t)> &haystack);

} // namespace sw
