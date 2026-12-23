#include "online.h"
#include <godot_cpp/classes/aes_context.hpp>
#include <godot_cpp/classes/ip.hpp>
#include <godot_cpp/classes/json.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/tls_options.hpp>

static const char *LETTERS = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ"; // no 0/O or 1/I to mix up
static const int CODE_LEN = 10;
static const struct { const char *host; int port; } STUN[2] = { { "stun.l.google.com", 19302 }, { "stun.cloudflare.com", 3478 } };

String Online::tidy(const String &text) {
	String t = text.strip_edges().to_upper(), out;
	for (int i = 0; i < t.length(); i++)
		if (String(LETTERS).contains(String::chr(t[i]))) out += String::chr(t[i]);
	return out;
}

bool Online::looks_like_code(const String &text) {
	String t = text.strip_edges();
	return t.length() <= 14 && t.length() >= CODE_LEN && tidy(t).length() == CODE_LEN && t.contains("-") && !t.contains(".");
}

/// Everything secret comes from the code. The slow hash makes guessing codes expensive.
void Online::derive(const String &c) {
	String h = c;
	for (int i = 0; i < 4000; i++) h = (h + c).sha256_text();
	topic = ("place" + h).sha256_text().substr(0, 40);
	key = ("key" + h).sha256_buffer();
	PackedByteArray t = ("token" + h).sha256_buffer();
	uint64_t token = 0;
	for (int i = 0; i < 8; i++) token = token << 8 | t[i];
	peer.token = token ? token : 1;
}

bool Online::open(int port) {
	leave();
	udp.instantiate();
	if (udp->bind(port, "*") != OK && udp->bind(0, "*") != OK) {
		fail("This computer did not let the game open a network connection.");
		return false;
	}
	udp->set_broadcast_enabled(true);
	targets.clear(), mine.clear();
	friend_at = outside = Address();
	listen = Board(), post = Board();
	clock = send_at = stun_at = began = 0;
	posted_at = -99, met_at = -1;
	direct = heard_board = dirty = false;
	error = status = String();
	stun_ip[0] = stun_ip[1] = String();
	stun_id = OS::get_singleton()->get_entropy(12);
	for (int i = 0; i < 2 && !quiet; i++) stun_item[i] = IP::get_singleton()->resolve_hostname_queue_item(STUN[i].host, IP::TYPE_IPV4);
	return true;
}

void Online::host(const Peer::Setup &s) {
	if (!open(PORT)) return;
	stage = HOSTING;
	PackedByteArray r = OS::get_singleton()->get_entropy(CODE_LEN);
	String c;
	for (int i = 0; i < CODE_LEN; i++) c += String::chr(LETTERS[r[i] & 31]);
	code = c.substr(0, 5) + "-" + c.substr(5);
	derive(c);
	peer.setup = s;
	peer.now = clock;
	peer.begin(true, peer.token);
	gather();
	lan = String();
	for (const Address &a : mine) if (!a.ip.contains(":")) lan += (lan.is_empty() ? "" : "  or  ") + a.ip + (udp->get_local_port() == PORT ? String() : ":" + String::num_int64(udp->get_local_port()));
	status = "Preparing the invitation...";
}

void Online::join(const String &text) {
	String t = text.strip_edges();
	if (t.contains(".") || t.contains("::")) { // an address: same network or VPN
		if (!open(0)) return;
		direct = true;
		add_target(t);
		peer.token = 0;
	} else {
		String c = tidy(t);
		if (c.length() != CODE_LEN) {
			error = "An invitation has 10 letters and numbers, like K7PQ2-M9XTR.";
			return;
		}
		if (!open(0)) return;
		derive(c);
		code = c.substr(0, 5) + "-" + c.substr(5);
		if (!quiet) targets.push_back({ "255.255.255.255", PORT }); // the friend may be in the same house
	}
	stage = JOINING;
	peer.now = clock;
	peer.begin(false, peer.token);
	gather();
	status = direct ? "Calling " + t + "..." : String("Looking for your friend...");
}

