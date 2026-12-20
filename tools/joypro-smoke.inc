// Test-only frame hook. The build script inserts this into a private copy of
// game.cpp. No automated input or test entry point in either packaged client.
{
	static unsigned ms = 0, stage = 0, next = 700;
	static bool sawLive = false, sawReplay = false;
	ms += delta_time;
	auto snap = [&](const char* name) {
#if EDOPRO_LINUX
		// Mesa/Xvfb may not retain GL_FRONT after swapping the buffers.
		const auto size = driver->getScreenSize();
		const size_t stride = size.Width * 4;
		std::vector<unsigned char> pixels(stride * size.Height);
		glReadBuffer(GL_BACK);
		glReadPixels(0, 0, size.Width, size.Height, GL_BGRA, GL_UNSIGNED_BYTE, pixels.data());
		auto* image = driver->createImage(irr::video::ECF_A8R8G8B8, size);
		if(!image) std::_Exit(2);
		auto* dest = static_cast<unsigned char*>(image->getData());
		for(unsigned row = 0; row < size.Height; ++row) {
			memcpy(dest, pixels.data() + stride * (size.Height - row - 1), stride);
			for(size_t i = 3; i < stride; i += 4) dest[i] = 255;
			dest += image->getPitch();
		}
#else
		auto* image = driver->createScreenShot();
#endif
		if(!image || !driver->writeImageToFile(image, Utils::ToPathString(name).data()))
			std::_Exit(2);
		image->drop();
		fprintf(stderr, "capture %s: phase=%d turn=%d cue=%u replay=%d\n", name, joy.duel.phase, dInfo.turn, joy.duel.remainingMs, dInfo.isReplay);
	};
	if(ms > 24000) {
		fprintf(stderr, "timeout: stage=%u msg=%u inDuel=%d live=%d replay=%d\n", stage, dInfo.curMsg, dInfo.isInDuel, sawLive, sawReplay);
		std::_Exit(3);
	}
	if(ms >= next) {
		next = ms + 100;
		switch(stage) {
		case 0:
#ifdef JOY_TEST_ART
			if(imageManager.GetTextureCard(2295441, imgType::ART) == imageManager.tUnknown)
				break;
			fprintf(stderr, "Project Ignis on-demand image rendered successfully\n");
			std::_Exit(0);
#endif
			TestDiscord(*this);
			snap("home.png");
			wMainMenu->setVisible(false);
			gSettings.window->setVisible(true);
			++stage;
			break;
		case 1:
			snap("settings.png");
			static_cast<irr::gui::IGUITabControl*>(gSettings.library.tab->getParent())->setActiveTab(gSettings.library.tab);
			maintenance.toggleArt(*this);
			stage = 13;
			next = ms + 650;
			break;
		case 13:
			// A cold disk or an active HTTPS request can outlast the first
			// capture frame. The overall 24 s deadline still limits this test.
			if(std::wstring(gSettings.artStatus->getText()).find(L"Checking") == 0)
				break;
			snap("library.png");
			if(!gSettings.downloadArt->isEnabled() || std::wstring(gSettings.artStatus->getText()).find(L"Done") != 0)
				std::_Exit(9);
			gSettings.window->setVisible(false);
			RefreshDeck(cbDBDecks);
			if(!cbDBDecks->getItemCount())
				std::_Exit(7);
			cbDBDecks->setSelected(0);
			deckBuilder.SetCurrentDeckFromFile(Utils::ToPathString(cbDBDecks->getItem(0)), true);
			deckBuilder.Initialize();
			ShowCardInfo(63977008);
			stage = 10;
			next = ms + 500;
			break;
		case 10:
			snap("deck.png");
			deckBuilder.Terminate(false);
			gGameConfig->joyTheme = 0;
			dInfo.isFirst = true;
			SingleMode::singleSignal.SetNoWait(false);
			SingleMode::StartPlay(SingleMode::DuelOptions{"./puzzles/joypro-smoke.lua"});
			stage = 2;
			break;
		case 2:
			if(dInfo.curMsg == MSG_SELECT_IDLECMD && !dField.summonable_cards.empty() && btnEP->isVisible()) {
				ShowCardInfo(1184620);
				stage = 11;
				next = ms + 420;
			}
			break;
		case 11:
			// A temporary external pics/ fixture is configured for this card.
			if(!gGameConfig->joyLibrary.empty() && imageManager.GetTextureCard(1184620, imgType::ART) == imageManager.tUnknown)
				std::_Exit(8);
			snap("desk.png");
			wChat->setVisible(true);
			AddChatMsg(L"Good luck!", 0, 0);
			AddChatMsg(L"Have fun.", 0, 1);
			wInfos->setActiveTab(2);
			tabChatInput->setText(L"Testing local notes");
			SendJoyChat(tabChatInput);
			if(wcslen(tabChatInput->getText()) || lstChat->getItemCount() < 3)
				std::_Exit(10);
			tabChatInput->setText(L"Type here");
			stage = 12;
			next = ms + 220;
			break;
		case 12:
			snap("chat.png");
			wChat->setVisible(false);
			ClearChatMsg();
			wInfos->setActiveTab(0);
			DuelClient::SetResponseI(0);
			DuelClient::SendResponse();
			stage = 3;
			break;
		case 3:
			if(dInfo.curMsg == MSG_SELECT_PLACE && !DuelClient::answered) {
				uint8_t zone[]{0, LOCATION_MZONE, 2};
				DuelClient::SetResponseB(zone, sizeof(zone));
				DuelClient::SendResponse();
			}
			if(joy.duel.remainingMs && joy.duel.remainingMs < 1020 && !sawLive) {
				snap("summon.png");
				sawLive = true;
			}
			if(dInfo.curMsg == MSG_SELECT_IDLECMD && dField.hand[0].empty() && btnEP->isVisible() && !joy.duel.remainingMs) {
				DuelClient::SetResponseI(7);
				DuelClient::SendResponse();
				++stage;
			}
			break;
		case 4:
			if(wFileSave->isVisible() && fadingList.empty()) {
				ebFileSaveName->setText(L"joypro-test");
				saveReplay = true;
				wFileSave->setVisible(false);
				replaySignal.Set();
				++stage;
				next = ms + 900;
			}
			break;
		case 5:
			if(!dInfo.isInDuel && !dInfo.isSingleMode) {
				if(!ReplayMode::cur_replay.OpenReplay(EPRO_TEXT("replay/joypro-test.yrpX")))
					std::_Exit(4);
				ReplayMode::cur_replay.Rewind();
				gGameConfig->joyTheme = 1;
				wSinglePlay->setVisible(false);
				mTopMenu->setVisible(false);
				wCardImg->setVisible(true);
				wInfos->setVisible(true);
				wPhase->setVisible(true);
				device->setEventReceiver(&dField);
				if(!ReplayMode::StartReplay(0, false))
					std::_Exit(5);
				++stage;
			}
			break;
		case 6:
			if(dInfo.isReplay && joy.duel.remainingMs && joy.duel.remainingMs < 1000 && !sawReplay) {
				snap("arena.png");
				sawReplay = true;
			}
			if(dInfo.isReplay && wMessage->isVisible() && fadingList.empty()) {
				fprintf(stderr, "Replay end: live=%d replay=%d\n", sawLive, sawReplay);
				std::_Exit(sawLive && sawReplay ? 0 : 6);
			}
			break;
		}
	}
}
