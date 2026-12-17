// SPDX-License-Identifier: AGPL-3.0-or-later
#include "joy_library.h"
#include <cassert>
#include <fstream>

int main(int argc, char** argv) {
	using namespace joypro;
	assert(argc == 2);
	auto library = fs::absolute(argv[1]) / "EDOPro example";
	auto dest = library.parent_path() / "JoyPro";
	assert(fs::create_directories(library / "deck"));
	assert(fs::create_directories(library / "pics"));
	assert(fs::create_directories(dest));
	std::ofstream(library / "deck/play.ydk") << "#main\n1184620\n#extra\n!side\n";
	std::ofstream(library / "deck/existing.ydk") << "incoming";
	std::ofstream(library / "deck/no.txt") << "not a deck";
	std::ofstream(dest / "existing.ydk") << "original";
	assert(hasPics(library));
	assert(!hasPics(dest));
	assert(!importDecks(dest, dest).valid);
	auto result = importDecks(library, dest);
	assert(result.valid && result.added == 1 && result.skipped == 1 && !result.failed);
	assert(!fs::exists(dest / "no.txt"));
	assert(fs::file_size(dest / "play.ydk") == fs::file_size(library / "deck/play.ydk"));
	std::string contents;
	std::ifstream(dest / "existing.ydk") >> contents;
	assert(contents == "original");
	result = importDecks(library, dest);
	assert(result.added == 0 && result.skipped == 2 && !result.failed);
	assert(validSource("https://example.org/pics/{}.jpg"));
	for(auto s : {"https://example.org", "file:///pics/{}", "https://example.org/{}{}", "https://example.org/{:s}", "https://user@example.org/{}"})
		assert(!validSource(s));
}