void Online::leave() {
	if (udp.is_valid()) {
		if (!friend_at.ip.is_empty() && peer.state != Peer::LEFT) for (int i = 0; i < 4; i++) send_to(friend_at, peer.goodbye());
		udp->close();
		udp.unref();
	}
	listen = Board(), post = Board();
	peer.state = Peer::WAITING;
	stage = OFF;
}
Online::~Online() { leave(); }

void Online::fail(const String &why) {
	leave();
	stage = FAILED;
	error = why;
}

// ------------------------------------------------------------------ addresses

static bool home_network(const String &ip) {
	PackedStringArray p = ip.split(".");
	if (p.size() != 4) return false;
	int64_t a = p[0].to_int(), b = p[1].to_int();
	return a == 10 || (a == 172 && b >= 16 && b < 32) || (a == 192 && b == 168) || (a == 100 && b >= 64 && b < 128); // the last one is what VPNs such as Tailscale use
}

void Online::gather() {
	mine.clear();
	int port = udp->get_local_port();
	if (quiet) { mine.push_back({ "127.0.0.1", port }); return; }
	PackedStringArray all = IP::get_singleton()->get_local_addresses();
	for (int i = 0; i < all.size() && mine.size() < 8; i++) {
		String ip = all[i];
		if (home_network(ip) || (ip.contains(":") && (ip[0] == '2' || ip[0] == '3'))) mine.push_back({ ip, port });
	}
	if (!outside.ip.is_empty()) mine.push_back(outside);
}

/// "1.2.3.4", "1.2.3.4:5678" or "[2001:db8::1]:5678"
void Online::add_target(const String &text) {
	String ip = text;
	int port = PORT;
	if (text.begins_with("[")) {
		ip = text.get_slice("]", 0).substr(1);
		if (text.contains("]:")) port = (int)text.get_slice("]:", 1).to_int();
	} else if (text.count(":") == 1) {
		ip = text.get_slice(":", 0);
		port = (int)text.get_slice(":", 1).to_int();
	}
	if (!ip.is_valid_ip_address() || port < 1 || port > 65535 || targets.size() > 24) return;
	for (const Address &a : targets) if (a.ip == ip && a.port == port) return;
	targets.push_back({ ip, port });
}

void Online::send_to(const Address &a, const std::vector<uint8_t> &d) {
	if (udp.is_null() || udp->set_dest_address(a.ip, a.port) != OK) return;
	PackedByteArray b;
	b.resize((int64_t)d.size());
	memcpy(b.ptrw(), d.data(), d.size());
	udp->put_packet(b);
}

/// "How do I look from outside?" The answer is the address our router gave this connection.
void Online::ask_stun() {
	std::vector<uint8_t> q = { 0, 1, 0, 0, 0x21, 0x12, 0xA4, 0x42 };
	for (int i = 0; i < 12; i++) q.push_back(stun_id[i]);
	for (int i = 0; i < 2; i++) {
		if (stun_ip[i].is_empty() && stun_item[i] >= 0) {
			IP *ip = IP::get_singleton();
			if (ip->get_resolve_item_status(stun_item[i]) == IP::RESOLVER_STATUS_DONE) stun_ip[i] = ip->get_resolve_item_address(stun_item[i]);
			if (ip->get_resolve_item_status(stun_item[i]) != IP::RESOLVER_STATUS_WAITING) ip->erase_resolve_item(stun_item[i]), stun_item[i] = -1;
		}
		if (!stun_ip[i].is_empty()) send_to({ stun_ip[i], STUN[i].port }, q);
	}
}

