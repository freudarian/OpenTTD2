// Riverfold: a pretended service that brings packets between players, as Epic's does. For the tests of rv/bridge.h.
#pragma once
#include "rv/bridge.h"
#include <deque>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace pretend {

/** What everybody in this program shares. */
struct Post {
	struct Letter { std::string from; std::vector<uint8_t> bytes; };
	std::map<std::string, std::deque<Letter>> boxes; ///< Who is not in here cannot be reached.
	std::set<std::string> hosts;           ///< Who takes somebody new.
	std::set<std::pair<std::string, std::string>> known; ///< The second has written to the first, or was let in there.
	size_t room = 300;                     ///< So many letters may wait for one player.
	size_t largest = 0;
	int forgotten = 0;
	bool finding = false;                  ///< The homes have not found each other yet: letters wait.
};
struct Friend : rv::online::Service {
	Post &post;
	std::string name;
	bool in = false;
	std::vector<std::string> lost;
	Friend(Post &p, std::string n) : post(p), name(std::move(n)) {}
	~Friend() override { this->post.boxes.erase(this->name); }
	void Hosts(bool open) override { if (open) this->post.hosts.insert(this->name); else this->post.hosts.erase(this->name); }
	void Begin() override { this->in = true; this->post.boxes[this->name]; }
	std::string Own() const override { return this->in ? this->name : ""; }
	std::string Problem() const override { return ""; }
	bool Send(const std::string &to, const uint8_t *b, size_t n) override
	{
		this->post.largest = std::max(this->post.largest, n);
		auto box = this->post.boxes.find(to);
		this->post.known.insert({this->name, to});
		if (this->post.hosts.count(to)) this->post.known.insert({to, this->name});
		if (box == this->post.boxes.end() || !this->post.known.count({to, this->name})) { this->lost.push_back(to); return true; }
		if (box->second.size() >= this->post.room) return false;
		box->second.push_back({this->name, {b, b + n}});
		return true;
	}
	void Forget(const std::string &who) override { this->post.forgotten++; this->post.known.erase({this->name, who}); }
	void Update(const rv::SafeFunction<void(const std::string &, const uint8_t *, size_t)> &heard, const rv::SafeFunction<void(const std::string &)> &ended) override
	{
		if (!this->in || this->post.finding) return;
		for (const std::string &who : std::exchange(this->lost, {})) ended(who);
		for (const Post::Letter &l : std::exchange(this->post.boxes[this->name], {})) heard(l.from, l.bytes.data(), l.bytes.size());
	}
};

} // namespace pretend
