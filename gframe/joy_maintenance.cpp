// SPDX-License-Identifier: AGPL-3.0-or-later
#include "game_config.h"
#include <irrlicht.h>
#include "game.h"
#include "cli_args.h"
#include "joy_library.h"
#include "joy_update.h"
#include "repo_manager.h"
#include "data_manager.h"
#include "logging.h"
#include "curl.h"
#include <openssl/evp.h>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <chrono>
#include <thread>

#ifndef JOYPRO_VERSION
#define JOYPRO_VERSION "v0.1.0"
#endif

namespace joypro {
namespace {
using namespace std::chrono_literals;
using namespace ygo;
using Json = nlohmann::json;
const std::string repo = "joy-arz/JoyPro";

struct Fetch {
	std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl{curl_easy_init(), curl_easy_cleanup};
	Bytes bytes;
	size_t limit{};
	static size_t write(char* data, size_t count, size_t n, void* context) {
		auto& request = *static_cast<Fetch*>(context);
		size_t length = n * count;
		if(length > request.limit - request.bytes.size()) return 0;
		try { request.bytes.insert(request.bytes.end(), data, data + length); }
		catch(...) { return 0; }
		return length;
	}
	static int cancel(void* context, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
		return static_cast<std::atomic<bool>*>(context)->load() ? 1 : 0;
	}
	explicit Fetch(std::atomic<bool>& stop) {
		if(!curl) throw std::runtime_error("Unable to initialize HTTPS");
		auto* h = curl.get();
		curl_easy_setopt(h, CURLOPT_USERAGENT, "JoyPro/" JOYPRO_VERSION);
		curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, write);
		curl_easy_setopt(h, CURLOPT_WRITEDATA, this);
		curl_easy_setopt(h, CURLOPT_NOSIGNAL, 1L);
		curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT, 8L);
		curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 1L);
		curl_easy_setopt(h, CURLOPT_MAXREDIRS, 4L);
		curl_easy_setopt(h, CURLOPT_PROTOCOLS_STR, "https");
		curl_easy_setopt(h, CURLOPT_REDIR_PROTOCOLS_STR, "https");
		curl_easy_setopt(h, CURLOPT_FAILONERROR, 1L);
		curl_easy_setopt(h, CURLOPT_NOPROGRESS, 0L);
		curl_easy_setopt(h, CURLOPT_XFERINFOFUNCTION, cancel);
		curl_easy_setopt(h, CURLOPT_XFERINFODATA, &stop);
		const auto& cert = gGameConfig->ssl_certificate_path;
		if(!cert.empty() && Utils::FileExists(Utils::ToPathString(cert)))
			curl_easy_setopt(h, CURLOPT_CAINFO, cert.c_str());
	}
	long get(const std::string& url, size_t maxBytes, long seconds) {
		bytes.clear();
		limit = maxBytes;
		curl_easy_setopt(curl.get(), CURLOPT_URL, url.c_str());
		curl_easy_setopt(curl.get(), CURLOPT_TIMEOUT, seconds);
		const auto result = curl_easy_perform(curl.get());
		long http = 0;
		curl_easy_getinfo(curl.get(), CURLINFO_RESPONSE_CODE, &http);
		return result == CURLE_OK || http >= 400 ? http : 0;
	}
};

std::string digest(const Bytes& data) {
	unsigned char bytes[EVP_MAX_MD_SIZE];
	unsigned len = 0;
	if(!EVP_Digest(data.data(), data.size(), bytes, &len, EVP_sha256(), nullptr))
		throw std::runtime_error("SHA-256 unavailable");
	std::string value = "sha256:";
	for(unsigned i = 0; i < len; ++i)
		value += epro::format("{:02x}", bytes[i]);
	return value;
}

bool cacheImage(const Bytes& image, const std::string& code) {
	if(image.size() < 32)
		return false;
	const bool png = !memcmp(image.data(), "\x89PNG\r\n\x1a\n", 8);
	if(!png && memcmp(image.data(), "\xff\xd8\xff", 3))
		return false;
	const auto path = fs::path("pics") / (code + (png ? ".png" : ".jpg"));
	const auto temp = fs::path("pics/temp") / ("joy-" + code + ".part");
	if(fs::is_symlink(temp) || fs::exists(path) || fs::is_symlink(path))
		return false;
	std::ofstream out(temp, std::ios::binary);
	out.write(reinterpret_cast<const char*>(image.data()), image.size());
	out.close();
	std::error_code ec;
	if(out) fs::create_hard_link(temp, path, ec);
	if(out && ec && !fs::exists(path))
		fs::copy_file(temp, path, fs::copy_options::skip_existing, ec);
	fs::remove(temp);
	return out && !ec;
}
}