bool Online::read_stun(const PackedByteArray &p) {
	if (p.size() < 20 || p[0] != 1 || p[1] != 1 || p[4] != 0x21 || p[5] != 0x12) return false;
	for (int i = 0; i < 12; i++) if (p[8 + i] != stun_id[i]) return true;
	for (int64_t i = 20; i + 4 <= p.size();) {
		int kind = p[i] << 8 | p[i + 1], len = p[i + 2] << 8 | p[i + 3];
		if (i + 4 + len > p.size()) break;
		if (kind == 0x20 && len >= 8 && p[i + 5] == 1) {
			Address a;
			a.port = (p[i + 6] << 8 | p[i + 7]) ^ 0x2112;
			const int C[] = { 0x21, 0x12, 0xA4, 0x42 };
			for (int k = 0; k < 4; k++) a.ip += (k ? "." : "") + String::num_int64(p[i + 8 + k] ^ C[k]);
			if (a.ip != outside.ip || (outside.port != a.port && !dirty)) outside = a, dirty = true;
		}
		i += 4 + ((len + 3) & ~3);
	}
	return true;
}

// ------------------------------------------------------------------ the message board

void Online::publish() {
	gather();
	Dictionary d;
	d["who"] = peer.host ? "host" : "guest";
	PackedStringArray at;
	for (const Address &a : mine) at.push_back((a.ip.contains(":") ? String("[") + a.ip + String("]") : a.ip) + String(":") + String::num_int64(a.port));
	d["at"] = at;
	PackedByteArray plain = JSON::stringify(d).to_utf8_buffer();
	while (plain.size() % 16) plain.push_back(' ');
	PackedByteArray iv = OS::get_singleton()->get_entropy(16);
	Ref<AESContext> aes;
	aes.instantiate();
	aes->start(AESContext::MODE_CBC_ENCRYPT, key, iv);
	PackedByteArray sealed = iv;
	sealed.append_array(aes->update(plain));
	aes->finish();
	post = Board();
	post.path = "/" + topic;
	post.body = sealed.hex_encode();
	posted_at = clock;
	dirty = false;
}

void Online::read_board(const String &line) {
	Variant v = JSON::parse_string(line);
	if (v.get_type() != Variant::DICTIONARY) return;
	Dictionary d = v;
	heard_board = true;
	if (String(d.get("event", "")) != "message") return;
	PackedByteArray sealed = String(d.get("message", "")).hex_decode();
	if (sealed.size() < 32 || sealed.size() % 16) return;
	Ref<AESContext> aes;
	aes.instantiate();
	aes->start(AESContext::MODE_CBC_DECRYPT, key, sealed.slice(0, 16));
	String text = aes->update(sealed.slice(16)).get_string_from_utf8();
	aes->finish();
	Variant m = JSON::parse_string(text);
	if (m.get_type() != Variant::DICTIONARY) return;
	Dictionary msg = m;
	if (String(msg.get("who", "")) == (peer.host ? "host" : "guest")) return; // our own note
	Array at = msg.get("at", Array());
	for (int i = 0; i < at.size() && i < 10; i++) add_target(at[i]);
	if (met_at < 0 && !targets.empty()) {
		met_at = clock;
		status = "Found your friend, connecting...";
	}
}

void Online::drive(Board &b, bool is_post) {
	if (b.path.is_empty() || b.done) return;
	if (b.failed) { // try again in a while
		if (clock < b.wait) return;
		String path = b.path, body = b.body;
		b = Board();
		b.path = path, b.body = body;
	}
	auto give_up = [&]() { b.failed = true, b.wait = clock + 4, b.http.unref(); };
	if (b.http.is_null()) {
		b.http.instantiate();
		bool tls = board.begins_with("https://");
		String at = board.get_slice("://", 1).get_slice("/", 0);
		int port = at.contains(":") ? (int)at.get_slice(":", 1).to_int() : (tls ? 443 : 80);
		if (b.http->connect_to_host(at.get_slice(":", 0), port, tls ? TLSOptions::client() : Ref<TLSOptions>()) != OK) return give_up();
	}
	b.http->poll();
	switch (b.http->get_status()) {
		case HTTPClient::STATUS_CONNECTED:
			if (!b.asked) {
				b.asked = true;
				PackedStringArray h;
				h.push_back("User-Agent: game");
				if (is_post) h.push_back("Firebase: no");
				if (b.http->request(is_post ? HTTPClient::METHOD_POST : HTTPClient::METHOD_GET, b.path, h, b.body) != OK) give_up();
			} else if (is_post && b.answer < 300) b.done = true;
			else give_up();
			break;
		case HTTPClient::STATUS_BODY:
			b.answer = b.http->get_response_code();
			if (b.answer >= 300) return give_up();
			b.got.append_array(b.http->read_response_body_chunk());
			if (is_post) { b.done = true; break; } // accepted; some servers hang up right after
			for (int64_t n; (n = b.got.find('\n')) >= 0;) {
				read_board(b.got.slice(0, n).get_string_from_utf8());
				b.got = b.got.slice(n + 1);
			}
			if (b.got.size() > 20000) give_up();
			break;
		case HTTPClient::STATUS_RESOLVING:
		case HTTPClient::STATUS_CONNECTING:
		case HTTPClient::STATUS_REQUESTING: break;
		default: give_up();
	}
}

