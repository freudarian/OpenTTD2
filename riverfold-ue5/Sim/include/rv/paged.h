// Riverfold: a long list of which copies share what is the same.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <iterator>
#include <memory>
#include <vector>

namespace rv {

/**
 * A list in pages. A copy costs next to nothing, and a change afterwards costs one page. So a network with a hundred thousand
 * roads can be copied for every plan. Reading is as in a vector. Writing goes through Change(), so that nobody copies a page by accident.
 */
template <class T, size_t PAGE_ = 128>
class Paged {
public:
	static constexpr size_t PAGE = PAGE_;
	Paged() = default;
	Paged(std::initializer_list<T> all) { for (const T &t : all) this->push_back(t); }

	size_t size() const { return this->count; }
	bool empty() const { return this->count == 0; }
	const T &operator[](size_t i) const { return (*this->pages[i / PAGE])[i % PAGE]; }
	const T &back() const { return (*this)[this->count - 1]; }
	T &Change(size_t i)
	{
		std::shared_ptr<Page> &p = this->pages[i / PAGE];
		if (p.use_count() != 1) p = std::make_shared<Page>(*p); else std::atomic_thread_fence(std::memory_order_acquire); // Another thread may just have let go of it.
		return (*p)[i % PAGE];
	}
	void push_back(T t)
	{
		if (this->count % PAGE == 0) this->pages.push_back(std::make_shared<Page>());
		this->count++;
		this->Change(this->count - 1) = std::move(t);
	}
	/** Shorter or longer, where whatever is new is empty. */
	void resize(size_t to)
	{
		while (this->count > to && this->count % PAGE) this->Change(--this->count) = T{};
		if (to < this->count) {
			this->count = (to + PAGE - 1) / PAGE * PAGE;
			this->pages.resize(this->count / PAGE);
			while (this->count > to) this->Change(--this->count) = T{};
		}
		static const std::shared_ptr<Page> none = std::make_shared<Page>(); // One empty page for all.
		while (this->pages.size() < (to + PAGE - 1) / PAGE) this->pages.push_back(none);
		this->count = to;
	}
	void clear() { this->pages.clear(); this->count = 0; }

	/* For work only on what changed. */
	size_t Pages() const { return this->pages.size(); }
	bool SamePage(const Paged &o, size_t page) const { return page < this->pages.size() && page < o.pages.size() && this->pages[page] == o.pages[page]; }
	/** Calls use(i) in order for every place, also behind the end of the shorter one, that may differ. */
	template <class F> void Differences(const Paged &o, F use) const
	{
		for (size_t p = 0; p < std::max(this->pages.size(), o.pages.size()); p++) {
			if (this->SamePage(o, p)) continue;
			for (size_t i = p * PAGE; i < std::min((p + 1) * PAGE, std::max(this->count, o.count)); i++) if (i >= this->count || i >= o.count || !((*this)[i] == o[i])) use(i);
		}
	}

	class const_iterator {
	public:
		using iterator_category = std::forward_iterator_tag;
		using value_type = T;
		using difference_type = ptrdiff_t;
		using pointer = const T *;
		using reference = const T &;
		const_iterator(const Paged *s, size_t i) : list(s), i(i) {}
		const T &operator*() const { return (*this->list)[this->i]; }
		const T *operator->() const { return &**this; }
		const_iterator &operator++() { this->i++; return *this; }
		bool operator==(const const_iterator &o) const { return this->i == o.i; }
	private:
		const Paged *list;
		size_t i;
	};
	const_iterator begin() const { return {this, 0}; }
	const_iterator end() const { return {this, this->count}; }

private:
	using Page = std::array<T, PAGE>;
	std::vector<std::shared_ptr<Page>> pages;
	size_t count = 0;
};

} // namespace rv
