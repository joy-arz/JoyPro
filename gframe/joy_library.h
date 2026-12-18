// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <filesystem>
#include <string>

namespace joypro {
namespace fs = std::filesystem;
// Public Project Ignis path used by EDOPro's Nix package. Keep both
// download paths on one source, with an optional local configuration override.
inline constexpr auto ignisPictures = "https://pics.projectignis.org:2096/pics/{}.jpg";
inline bool validSource(const std::string& value) {
	const auto token = value.find("{}");
	const auto hostEnd = value.find('/', 8);
	return value.size() <= 2048 && value.compare(0, 8, "https://") == 0 &&
		hostEnd != std::string::npos && hostEnd > 8 &&
		value.find_first_of("@ \r\n\t\\") == std::string::npos &&
		token != std::string::npos && token > hostEnd &&
		value.find_first_of("{}") == token && value.find_first_of("{}", token + 2) == std::string::npos;
}

inline bool hasPics(const fs::path& root) {
	std::error_code ec;
	return root.is_absolute() && fs::is_directory(root / "pics", ec);
}

struct ImportResult {
	bool valid{};
	unsigned added{}, skipped{}, failed{};
};
inline ImportResult importDecks(const fs::path& root, const fs::path& destination) {
	ImportResult result;
	std::error_code ec;
	if(!root.is_absolute() || !fs::is_directory(destination, ec))
		return result;
	fs::directory_iterator it(root / "deck", ec);
	if(ec)
		return result;
	result.valid = true;
	for(; it != fs::directory_iterator(); it.increment(ec)) {
		const auto& file = *it;
		const auto extension = file.path().extension();
		if(extension != ".ydk" && extension != ".YDK")
			continue;
		if(file.is_symlink(ec) || !file.is_regular_file(ec)) {
			++result.skipped;
			continue;
		}
		const auto out = destination / file.path().filename();
		if(fs::exists(out, ec) || fs::is_symlink(out, ec))
			++result.skipped;
		else if(fs::copy_file(file.path(), out, fs::copy_options::skip_existing, ec))
			++result.added;
		else if(ec)
			++result.failed;
		else
			++result.skipped;
	}
	if(ec)
		++result.failed;
	return result;
}
}