// ------------------------------------------------------------------ every frame

void Online::read_packets() {
	for (int i = 0; i < 400 && udp.is_valid() && udp->get_available_packet_count() > 0; i++) {
		PackedByteArray p = udp->get_packet();
		String ip = udp->get_packet_ip();
		int port = udp->get_packet_port();
		if (p.size() < 4) continue;
		if (p[0] != 'B') { read_stun(p); continue; }
		if (peer.receive(p.ptr(), (size_t)p.size())) friend_at = { ip, port }; // whichever way works, stay on it
	}
}

void Online::tick(double dt, const Keys &in) {
	if (stage != HOSTING && stage != JOINING && stage != PLAYING) return;
	clock += dt;
	read_packets();
	peer.update(clock, dt, in);
	if (peer.state == Peer::PLAYING && stage != PLAYING) {
		stage = PLAYING;
		listen = Board(), post = Board(); // the board is no longer needed
	}
	if (clock >= send_at) {
		send_at = std::max(send_at + 1 / 60., clock - .02);
		std::vector<uint8_t> d = peer.packet();
		if (!friend_at.ip.is_empty()) send_to(friend_at, d);
		else {
			send_at = clock + .12;
			for (const Address &a : targets) send_to(a, d);
		}
	}
	if (stage == PLAYING) return;
	if (peer.state == Peer::MISMATCH) return fail("Your friend has a different version of the game. Both need the same one.");
	if (peer.state == Peer::LOST || peer.state == Peer::LEFT) return fail("The connection was lost.");
	if (direct) {
		if (clock > 12) fail("Nobody answered at that address. Is your friend waiting on the invitation screen?");
		return;
	}
	if (!quiet && clock >= stun_at) { // also keeps the router's door open while waiting
		stun_at = clock + (outside.ip.is_empty() ? .5 : 15);
		ask_stun();
	}
	if (listen.path.is_empty()) listen.path = "/" + topic + "/json?since=all";
	drive(listen, false);
	bool ready = quiet || !outside.ip.is_empty() || clock > 3;
	if (ready && (posted_at < 0 || (dirty && clock > posted_at + 5))) publish();
	drive(post, true);
	if (stage == HOSTING && met_at < 0) {
		if (post.done && listen.asked && !listen.failed) status = "Waiting for your friend to join...";
		else if (clock > 8 && (post.failed || listen.failed)) status = "No internet meeting point. A friend on your network can still join with the address below.";
	}
	if (stage == JOINING && met_at < 0) {
		if (clock > 6) status = heard_board ? "No match with this code yet. Check the code with your friend..." : "Trying to reach the meeting point...";
		if (clock > 45) fail(heard_board ? "No match was found with this code. Ask your friend to create a new one." : "Could not reach the meeting point. Check your internet connection.");
	}
	if (met_at >= 0 && clock > met_at + 20) {
		if (stage == JOINING) fail("Found your friend, but a router blocks the direct connection. Try another network (not a phone hotspot), or both install a free VPN such as Tailscale and type its address.");
		else met_at = -1, targets.clear(), status = "That connection attempt was blocked by a router. Waiting for another try...";
	}
}
