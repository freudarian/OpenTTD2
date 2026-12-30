// Riverfold: a long list that is nearly the same after each change, such as something for every road of the world.
#pragma once
#include <cstdint>
#include <memory>
#include <vector>

namespace rv {

/** A copy shares all pages, and only the pages in which something is put are made anew. Reading is as quick as from a plain list. */
template <class T> class Pages {
public:
	Pages() = default;
	Pages(const Pages &o) : at(o.at), pages(o.pages), mine(o.pages.size()) {}
	Pages &operator=(const Pages &o) { if (this != &o) { this->at = o.at; this->pages = o.pages; this->mine.assign(o.pages.size(), false); } return *this; }
	size_t size() const { return this->at.size(); }
	const T *operator[](size_t i) const { return i < this->at.size() ? this->at[i] : nullptr; } ///< Null: nothing there.
	void Resize(size_t n) ///< Whatever is above it goes.
	{
		for (size_t i = n; i < this->at.size(); i++) if (this->at[i]) this->Put(i, nullptr);
		this->at.resize(n);
		this->pages.resize((n + PAGE - 1) / PAGE);
		this->mine.resize(this->pages.size());
	}
	void Put(size_t i, std::shared_ptr<const T> thing)
	{
		if (i >= this->at.size()) return;
		std::shared_ptr<Page> &p = this->pages[i / PAGE];
		if (!this->mine[i / PAGE]) { p = p ? std::make_shared<Page>(*p) : std::make_shared<Page>(PAGE); this->mine[i / PAGE] = true; }
		this->at[i] = thing.get();
		(*p)[i % PAGE] = std::move(thing);
	}

private:
	static constexpr size_t PAGE = 128;
	using Page = std::vector<std::shared_ptr<const T>>;
	std::vector<const T *> at;
	std::vector<std::shared_ptr<Page>> pages; ///< They keep the things alive.
	std::vector<bool> mine;                   ///< Made here, so nobody else reads that page.
};

} // namespace rv
