#ifdef DISCORD_APP_ID
#include <chrono>
#include <nlohmann/json.hpp>
#include <IGUIElement.h>
#include <IrrlichtDevice.h>
#include <IGUIButton.h>
#include <IGUIEditBox.h>
#include <IGUIStaticText.h>
#include <IGUITabControl.h>
#include <IGUIWindow.h>
#include <discord_rpc.h>
#include "game.h"
#include "duelclient.h"
#include "logging.h"
#include "config.h"
#include "server_lobby.h"
#include "fmt.h"
#endif
#include "text_types.h"
#include "discord_wrapper.h"

bool DiscordWrapper::Initialize() {
#ifdef DISCORD_APP_ID
	// Use EDOPro's public RPC ID only while JoyPro is running. Do not
	// reassign the installed client's URL handler, registry or .desktop file.
	return (initialized = true);
#else
	return false;
#endif //DISCORD_APP_ID
}

void DiscordWrapper::UpdatePresence([[maybe_unused]] PresenceType type) {
#ifdef DISCORD_APP_ID
	if(type == INITIALIZE && !running) {
		Connect();
		running = true;
		return;
	}
	if((type == TERMINATE || type == DISCONNECT) && running) {
		if(type == TERMINATE) {
			DiscordEventHandlers handlers{};
			Discord_UpdateHandlers(&handlers);
		}
		Disconnect();
		running = false;
		connected = false;
		hasInvite = false;
		presence = CLEAR;
		previous_gameid = 0;
		return;
	}
	if(!running)
		return;
	// Hosting can be announced before STOC_CREATE_GAME supplies a room ID.
	const auto gameid = ygo::mainGame->dInfo.secret.game_id;
	if(presence == type && previous_gameid == gameid)
		return;
	previous_gameid = gameid;
	hasInvite = false;
	presence = type;
	if(type == CLEAR) {
		Discord_ClearPresence();
		return;
	}
	DiscordRichPresence discordPresence{};
	std::string presenceState;
	std::string partyid;
	std::string invite;
	switch(presence) {
		case MENU: {
			discordPresence.details = "In menu";
			break;
		}
		case IN_LOBBY:
		case DUEL:
		case DUEL_STARTED:
		case DECK_SIDING: {
			auto count = ygo::DuelClient::GetPlayersCount();
			discordPresence.partySize = std::max(1u, count.first + count.second);
			discordPresence.partyMax = ygo::mainGame->dInfo.team1 + ygo::mainGame->dInfo.team2 + ygo::DuelClient::GetSpectatorsCount() + 1;
			if(presence == IN_LOBBY) {
				discordPresence.details = "Hosting a Duel";
			} else {
				if(presence == DECK_SIDING)
					discordPresence.details = "Side decking";
				else
					discordPresence.details = "Dueling";
			}
			if(((ygo::mainGame->dInfo.team1 + ygo::mainGame->dInfo.team2) > 2) || ygo::mainGame->dInfo.isRelay)
				presenceState = epro::format("{}: {} vs {}", ygo::mainGame->dInfo.isRelay ? "Relay" : "Tag", ygo::mainGame->dInfo.team1, ygo::mainGame->dInfo.team2).data();
			else
				presenceState = "1 vs 1";
			if(ygo::mainGame->dInfo.best_of) {
				presenceState += epro::format(" (best of {})", ygo::mainGame->dInfo.best_of);
			}
			if(gameid && !ygo::DuelClient::is_local_host) {
				const auto& room = ygo::mainGame->dInfo.secret;
				const auto address = epro::format("{}", room.host.address);
				partyid = epro::format("{}{}", gameid, address);
				invite = nlohmann::json{{"i", gameid}, {"a", address}, {"p", room.host.port},
					{"s", BufferIO::EncodeUTF8(room.pass)}}.dump();
				if(invite.size() < 128)
					discordPresence.joinSecret = invite.c_str();
			}
			break;
		}
		case REPLAY: {
			discordPresence.details = "Watching a replay";
			break;
		}
		case PUZZLE: {
			discordPresence.details = "Playing a puzzle";
			break;
		}
		case HAND_TEST: {
			discordPresence.details = "Testing hands";
			break;
		}
		case DECK: {
			discordPresence.details = "Editing a deck";
			break;
		}
		case CLEAR:
			break;
		default:
			break;
	}
	presenceState = presenceState.empty() ? "JoyPro" : "JoyPro | " + presenceState;
	discordPresence.state = presenceState.c_str();
	discordPresence.startTimestamp = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
	discordPresence.largeImageKey = "game-icon";
	discordPresence.largeImageText = "JoyPro / EDOPro";
	discordPresence.partyId = partyid.data();
	hasInvite = discordPresence.joinSecret != nullptr;
	Discord_UpdatePresence(&discordPresence);
#endif
}

