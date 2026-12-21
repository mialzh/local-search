#pragma once

#include "text_processor.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace local_search {

// Pass valid UTF-8 text and half-open byte ranges into that text.
// Matches are sorted internally. Move the vector to avoid a copy.
// The code point limit excludes truncation markers.
std::string MakeSnippet(
    std::string_view text,
    std::vector<Occurrence> matches,
    std::size_t max_code_points = 200);

}  // namespace local_search
