// SPDX-License-Identifier: AGPL-3.0-or-later
#include "game_config.h"
#include <irrlicht.h>
#include "game.h"
#include "CGUISkinSystem/CImageGUISkin.h"
#include "CGUITTFont/CGUITTFont.h"
#include "custom_skin_enum.h"
#include "data_manager.h"
#include "deck_manager.h"
#include "duelclient.h"
#include "joy_library.h"
#include "fmt.h"

namespace ygo {
namespace {
using namespace irr;
using namespace irr::gui;
using Rect = core::recti;
using Color = video::SColor;

// Keep the real Irrlicht controls, hit boxes, localization and keyboard events.
// Only their drawing changes. Third-party XML skins still use the base class.
class JoySkin final : public CImageGUISkin {
	video::IVideoDriver* driver;
	IGUIEnvironment* env;
	Color paper, ink, muted, line, accent, face, hover;

	void surface(Rect r, const Rect* clip, Color edge, Color fill, int inset = 1) {
		if(!r.isValid())
			return;
		driver->draw2DRectangle(edge, r, clip);
		r.UpperLeftCorner += core::vector2di(inset, inset);
		r.LowerRightCorner -= core::vector2di(inset, inset);
		if(r.isValid())
			driver->draw2DRectangle(fill, r, clip);
	}
	void stripe(Rect r, const Rect* clip, Color c) {
		r.LowerRightCorner.X = r.UpperLeftCorner.X + 4;
		driver->draw2DRectangle(c, r, clip);
	}
public:
	JoySkin(Game& game, IGUISkin* base, bool night) :
		CImageGUISkin(game.driver, base), driver(game.driver), env(game.env),
		paper(night ? 0xff121320 : 0xfff7f6f0), ink(night ? 0xfffff5e0 : 0xff191a18),
		muted(night ? 0xffaaa7bd : 0xff66645d), line(night ? 0xff55516a : 0xffcbc9bf),
		accent(night ? 0xfff4c57f : 0xffba321c), face(night ? 0xff202138 : 0xffeeede5),
		hover(night ? 0xff41324a : 0xfff4dbd2) {
		for(auto c : {EGDC_3D_DARK_SHADOW, EGDC_3D_SHADOW, EGDC_INACTIVE_BORDER, EGDC_SCROLLBAR})
			setColor(c, line);
		for(auto c : {EGDC_3D_LIGHT, EGDC_3D_HIGH_LIGHT, EGDC_WINDOW, EGDC_APP_WORKSPACE, EGDC_EDITABLE,
					  EGDC_FOCUSED_EDITABLE, EGDC_HIGH_LIGHT_TEXT, EGDC_TOOLTIP_BACKGROUND})
			setColor(c, paper);
		for(auto c : {EGDC_BUTTON_TEXT, EGDC_WINDOW_SYMBOL, EGDC_ACTIVE_CAPTION, EGDC_INACTIVE_CAPTION, EGDC_ICON, EGDC_TOOLTIP})
			setColor(c, ink);
		for(auto c : {EGDC_ACTIVE_BORDER, EGDC_HIGH_LIGHT, EGDC_ICON_HIGH_LIGHT})
			setColor(c, accent);
		setColor(EGDC_3D_FACE, face);
		setColor(EGDC_GRAY_TEXT, muted);
		setColor(EGDC_GRAY_EDITABLE, face);
		setColor(EGDC_GRAY_WINDOW_SYMBOL, muted);
		setSize(EGDS_BUTTON_HEIGHT, 23);
		setSize(EGDS_MENU_HEIGHT, 28);
		setSize(EGDS_TITLEBARTEXT_DISTANCE_X, 10);
		setSize(EGDS_TEXT_DISTANCE_X, 5);
	}
	void draw3DButtonPaneStandard(IGUIElement* el, const Rect& r, const Rect* clip) override {
		const bool over = el->isEnabled() && env->getHovered() == el;
		const bool focus = el->isEnabled() && env->hasFocus(el);
		surface(r, clip, over || focus ? accent : line, over ? hover : face, focus ? 2 : 1);
		if(over || focus)
			stripe(r, clip, accent);
	}
	void draw3DButtonPanePressed(IGUIElement*, const Rect& r, const Rect* clip) override {
		surface(r, clip, accent, hover);
		stripe(r, clip, accent);
	}
	void draw3DSunkenPane(IGUIElement* el, Color, bool, bool fill, const Rect& r, const Rect* clip) override {
		const bool focus = env->hasFocus(el);
		surface(r, clip, focus ? accent : line, fill ? paper : face);
	}
	Rect draw3DWindowBackground(IGUIElement*, bool title, Color, const Rect& r,
								const Rect* clip, Rect* client) override {
		auto cap = r;
		cap.LowerRightCorner.Y = r.UpperLeftCorner.Y + getSize(EGDS_WINDOW_BUTTON_WIDTH) + 2;
		if(client) {
			*client = r;
			client->UpperLeftCorner.Y = title ? cap.LowerRightCorner.Y : r.UpperLeftCorner.Y;
		} else {
			surface(r, clip, line, paper);
			if(title) {
				driver->draw2DRectangle(face, cap, clip);
				stripe(cap, clip, accent);
			}
		}
		return cap;
	}
	void draw3DMenuPane(IGUIElement*, const Rect& r, const Rect* clip) override {
		surface(r, clip, line, paper);
	}
	void draw3DToolBar(IGUIElement*, const Rect& r, const Rect* clip) override {
		driver->draw2DRectangle(paper, r, clip);
	}
	void draw3DTabButton(IGUIElement*, bool active, const Rect& r, const Rect* clip, EGUI_ALIGNMENT) override {
		driver->draw2DRectangle(active ? paper : face, r, clip);
		if(active)
			driver->draw2DRectangle(accent, {r.UpperLeftCorner, {r.LowerRightCorner.X, r.UpperLeftCorner.Y + 3}}, clip);
	}
	void draw3DTabBody(IGUIElement*, bool, bool, const Rect& r, const Rect* clip, s32 h, EGUI_ALIGNMENT) override {
		auto body = r;
		body.UpperLeftCorner.Y += std::max(0, h);
		driver->draw2DRectangle(paper, body, clip);
	}
};
}

void Game::ApplyJoySkin() {
	using namespace irr::gui;
	auto* base = env->createSkin(EGST_WINDOWS_CLASSIC);
	auto* joySkin = new JoySkin(*this, base, gGameConfig->joyTheme == 1);
	base->drop();
	env->setSkin(joySkin);
	joySkin->drop();
	const auto paper = joySkin->getColor(EGDC_WINDOW);
	const auto ink = joySkin->getColor(EGDC_BUTTON_TEXT);
	const auto accent = joySkin->getColor(EGDC_ACTIVE_BORDER);
	skin::CARDINFO_IMAGE_BACKGROUND_VAL = paper;
	skin::CARDINFO_STATS_COLOR_VAL = accent;
	skin::CARDINFO_TYPES_COLOR_VAL = ink;
	skin::CARDINFO_ARCHETYPE_TEXT_COLOR_VAL = skin::CARDINFO_PASSCODE_SCOPE_TEXT_COLOR_VAL = joySkin->getColor(EGDC_GRAY_TEXT);
	skin::ROOMLIST_TEXTS_COLOR_VAL = ink;
	skin::DUELFIELD_TOOLTIP_TEXT_BACKGROUND_COLOR_VAL = skin::DUELFIELD_ANNOUNCE_TEXT_BACKGROUND_COLOR_VAL = paper;
	skin::DUELFIELD_TOOLTIP_TEXT_COLOR_VAL = skin::DUELFIELD_ANNOUNCE_TEXT_COLOR_VAL = ink;
	skin::DUELFIELD_SELECTABLE_CARD_OUTLINE_VAL = skin::DUELFIELD_SELECTABLE_FIELD_OUTLINE_VAL = accent;
	skin::DUELFIELD_HIGHLIGHTING_CARD_OUTLINE_VAL = accent;
	skin::DECK_WINDOW_HOVERED_CARD_OUTLINE_VAL = accent;
	skin::DECK_WINDOW_HOVERED_CARD_RESULT_VAL = 0x60595b60;
	const bool night = gGameConfig->joyTheme == 1;
	const Color bar(night ? 0xff352e45 : 0xff22231f);
	const Color deck(night ? 0xee14162a : 0xeef7f6f0);
	const Color results(night ? 0xff161827 : 0xff30312c);
#define PAINT_TRAY(name, color) \
	skin::DECK_WINDOW_##name##_BOTTOM_LEFT_VAL = skin::DECK_WINDOW_##name##_BOTTOM_RIGHT_VAL = \
	skin::DECK_WINDOW_##name##_TOP_LEFT_VAL = skin::DECK_WINDOW_##name##_TOP_RIGHT_VAL = color; \
	skin::DECK_WINDOW_##name##_OUTLINE_VAL = joySkin->getColor(EGDC_3D_SHADOW)
	PAINT_TRAY(MAIN, deck);
	PAINT_TRAY(EXTRA, deck);
	PAINT_TRAY(SIDE, deck);
	PAINT_TRAY(MAIN_INFO, bar);
	PAINT_TRAY(EXTRA_INFO, bar);
	PAINT_TRAY(SIDE_INFO, bar);
	PAINT_TRAY(SEARCH_RESULT_INFO, bar);
	PAINT_TRAY(SEARCH_RESULT, results);
#undef PAINT_TRAY
}

void Game::UpdateJoyTheme() {
	const uint8_t theme = gGameConfig->joyTheme;
	if(joy.activeTheme == theme)
		return;
	joy.activeTheme = theme;
	if(joy.builtIn)
		ApplySkin(EPRO_TEXT(""), true);
	joy.brand->setImage(joy.logo[theme]);
	if(!showingcard)
		ClearCardInfo();
	if(joy.builtIn) {
		const auto* skin = env->getSkin();
		stName->setOverrideColor(skin->getColor(irr::gui::EGDC_BUTTON_TEXT));
		stName->setBackgroundColor(skin->getColor(irr::gui::EGDC_3D_FACE));
		stName->setDrawBackground(true);
		joy.historyTitle->setOverrideColor(skin->getColor(irr::gui::EGDC_ACTIVE_BORDER));
	}
}

void Game::DrawJoyHome(bool resized) {
	auto* bg = joy.home[gGameConfig->joyTheme];
	DrawBackImage(bg ? bg : imageManager.tBackGround, resized);
}

irr::video::ITexture* Game::JoyProxy(uint32_t code) const {
	const auto* cd = code ? gDataManager->GetCardData(code) : nullptr;
	if(!cd)
		return imageManager.tUnknown;
	const auto t = cd->type;
	const int index = (t & TYPE_SPELL) ? 3 : (t & TYPE_TRAP) ? 4 :
		(t & TYPE_FUSION) ? 5 : (t & TYPE_SYNCHRO) ? 6 : (t & TYPE_XYZ) ? 7 :
		(t & TYPE_LINK) ? 8 : static_cast<int>(code % 3);
	return joy.proxy[index] ? joy.proxy[index] : imageManager.tUnknown;
}

void Game::LayoutJoyChat() {
	const auto row = btnExpandChat->getRelativePosition().UpperLeftCorner.Y;
	const auto right = tabChat->getAbsolutePosition().getWidth() - Scale(10);
	const auto left = Scale(10);
	lstChat->setRelativePosition({left, Scale(8), right, row - Scale(65)});
	tabChatMode->setRelativePosition({left, row - Scale(63), right, row - Scale(40)});
	tabChatInput->setRelativePosition({left, row - Scale(39), right - Scale(72), row - Scale(8)});
	tabChatSend->setRelativePosition({right - Scale(64), row - Scale(39), right, row - Scale(8)});
}

bool Game::HasRoomChat() const {
	return !dInfo.isReplay && !dInfo.isSingleMode && wChat->isVisible() && DuelClient::IsConnected();
}

void Game::SendJoyChat(irr::gui::IGUIEditBox* input) {
	const auto* message = input->getText();
	if(!message[0]) return;
	const bool online = HasRoomChat();
	// Never send a draft that was typed as a private note on a mode change.
	if(input == tabChatInput && (wcscmp(tabChatSend->getText(), L"Send") == 0) != online)
		return;
	if(online) {
		uint16_t encoded[256]{};
		const int len = BufferIO::EncodeUTF16(message, encoded, 256);
		DuelClient::SendBufferToServer(CTOS_CHAT, encoded, len * sizeof(uint16_t));
	} else if(input == tabChatInput) {
		lstChat->addItem(epro::format(L"Note: {}", message).data());
	} else return;
	input->setText(L"");
	env->setFocus(input);
}

void Game::RefreshJoyHistory() {
	const int count = static_cast<int>(lstLog->getItemCount());
	std::wstring lines;
	for(int i = std::max(0, count - 3); i < count; ++i) {
		if(!lines.empty())
			lines += L'\n';
		lines += lstLog->getListItem(i);
	}
	joy.history->setText(lines.c_str());
}

void Game::OpenJoyDeckFolder() {
	// Use the active deck manager's local path, including any -U override.
	// Never open the external import source or use user-entered text here.
	std::error_code ec;
	const auto dir = std::filesystem::absolute(std::filesystem::path(DeckManager::GetDeckFolder()), ec);
	if(!ec)
		std::filesystem::create_directories(dir, ec);
	if(ec || !std::filesystem::is_directory(dir, ec)) {
		stMessage->setText(L"JoyPro cannot open the deck folder. Check that the game directory is writable.");
		PopupElement(wMessage);
		return;
	}
	Utils::SystemOpen(dir.lexically_normal().native(), Utils::OPEN_URL);
}

void Game::ConfigureJoyLibrary(bool copyDecks) {
	auto* status = gSettings.libraryStatus;
	const auto path = Utils::ToPathString(gSettings.libraryRoot->getText());
	if(copyDecks) {
		const auto result = joypro::importDecks(path, DeckManager::GetDeckFolder());
		if(!result.valid) {
			status->setText(L"Choose the EDOPro folder containing the deck directory.");
			return;
		}
		status->setText(epro::format(L"Imported: {}   Skipped: {}   Failed: {}. Reopen Decks to refresh.",
			result.added, result.skipped, result.failed).data());
		return;
	}
	if(!path.empty() && !joypro::hasPics(path)) {
		status->setText(L"Choose a full folder path containing pics, or clear the path to disconnect.");
		return;
	}
	gGameConfig->joyLibrary = path;
	gGameConfig->joyAutoArt = gSettings.autoArt->isChecked();
	status->setText(L"Close JoyPro normally and reopen it to use the new picture sources.");
}
}