void DiscordWrapper::Check() {
#ifdef DISCORD_APP_ID
	if(running)
		Discord_RunCallbacks();
#endif
}

void DiscordWrapper::Disconnect() {
#ifdef DISCORD_APP_ID
	Discord_ClearPresence();
	Discord_Shutdown();
#endif
}

#ifdef DISCORD_APP_ID
struct DiscordCallbacks {
	static void OnReady(const DiscordUser* connectedUser, void* payload) {
		static_cast<ygo::Game*>(payload)->discord.connected = true;
	}

	static void OnDisconnected(int errcode, const char* message, void* payload) {
		epro::print("Discord: Disconnected, error code: {} - {}\n", errcode, message);
		static_cast<ygo::Game*>(payload)->discord.connected = false;
	}

	static void OnError(int errcode, const char* message, void* payload) {
	}

	static void OnJoin(const char* secret_str, void* payload) {
		if(!secret_str || !payload) return;
		auto game = static_cast<ygo::Game*>(payload);
		if((game->is_building && game->is_siding) || game->dInfo.isInDuel || game->dInfo.isInLobby || game->dInfo.isReplay || game->wHostPrepare->isVisible())
			return;
		DiscordWrapper::DiscordSecret secret{};
		try {
			nlohmann::json json = nlohmann::json::parse(secret_str);
			const auto it = json.find("i");
			if(it != json.end()) {
				secret.game_id = it->get<uint32_t>();
				secret.host = epro::Host::resolve(json["a"].get_ref<const std::string&>().data(), json["p"].get<uint16_t>());
				secret.pass = BufferIO::DecodeUTF8(json["s"].get_ref<const std::string&>());
			} else {
				secret.game_id = json["id"].get<uint32_t>();
				secret.host.port = json["port"].get<uint16_t>();
				auto ip = json["addr"].get<uint32_t>();
				secret.host.address.setIP4(&ip);
				secret.pass = BufferIO::DecodeUTF8(json["pass"].get_ref<const std::string&>());
			}
		} catch(const std::exception&) {
			ygo::ErrorLog("Invalid Discord invite.");
			return;
		}
		if(!secret.game_id || !secret.host.port) return;
		game->dInfo.secret = secret;
		if(!ygo::ServerLobby::IsKnownHost(secret.host)) {
			game->needs_to_acknowledge_discord_host = true;
			return;
		}
		ygo::DuelClient::JoinFromDiscord();
	}

	static void OnSpectate(const char* secret, void* payload) {
		(void)secret;
	}

	static void OnJoinRequest(const DiscordUser* request, void* payload) {
		if(ygo::mainGame->dInfo.secret.pass.empty())
			Discord_Respond(request->userId, DISCORD_REPLY_YES);
		else
			Discord_Respond(request->userId, DISCORD_REPLY_NO);
	}
};
#endif

void DiscordWrapper::Connect() {
#ifdef DISCORD_APP_ID
	DiscordEventHandlers handlers{};
	handlers.ready = DiscordCallbacks::OnReady;
	handlers.disconnected = DiscordCallbacks::OnDisconnected;
	handlers.errored = DiscordCallbacks::OnError;
	handlers.joinGame = DiscordCallbacks::OnJoin;
	handlers.spectateGame = DiscordCallbacks::OnSpectate;
	handlers.joinRequest = DiscordCallbacks::OnJoinRequest;
	handlers.payload = ygo::mainGame;
	Discord_Initialize(DISCORD_APP_ID, &handlers, 0, nullptr);
#endif
}
