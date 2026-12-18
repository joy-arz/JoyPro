// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <atomic>
#include <future>
#include <string>
#include <vector>

namespace ygo { class Game; }
namespace joypro {
struct Maintenance {
	void startCheck(bool automatic);
	void toggleArt(ygo::Game& game);
	void refresh(ygo::Game& game);
	void finish(bool apply);
	~Maintenance();
private:
	std::atomic<bool> stopArt{}, stopUpdate{};
	std::atomic<unsigned> scanned{}, saved{}, missed{};
	unsigned total{}, lastShown{};
	std::future<void> art;
	std::future<std::wstring> check;
	std::vector<unsigned char> update;
	std::wstring status{L"Not checked yet."};
};
}
