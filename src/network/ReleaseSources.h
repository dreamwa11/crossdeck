#pragma once

// Where the update check asks for the latest release, in the order it asks.
//
// A pure header, so host-tests/devreport can pin the URL.

// FORK CHANGE (CrossDeck): updates come from this repository's own releases
// only. CrossPlay asks its own site first and then its GitHub releases; either
// would offer official CrossPlay, which has no Scoundrel, Lobo, Severance,
// Joker Jailbreak or CrossDeck theme, and installing it would quietly remove
// them.

namespace release_sources {

constexpr const char* const kUrls[] = {
    "https://api.github.com/repos/dreamwa11/crossdeck/releases/latest",
};
constexpr int kCount = static_cast<int>(sizeof(kUrls) / sizeof(kUrls[0]));

}  // namespace release_sources
