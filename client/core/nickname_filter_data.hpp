#pragma once

#include <string_view>

namespace florr::client::core::detail {

// The packaged banned_words.txt resource, including its final newline.
inline constexpr std::string_view nickname_filter_source =
    "assholes?\n"
    "bitch(es)?\n"
    "cocks?\n"
    "cum(m*ing)?\n"
    "cunts?\n"
    "dicks?\n"
    "dumb?ass\n"
    "fag(g?[eo]t)?\n"
    "fu+c?k+(ing|er)?\n"
    "gays?\n"
    "hentai\n"
    "hitler\n"
    "hornex\n"
    "kys\n"
    "n(i|1|l)gg?(a|e|3)?r?s?\n"
    "niglets?\n"
    "negros?\n"
    "nipples?\n"
    "penis\n"
    "pussy\n"
    "rap(e|ist)\n"
    "retard(ed)?s?\n"
    "rimjob\n"
    "sexy?\n"
    "shit\n"
    "sluts?\n"
    "stfu\n"
    "tits\n"
    "vaginas?\n"
    "vibrators?\n"
    "whores?\n"
    "zorr\n"
    "\xe5\x8d\x8d+\n"
    "\xe5\x8d\x90+\n";

static_assert(nickname_filter_source.size() == 290);

}  // namespace florr::client::core::detail
