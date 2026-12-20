// Test process only. Check the real wrapper against a recording RPC interface.
// No Discord account, platform handler registration or online room required.
#ifndef DISCORD_APP_ID
#error "JoyPro smoke test needs Discord enabled"
#endif
#include <discord_rpc.h>
namespace {
DiscordEventHandlers testHandlers{};
std::string testInvite;
bool testPresence{};
}
extern "C" {
void Discord_Initialize(const char* id, DiscordEventHandlers* handlers, int reg, const char*) {
	if(std::string(id) != "694795560288256021" || reg || !handlers || !handlers->joinGame || !handlers->joinRequest)
		std::_Exit(12);
	testHandlers = *handlers;
}
void Discord_ClearPresence() { testInvite.clear(); }
void Discord_UpdateHandlers(DiscordEventHandlers* handlers) { testHandlers = *handlers; }
void Discord_Shutdown() { testHandlers = {}; }
void Discord_RunCallbacks() {}
void Discord_Respond(const char*, int) {}
void Discord_UpdatePresence(const DiscordRichPresence* presence) {
	testPresence = presence && presence->partySize > 0 && presence->partyMax >= presence->partySize;
	testInvite = presence && presence->joinSecret ? presence->joinSecret : "";
}
}

static void TestDiscord(ygo::Game& game) {
	auto saved = game.dInfo;
	auto& wrapper = game.discord;
	game.dInfo.team1 = game.dInfo.team2 = 1;
	game.dInfo.secret = {};
	wrapper.UpdatePresence(DiscordWrapper::INITIALIZE);
	wrapper.UpdatePresence(DiscordWrapper::IN_LOBBY);
	if(!testHandlers.joinGame || !testInvite.empty()) std::_Exit(13);
	DiscordUser user{};
	testHandlers.ready(&user, testHandlers.payload);
	game.dInfo.secret.host = {epro::Address("192.0.2.1"), 7911};
	game.dInfo.secret.game_id = 123;
	game.dInfo.secret.pass = L"fixture\"room";
	wrapper.UpdatePresence(DiscordWrapper::IN_LOBBY);
	if(!wrapper.CanInvite() || !testPresence || testInvite.empty() || testInvite.size() >= 128) std::_Exit(14);
	const auto packet = nlohmann::json::parse(testInvite);
	if(packet.at("i") != 123 || packet.at("a") != "192.0.2.1" || packet.at("p") != 7911 || packet.at("s") != "fixture\"room")
		std::_Exit(15);
	wrapper.UpdatePresence(DiscordWrapper::MENU);
	if(wrapper.CanInvite() || !testInvite.empty()) std::_Exit(16);
	wrapper.UpdatePresence(DiscordWrapper::TERMINATE);
	game.dInfo = std::move(saved);
	fprintf(stderr, "Discord RPC fixture: callbacks, late room ID, party, payload and clearing passed\n");
}
