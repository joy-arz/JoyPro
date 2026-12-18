// SPDX-License-Identifier: AGPL-3.0-or-later
#include "joy_update.h"
#include <cassert>
#include <iterator>

int main(int argc, char** argv) {
	using namespace joypro;
	assert(argc == 2 || argc == 3);
	assert(parseVersion("v0.10.2") > parseVersion("v0.9.9"));
	for(const auto* tag : {"v1", "v1.2.3-beta", "v2.0.1/..", "v.1.1", "v01.22.1"})
		assert(parseVersion(tag) == Version{});
	const fs::path root = argv[1];
	const auto app = root / appName;
	const auto mat = root / "textures/joypro/mat-A.jpg";
	fs::create_directories(mat.parent_path());
	std::ofstream(mat) << "old";
	std::ofstream(root / "personal.ydk") << "1234";
	std::ofstream(app) << "binary";
	for(const std::string bad : {"JPU1\n../personal.ydk\n2\nxx", "JPU1\ntextures/joypro/../hack.png\n1\nx",
		 "JPU1\ntextures/joypro/mat-A.jpg\n8\nx", "JPU1\nconfig/system.conf\n1\nx", "JPU1\nJoyPro.exe\n1\nx"}) {
		assert(!install(Bytes(bad.begin(), bad.end()), root));
		assert(fs::file_size(app) == 6 && fs::file_size(mat) == 3);
	}
	if(argc == 3) {
		std::ifstream input(argv[2], std::ios::binary);
		Bytes package(std::istreambuf_iterator<char>{input}, {});
		assert(install(package, root));
		assert(fs::file_size(root / ".joypro-previous/client") == 6);
		assert(fs::file_size(root / ".joypro-previous/art/mat-A.jpg") == 3);
		assert(fs::file_size(mat) > 1024);
		assert(fs::exists(app));
	}
	assert(fs::file_size(root / "personal.ydk") == 4);
}
