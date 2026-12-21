#pragma once

#include "Utils.hpp"

// addition: only a complete "<label> <digits>" name contributes. Compare
// decimal strings so even a long player-entered number cannot wrap around.
class NumberedName {
  std::string label, alias, highest = "0";

public:
  explicit NumberedName(const std::string &base, const std::string &other = "")
      : label(Utils::string_to_lower(base)), alias(Utils::string_to_lower(other)) {}

  void include(const std::string &name) {
    const auto end = name.find_last_not_of(" \t");
    if (end == std::string::npos) return;
    const auto space = name.find_last_not_of("0123456789", end);
    if (space == std::string::npos || space == end || (name[space] != ' ' && name[space] != '\t')) return;
    const auto last = name.find_last_not_of(" \t", space);
    if (last == std::string::npos) return;
    const auto first = name.find_first_not_of(" \t");
    const auto prefix = Utils::string_to_lower(name.substr(first, last - first + 1));
    if (prefix != label && prefix != alias) return;
    auto digit = space + 1;
    while (digit < end && name[digit] == '0') ++digit;
    const auto number = name.substr(digit, end - digit + 1);
    if (number.size() > highest.size() || (number.size() == highest.size() && number > highest))
      highest = number;
  }

  std::string next() const {
    auto number = highest;
    for (auto it = number.rbegin(); it != number.rend(); ++it) {
      if (*it != '9') {
        ++*it;
        return number;
      }
      *it = '0';
    }
    return "1" + number;
  }
};
