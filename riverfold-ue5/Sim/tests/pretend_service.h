// Riverfold: a pretended service that brings packets between players, as Epic's does. For the tests of rv/bridge.h.
#pragma once
#include "rv/bridge.h"
#include <deque>
#include <map>
#include <string>
#include <vector>

namespace pretend {

/** What everybody in this program shares. */
struct Post {
	struct Letter { std::string from; std::vector<uint8_t> bytes; };
	std::map<std::string, std::deque<Letter>> boxes; ///< Who is not in here cannot be reached.
	size_t room = 300;                     ///< So many letters may wait for one player.
	size_t largest = 0;
	int forgotten = 0;
};
struct Friend : rv::online::Service {
	Post &post;
	std::string name;
	bool in = false;
	std::vector<std::string> lost;
	Friend(Post &p, std::string n) : post(p), name(std::move(n)) {}
	~Friend() override { this->post.boxes.erase(this->name); }
	void Begin() override { this->in = true; this->post.boxes[this->name]; }
	std::string Own() const override { return this->in ? this->name : ""; }
	std::string Problem() const override { return ""; }
	bool Send(const std::string &to, const uint8_t *b, size_t n) override
	{
		this->post.largest = std::max(this->post.largest, n);
		auto box = this->post.boxes.find(to);
		if (box == this->post.boxes.end()) { this->lost.push_back(to); return true; }
		if (box->second.size() >= this->post.room) return false;
		box->second.push_back({this->name, {b, b + n}});
		return true;
	}
	void Forget(const std::string &) override { this->post.forgotten++; }
	void Update(const rv::SafeFunction<void(const std::string &, const uint8_t *, size_t)> &heard, const rv::SafeFunction<void(const std::string &)> &ended) override
	{
		if (!this->in) return;
		for (const std::string &who : std::exchange(this->lost, {})) ended(who);
		for (const Post::Letter &l : std::exchange(this->post.boxes[this->name], {})) heard(l.from, l.bytes.data(), l.bytes.size());
	}
};

} // namespace pretend
