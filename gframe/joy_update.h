// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <array>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <vector>

namespace joypro {
using Bytes = std::vector<unsigned char>;
using Version = std::array<unsigned, 3>;
inline Version parseVersion(const std::string& tag) {
	Version result{};
	if(tag.empty() || tag[0] != 'v')
		return {};
	auto* pos = tag.data() + 1;
	const auto* end = tag.data() + tag.size();
	for(int i = 0; i < 3; ++i) {
		const auto part = std::from_chars(pos, end, result[i]);
		if(part.ec != std::errc{} || (part.ptr - pos > 1 && *pos == '0'))
			return {};
		pos = part.ptr;
		if(i < 2 && (pos == end || *pos++ != '.'))
			return {};
	}
	return pos == end ? result : Version{};
}

namespace fs = std::filesystem;
#ifdef _WIN32
inline constexpr auto appName = "JoyPro.exe";
inline constexpr auto packageName = "JoyPro-Windows-x86.jpu";
#elif defined(__linux__)
inline constexpr auto appName = "JoyPro";
inline constexpr auto packageName = "JoyPro-Linux-x86_64.jpu";
#else
inline constexpr auto appName = "JoyPro.app";
inline constexpr auto packageName = "JoyPro-macOS-arm64.jpu";
#endif

// JPU1 is a bounded sequence of fixed-scope records, not an arbitrary ZIP.
// Only the executable, bundle metadata and original JoyPro textures can change.
inline bool unpack(const Bytes& data, const fs::path& out) {
	size_t offset = 0;
	auto line = [&]() -> std::string {
		const size_t start = offset;
		while(offset < data.size() && offset - start < 128) {
			if(data[offset++] == '\n')
				return std::string(reinterpret_cast<const char*>(data.data() + start), offset - start - 1);
		}
		return {};
	};
	if(line() != "JPU1")
		return false;
	std::set<std::string> required{
#if defined(_WIN32) || defined(__linux__)
		appName,
#else
		"JoyPro.app/Contents/MacOS/JoyPro", "JoyPro.app/Contents/Info.plist",
		"JoyPro.app/Contents/Resources/joypro.icns", "JoyPro.app/Contents/_CodeSignature/CodeResources",
#endif
		"textures/joypro/mat-A.jpg", "textures/joypro/mat-B.jpg", "textures/joypro/marks.png",
		"textures/joypro/zones.png", "textures/joypro/home-A.png", "textures/joypro/home-B.png"
	};
	unsigned entries = 0;
	while(offset < data.size()) {
		if(++entries > 128)
			return false;
		const auto name = line();
		const auto size = line();
		size_t length = 0;
		auto parsed = std::from_chars(size.data(), size.data() + size.size(), length);
		if(parsed.ec != std::errc{} || parsed.ptr != size.data() + size.size() || !length || length > data.size() - offset)
			return false;
		if(!required.erase(name)) {
			const std::string prefix = "textures/joypro/";
			if(name.compare(0, prefix.size(), prefix) != 0)
				return false;
			const auto leaf = name.substr(prefix.size());
			if(leaf.empty() || leaf[0] == '.' || leaf.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.") != std::string::npos
				|| (fs::path(leaf).extension() != ".png" && fs::path(leaf).extension() != ".jpg"))
				return false;
		}
		auto file = out / name;
		fs::create_directories(file.parent_path());
		if(fs::exists(file) || fs::is_symlink(file))
			return false;
		std::ofstream stream(file, std::ios::binary);
		stream.write(reinterpret_cast<const char*>(data.data() + offset), length);
		stream.close();
		if(!stream)
			return false;
		offset += length;
	}
	if(!required.empty())
		return false;
#ifdef __linux__
	fs::permissions(out / appName, fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec, fs::perm_options::add);
#elif !defined(_WIN32)
	fs::permissions(out / "JoyPro.app/Contents/MacOS/JoyPro", fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec, fs::perm_options::add);
#endif
	return true;
}

// Staging and backup are siblings on the same filesystem. Never touch the
// user's config, decks, scripts, databases, repositories, pictures or replays.
inline bool install(const Bytes& data, const fs::path& root) {
	const auto app = root / appName;
	const auto art = root / "textures/joypro";
	const auto stage = root / ".joypro-staging";
	if(fs::is_symlink(root / "textures") || fs::is_symlink(art) || fs::is_symlink(app)
		|| !fs::exists(app) || !fs::is_directory(art) || !fs::create_directory(stage))
		return false;
	if(!unpack(data, stage)) {
		fs::remove_all(stage);
		return false;
	}
	const auto backup = root / ".joypro-previous";
	if(fs::exists(backup)) {
		if(fs::is_symlink(backup) || !fs::is_regular_file(backup / "joypro-backup.txt"))
			return false;
		fs::remove_all(backup);
	}
	fs::create_directory(backup);
	std::ofstream(backup / "joypro-backup.txt") << "JoyPro rollback: client and textures/joypro\n";
	std::error_code ec;
	fs::rename(art, backup / "art", ec);
	if(ec) return false;
	fs::rename(app, backup / "client", ec);
	if(!ec) {
		fs::rename(stage / "textures/joypro", art, ec);
		if(!ec) {
			fs::rename(stage / appName, app, ec);
			if(!ec) {
				fs::remove_all(stage);
				return true;
			}
			fs::rename(art, stage / "textures/joypro");
		}
		fs::rename(backup / "client", app);
	}
	fs::rename(backup / "art", art);
	fs::remove_all(stage);
	return false;
}
}
