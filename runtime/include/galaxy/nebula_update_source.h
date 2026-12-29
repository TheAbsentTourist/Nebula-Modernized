// SPDX-FileCopyrightText: 2026 TheAbsentTourist
// SPDX-License-Identifier: GPL-3.0-only
// Nebula-Modernized: where the game checks for releases (not upstream keepvaibin/nebula).
#ifndef GALAXY_NEBULA_UPDATE_SOURCE_H
#define GALAXY_NEBULA_UPDATE_SOURCE_H

namespace galaxy::update::modernized {

inline constexpr const char kGitHubRepo[] = "TheAbsentTourist/Nebula-Modernized";
inline constexpr const char kReleasesApiUrl[] =
    "https://api.github.com/repos/TheAbsentTourist/Nebula-Modernized/releases?per_page=30";

[[nodiscard]] constexpr const char* releases_api_url() noexcept { return kReleasesApiUrl; }

}  // namespace galaxy::update::modernized

#endif