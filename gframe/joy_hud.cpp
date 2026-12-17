// SPDX-License-Identifier: AGPL-3.0-or-later
#include "game_config.h"
#include <irrlicht.h>
#include "game.h"
#include "CGUITTFont/CGUITTFont.h"
#include "client_card.h"
#include "fmt.h"
#include <algorithm>

namespace ygo {
namespace {
using Color = irr::video::SColor;
using Rect = irr::core::recti;

struct Palette {
	Color paper, ink, line, accent, player, opponent;
};
const Palette desk{0xfff7f6f0, 0xff191a18, 0xffcbc9bd, 0xffc63820, 0xff191a18, 0xffc63820};
const Palette arena{0xff121320, 0xfffff5e0, 0xff49475c, 0xfff4c57f, 0xff83deec, 0xffffa494};

const wchar_t* phaseName(uint16_t phase) {
	switch(phase) {
	case PHASE_DRAW: return L"Draw";
	case PHASE_STANDBY: return L"Standby";
	case PHASE_MAIN1: return L"Main Phase 1";
	case PHASE_BATTLE_START:
	case PHASE_BATTLE: return L"Battle Phase";
	case PHASE_MAIN2: return L"Main Phase 2";
	case PHASE_END: return L"End Phase";
	default: return L"JoyPro";
	}
}

void sprite(Game& game, Rect dest, Rect src, Color tint) {
	if(!game.joy.marks)
		return;
	const Color colors[]{tint, tint, tint, tint};
	game.driver->draw2DImage(game.joy.marks, dest, src, nullptr, colors, true);
}
}

bool Game::DrawJoyZones() {
	// Keep the original format-specific textures for nonstandard layouts.
	if(!joy.zones || !joy.mat[gGameConfig->joyTheme] || dInfo.HasFieldFlag(DUEL_3_COLUMNS_FIELD)
		|| dInfo.HasFieldFlag(DUEL_SEPARATE_PZONE) || !dInfo.HasFieldFlag(DUEL_EMZONE))
		return false;
	matManager.mTexture.setTexture(0, joy.zones);
	driver->setMaterial(matManager.mTexture);
	auto zone = [&](const Materials::QuadVertex& vertices, int symbol) {
		Materials::QuadVertex quad;
		for(int i = 0; i < 4; ++i) {
			quad[i] = vertices[i];
			quad[i].TCoords.set((symbol + (i % 2)) / 8.f, (gGameConfig->joyTheme + i / 2) / 2.f);
		}
		driver->drawVertexPrimitiveList(quad, 4, matManager.iRectangle, 2);
	};
	for(int p = 0; p < 2; ++p) {
		for(int i = 0; i < 5; ++i) {
			zone(matManager.vFieldMzone[p][i], 0);
			zone(matManager.getSzone()[p][i], 1);
		}
		zone(matManager.getSzone()[p][5], 3);
		zone(matManager.getGrave()[p], 4);
		zone(matManager.getDeck()[p], 5);
		zone(matManager.getExtra()[p], 6);
		zone(matManager.getRemove()[p], 7);
	}
	zone(matManager.vFieldMzone[0][5], 2);
	zone(matManager.vFieldMzone[0][6], 2);
	return true;
}

void Game::DrawJoyScore() {
	const bool night = gGameConfig->joyTheme == 1;
	const auto& paint = night ? arena : desk;
	const bool localTurn = (dInfo.turn % 2 != 0) == dInfo.isFirst;
	const bool clocks = !dInfo.isReplay && !dInfo.isSingleMode && dInfo.player_type < 7 && dInfo.time_limit;
	auto text = [](auto* font, const auto& str, const Rect& bounds, Color color, bool center = true) {
		font->drawustring(str, bounds, color, center, true, &bounds);
	};
	for(int p = 0; p < 2; ++p) {
		const auto& names = (dInfo.isTeam1 != (p != 0)) ? dInfo.selfnames : dInfo.opponames;
		const bool active = dInfo.turn && localTurn == (p == 0);
		const auto side = p ? paint.opponent : paint.player;
		const int x = p ? 723 : 312;
		driver->draw2DRectangle(paint.paper, Resize(x, 6, x + 287, 53));
		const int avatar = x + (p ? 244 : 4);
		const int col = 128 * (p ? 1 : gGameConfig->joyEmblem);
		const int row = night ? 128 : 0;
		sprite(*this, Resize(avatar, 9, avatar + 39, 48), {col, row, col + 128, row + 128},
			p == 0 && gGameConfig->joyInk ? paint.accent : night ? side : p ? paint.accent : Color(0xffffffff));
		const int left = x + (p ? 8 : 48);
		const int right = left + 231;
		const int lp = p ? left : right - 94;
		const auto lpText = epro::format(L"LP {}", dInfo.strLP[p]);
		text(lpText.size() > 9 ? textFont : numFont, lpText, Resize(lp, 8, lp + 94, 34), paint.ink);
		const int name = p ? left + 95 : left;
		const auto nameBox = Resize(name, 9, name + (clocks ? 83 : 134), 34);
		if(!names.empty() && !names.front().empty())
			text(textFont, names.front(), nameBox, paint.ink, false);
		else
			text(textFont, p ? L"Opponent" : L"Player", nameBox, paint.ink, false);
		if(clocks) {
			const auto time = dInfo.time_left[p];
			text(textFont, epro::format(L"{}:{:02}", time / 60, time % 60),
				Resize(name + 84, 9, name + 135, 34), dInfo.time_player == p ? paint.accent : paint.ink);
		}
		const int full = std::max(1, dInfo.startlp);
		const int fill = static_cast<int>(231.0 * std::clamp(dInfo.lp[p], 0, full) / full);
		driver->draw2DRectangle(paint.line, Resize(left, 36, right, 43));
		if(fill)
			driver->draw2DRectangle(side, Resize(p ? right - fill : left, 36, p ? right : left + fill, 43));
		for(int tick = 1; tick < 10; ++tick) {
			int sx = left + 231 * tick / 10;
			driver->draw2DRectangle(paint.paper, Resize(sx, 36, sx + 1, 43));
		}
		if(active)
			driver->draw2DRectangle(side, Resize(x, 50, x + 287, 53));
	}
	driver->draw2DRectangle(paint.paper, Resize(602, 6, 720, 53));
	const auto turn = epro::format(L"{}TURN {}{}", localTurn ? L"<  " : L"", dInfo.turn, localTurn ? L"" : L"  >");
	text(textFont, turn, Resize(603, 7, 719, 27), paint.accent);
	text(textFont, phaseName(joy.duel.phase), Resize(603, 26, 719, 50), paint.ink);
}

void Game::DrawJoySummon() {
	auto& cue = joy.duel;
	if(!cue.remainingMs)
		return;
	cue.remainingMs -= std::min(cue.remainingMs, delta_time);
	// The engine can move the card before the cue finishes. Do not retain it,
	// follow it to a new location, or draw across a replay seek.
	const auto* card = dField.mzone[cue.player][cue.sequence];
	if(!card || !(card->position & POS_FACEUP) || dInfo.isCatchingUp) {
		cue.remainingMs = 0;
		return;
	}
	const auto& zone = matManager.vFieldMzone[cue.player][cue.sequence];
	auto* projection = smgr->getSceneCollisionManager();
	const auto center = projection->getScreenCoordinatesFrom3DPosition((zone[0].Pos + zone[3].Pos) * .5f);
	const bool night = gGameConfig->joyTheme == 1;
	const auto& paint = night ? arena : desk;
	const bool full = gGameConfig->joyMotion == 1 || (!gGameConfig->joyMotion && !joy.reduceMotion);
	const auto elapsed = 1150u - cue.remainingMs;
	const auto duration = night ? 1080u : 740u;
	if(full && elapsed < duration) {
		const float t = static_cast<float>(elapsed) / duration;
		const int r = ResizeY(static_cast<int>(24 + 46 * t * (2 - t)));
		const int x = night ? 256 : 0;
		auto tint = paint.accent;
		tint.setAlpha(static_cast<irr::u32>(230 * (1 - t)));
		sprite(*this, {center.X - r, center.Y - r, center.X + r, center.Y + r}, {x, 256, x + 256, 512}, tint);
	}
	// Static, named information is identical in Full, Reduced and Off.
	const int half = std::max(ResizeX(34), Scale(32));
	const int y = center.Y - ResizeY(35);
	const Rect bounds(center.X - half, y, center.X + half, y + Scale(19));
	driver->draw2DRectangle(paint.accent, bounds);
	textFont->draw(L"SUMMON", bounds, paint.paper, true, true, &bounds);
}
}