void Maintenance::toggleArt(Game& game) {
	auto& view = game.gSettings;
	if(art.valid()) {
		stopArt = true;
		view.downloadArt->setEnabled(false);
		return;
	}
	if(gRepoManager->GetUpdatingReposNumber() || gDataManager->cards.empty()) {
		view.artStatus->setText(L"Wait for the card repositories to finish, then try again.");
		return;
	}
	const auto url = Utils::ToUTF8IfNeeded(view.pictureURL->getText());
	if(!url.empty() && !validSource(url)) {
		view.artStatus->setText(L"Use a trusted HTTPS URL with a single {} for the card ID.");
		return;
	}
	// Take a snapshot before starting the worker. Never inspect a live hand
	// or retain a pointer into a database across a resource reload.
	std::vector<uint32_t> ids;
	for(const auto& item : gDataManager->cards)
		if(item.first) ids.push_back(item.first);
	std::sort(ids.begin(), ids.end());
	auto folders = game.pic_dirs;
	const auto library = Utils::ToPathString(view.libraryRoot->getText());
	if(!library.empty() && hasPics(library))
		folders.push_back(Utils::NormalizePath(library) + EPRO_TEXT("pics/"));
	total = static_cast<unsigned>(ids.size());
	scanned = saved = missed = lastShown = 0;
	stopArt = false;
	view.downloadArt->setText(L"Cancel");
	view.artStatus->setText(L"Checking local images…");
	art = std::async(std::launch::async, [this, ids = std::move(ids), folders = std::move(folders), url] {
		std::set<uint32_t> existing;
		for(const auto& folder : folders) {
			if(folder == EPRO_TEXT("archives")) continue;
			std::error_code ec;
			for(fs::directory_iterator it(folder, ec); it != fs::directory_iterator(); it.increment(ec)) {
				if(stopArt) return;
				const auto& path = it->path();
				if(!it->is_regular_file(ec) || (path.extension() != ".jpg" && path.extension() != ".png")) continue;
				const auto name = path.stem().u8string();
				uint32_t code{};
				const auto parsed = std::from_chars(name.data(), name.data() + name.size(), code);
				if(parsed.ec == std::errc{} && parsed.ptr == name.data() + name.size() && it->file_size(ec) > 0)
					existing.insert(code);
			}
		}
		Fetch request(stopArt);
		unsigned failures = 0;
		for(auto code : ids) {
			if(stopArt) break;
			if(existing.count(code)) {
				++scanned;
				continue;
			}
			if(url.empty()) {
				++missed;
				++scanned;
				continue;
			}
			const auto name = std::to_string(code);
			auto source = url;
			source.replace(source.find("{}"), 2, name);
			const long http = request.get(source, 12 * 1024 * 1024, 25);
			if(stopArt) break;
			if(http == 200 && cacheImage(request.bytes, name)) {
				++saved;
				failures = 0;
			} else {
				++missed;
				if(http != 404) ++failures;
			}
			++scanned;
			if(http == 429 || http == 403 || http == 401 || failures >= 5)
				break;
			std::this_thread::sleep_for(500ms);
		}
	});
}

void Maintenance::startCheck(bool automatic) {
	if(check.valid() || !update.empty()) return;
	if(automatic && (gGameConfig->noClientUpdates || cli_args[REPOS_READ_ONLY].enabled))
		return;
	stopUpdate = false;
	status = L"Checking GitHub releases…";
	check = std::async(std::launch::async, [this]() -> std::wstring {
		Fetch request(stopUpdate);
		if(request.get("https://api.github.com/repos/" + repo + "/releases?per_page=30", 2 * 1024 * 1024, 15) != 200)
			return L"GitHub unavailable. Your current build will stay in use.";
		const auto releases = Json::parse(request.bytes);
		Version best = parseVersion(JOYPRO_VERSION);
		std::string url, expected, version;
		for(const auto& release : releases) {
			const auto tag = release.at("tag_name").get<std::string>();
			if(release.at("draft").get<bool>() || parseVersion(tag) <= best) continue;
			for(const auto& asset : release.at("assets")) {
				if(asset.at("name") != packageName || !asset.contains("digest") || !asset["digest"].is_string()) continue;
				const auto path = "https://github.com/" + repo + "/releases/download/" + tag + "/" + packageName;
				if(asset.at("browser_download_url") != path) continue;
				version = tag;
				best = parseVersion(tag);
				url = path;
				expected = asset["digest"].get<std::string>();
			}
		}
		if(url.empty()) return L"No newer compatible JoyPro release.";
		if(request.get(url, 80 * 1024 * 1024, 180) != 200 || digest(request.bytes) != expected)
			return L"Download or SHA-256 verification failed. Nothing changed.";
		update = std::move(request.bytes);
		return Utils::ToUnicodeIfNeeded(version) + L" verified. Enable auto-update and quit normally to install.";
	});
}

void Maintenance::refresh(Game& game) {
	auto& view = game.gSettings;
	if(check.valid() && check.wait_for(0ms) == std::future_status::ready) {
		try { status = check.get(); }
		catch(...) { status = L"Update check failed. No changes made."; update.clear(); }
	}
	if(view.window->isVisible()) {
		view.checkJoy->setEnabled(!check.valid() && update.empty());
		if(status != view.updateStatus->getText())
			view.updateStatus->setText(status.c_str());
	}
	if(!art.valid()) return;
	const bool done = art.wait_for(0ms) == std::future_status::ready;
	const unsigned n = scanned;
	if(!done && lastShown == n) return;
	lastShown = n;
	if(done) {
		view.downloadArt->setText(L"Download art");
		view.downloadArt->setEnabled(true);
		try { art.get(); }
		catch(...) { view.artStatus->setText(L"Art scan failed. Check source and folder permissions."); return; }
	}
	const auto label = !done ? L"Checking" : stopArt ? L"Cancelled" : n == total ? L"Done" : L"Source stopped";
	view.artStatus->setText(epro::format(L"{} {}/{} · {} saved · {} missing\n{}", label, n, total, saved.load(), missed.load(),
		done && missed && !view.pictureURL->getText()[0] ? L"Add a picture URL to download missing images." :
		done && saved ? L"Restart to refresh cached thumbnails." : L"").data());
}

void Maintenance::finish(bool apply) {
	stopArt = stopUpdate = true;
	if(art.valid()) art.wait();
	if(check.valid()) check.wait();
	if(apply && !update.empty()) {
		try {
			if(cli_args[WORK_DIR].enabled || !install(update, fs::current_path()))
				ErrorLog("JoyPro update not applied. Check the app location and write permissions.");
		} catch(...) { ErrorLog("JoyPro update failed. Inspect .joypro-previous before retrying."); }
	}
	update.clear();
}
Maintenance::~Maintenance() { finish(false); }
}
