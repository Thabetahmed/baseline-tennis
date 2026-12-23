#pragma once
#include "net.h"
#include "util.h"
#include <godot_cpp/classes/http_client.hpp>
#include <godot_cpp/classes/packet_peer_udp.hpp>
#include <memory>

/// Brings two computers together with a short invitation code and carries the match between them.
///
/// 1. Each side asks a public STUN server how its own connection looks from the internet.
/// 2. Both leave that address, encrypted with the code, on a public message board (ntfy.sh) under a name only the code reveals.
/// 3. Both send to each other at the same moment, which opens the way through home routers. From then on they talk directly.
/// On a shared network or VPN the friend can also type the address, and nothing leaves the network.
class Online {
public:
	enum Stage { OFF, HOSTING, JOINING, PLAYING, FAILED };
	static constexpr int PORT = 27315;

	Stage stage = OFF;
	Peer peer;
	String code, status, error, lan;
	String board = "https://ntfy.sh"; // can be pointed elsewhere, for tests or a server of your own
	bool quiet = false;               // test mode: talks to nobody but this computer

	void host(const Peer::Setup &s);
	void join(const String &text);
	/// Moves the connection and the match on by one frame.
	void tick(double dt, const Keys &in);
	void leave();
	int port() const { return udp.is_valid() ? udp->get_local_port() : 0; }
	bool knows_outside() const { return !outside.ip.is_empty(); } // STUN has answered
	~Online();

	static String tidy(const String &text);
	/// Whether text could be an invitation, so a copied one can be filled in for the player.
	static bool looks_like_code(const String &text);

private:
	struct Address { String ip; int port = 0; };
	struct Board { // one web request, driven a little every frame
		Ref<HTTPClient> http;
		String path, body;
		PackedByteArray got;
		bool asked = false, failed = false, done = false;
		int answer = 0;
		double wait = 0;
	};
	Ref<PacketPeerUDP> udp;
	Board listen, post;
	std::vector<Address> targets, mine;
	Address friend_at, outside;
	String topic;
	PackedByteArray key;
	double clock = 0, send_at = 0, stun_at = 0, posted_at = -99, began = 0, met_at = -1;
	int stun_item[2] = { -1, -1 };
	String stun_ip[2];
	PackedByteArray stun_id;
	bool direct = false, heard_board = false, dirty = false;

	bool open(int port);
	void derive(const String &c);
	void ask_stun();
	void read_packets();
	bool read_stun(const PackedByteArray &p);
	void send_to(const Address &a, const std::vector<uint8_t> &d);
	void gather();
	void publish();
	void read_board(const String &line);
	void drive(Board &b, bool is_post);
	void fail(const String &why);
	void add_target(const String &text);
};
