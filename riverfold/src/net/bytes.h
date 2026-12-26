/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file bytes.h Values as bytes for the network. The same code writes and reads, so the two cannot differ. */

#ifndef RIVERFOLD_NET_BYTES_H
#define RIVERFOLD_NET_BYTES_H

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace rf::net {

using Bytes = std::vector<uint8_t>;

/** Writes values one after another. */
class ByteWriter {
public:
	static constexpr bool READS = false;
	Bytes data;

	void Raw(const void *from, size_t size)
	{
		const uint8_t *bytes = static_cast<const uint8_t *>(from);
		this->data.insert(this->data.end(), bytes, bytes + size);
	}
	uint32_t Count(size_t count)
	{
		const uint32_t number = static_cast<uint32_t>(count);
		this->Raw(&number, sizeof(number));
		return number;
	}
	void Fail() {}
	bool Failed() const { return false; }
};

/** Reads them back. What comes from the network can be anything, so every size and value is checked. */
class ByteReader {
public:
	static constexpr bool READS = true;

	ByteReader(const uint8_t *data, size_t size) : at(data), end(data + size) {}
	explicit ByteReader(const Bytes &data) : ByteReader(data.data(), data.size()) {}

	void Raw(void *to, size_t size)
	{
		if (this->failed || this->Left() < size) {
			this->failed = true;
			std::memset(to, 0, size);
			return;
		}
		std::memcpy(to, this->at, size);
		this->at += size;
	}
	/** Size of a list, in which each item takes at least one byte. */
	uint32_t Count(size_t)
	{
		uint32_t count = 0;
		this->Raw(&count, sizeof(count));
		if (count > this->Left()) this->failed = true;
		return this->failed ? 0 : count;
	}
	void Fail() { this->failed = true; }
	bool Failed() const { return this->failed; }
	/** Was everything read, and nothing more? */
	bool Succeeded() const { return !this->failed && this->at == this->end; }
	size_t Left() const { return static_cast<size_t>(this->end - this->at); }

private:
	const uint8_t *at;
	const uint8_t *end;
	bool failed = false;
};

namespace detail {
	/** Takes the place of a value of any type but the struct itself. */
	template <typename Towner>
	struct Any {
		template <typename T> requires (!std::is_same_v<std::remove_cvref_t<T>, Towner>)
		operator T() const;
	};
	template <typename T, size_t... Is>
	constexpr bool CanMake(std::index_sequence<Is...>) { return requires { T{(static_cast<void>(Is), Any<T>{})...}; }; }

	constexpr size_t MOST_FIELDS = 20;
	/** Number of members of a plain struct. */
	template <typename T, size_t N = MOST_FIELDS + 1>
	constexpr size_t FieldCount()
	{
		if constexpr (N == 0 || CanMake<T>(std::make_index_sequence<N>{})) return N;
		else return FieldCount<T, N - 1>();
	}

	template <typename T> struct IsVector : std::false_type {};
	template <typename T> struct IsVector<std::vector<T>> : std::true_type {};
}

/** Highest value of an enum. Specialise it for an enum without End, or where End means something. */
template <typename T>
struct EnumLimit {
	static_assert(requires { T::End; }, "Give this enum a limit, because the network cannot trust it.");
	static constexpr auto value = static_cast<std::underlying_type_t<T>>(static_cast<std::underlying_type_t<T>>(T::End) - 1);
};

/** Write or read one value. A plain struct goes member by member, also when somebody adds a member later. */
template <typename Tio, typename T>
void Value(Tio &io, T &value)
{
	if constexpr (std::is_same_v<T, bool>) {
		uint8_t byte = value;
		io.Raw(&byte, 1);
		if (byte > 1) io.Fail();
		if constexpr (Tio::READS) value = byte == 1;
	} else if constexpr (std::is_enum_v<T>) {
		io.Raw(&value, sizeof(T));
		if (static_cast<std::underlying_type_t<T>>(value) > EnumLimit<T>::value) io.Fail();
	} else if constexpr (std::is_floating_point_v<T>) {
		io.Raw(&value, sizeof(T));
		/* Written so that it fails for NaN. */
		if (!(std::abs(value) < 1e9)) io.Fail();
	} else if constexpr (std::is_integral_v<T>) {
		io.Raw(&value, sizeof(T));
	} else if constexpr (std::is_same_v<T, std::string>) {
		const uint32_t size = io.Count(value.size());
		if constexpr (Tio::READS) value.resize(size);
		io.Raw(value.data(), size);
	} else if constexpr (detail::IsVector<T>::value) {
		const uint32_t size = io.Count(value.size());
		if constexpr (Tio::READS) {
			value.clear();
			for (uint32_t i = 0; i < size && !io.Failed(); i++) Value(io, value.emplace_back());
		} else {
			for (auto &item : value) Value(io, item);
		}
	} else {
		static_assert(std::is_aggregate_v<T>, "The network can only send plain structs.");
		constexpr size_t N = detail::FieldCount<T>();
		static_assert(N <= detail::MOST_FIELDS, "This struct has too many members. Add some lines below.");
		[[maybe_unused]] auto visit = [](Tio &to, auto &field) { Value(to, field); };
		[[maybe_unused]] T &item = value;
		if constexpr (N == 1) { auto &[f0] = item; (visit(io, f0)); }
		else if constexpr (N == 2) { auto &[f0, f1] = item; (visit(io, f0), visit(io, f1)); }
		else if constexpr (N == 3) { auto &[f0, f1, f2] = item; (visit(io, f0), visit(io, f1), visit(io, f2)); }
		else if constexpr (N == 4) { auto &[f0, f1, f2, f3] = item; (visit(io, f0), visit(io, f1), visit(io, f2), visit(io, f3)); }
		else if constexpr (N == 5) { auto &[f0, f1, f2, f3, f4] = item; (visit(io, f0), visit(io, f1), visit(io, f2), visit(io, f3), visit(io, f4)); }
		else if constexpr (N == 6) { auto &[f0, f1, f2, f3, f4, f5] = item; (visit(io, f0), visit(io, f1), visit(io, f2), visit(io, f3), visit(io, f4), visit(io, f5)); }
		else if constexpr (N == 7) { auto &[f0, f1, f2, f3, f4, f5, f6] = item; (visit(io, f0), visit(io, f1), visit(io, f2), visit(io, f3), visit(io, f4), visit(io, f5), visit(io, f6)); }
		else if constexpr (N == 8) { auto &[f0, f1, f2, f3, f4, f5, f6, f7] = item; (visit(io, f0), visit(io, f1), visit(io, f2), visit(io, f3), visit(io, f4), visit(io, f5), visit(io, f6), visit(io, f7)); }
		else if constexpr (N == 9) { auto &[f0, f1, f2, f3, f4, f5, f6, f7, f8] = item; (visit(io, f0), visit(io, f1), visit(io, f2), visit(io, f3), visit(io, f4), visit(io, f5), visit(io, f6), visit(io, f7), visit(io, f8)); }
		else if constexpr (N == 10) { auto &[f0, f1, f2, f3, f4, f5, f6, f7, f8, f9] = item; (visit(io, f0), visit(io, f1), visit(io, f2), visit(io, f3), visit(io, f4), visit(io, f5), visit(io, f6), visit(io, f7), visit(io, f8), visit(io, f9)); }
		else if constexpr (N == 11) { auto &[f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10] = item; (visit(io, f0), visit(io, f1), visit(io, f2), visit(io, f3), visit(io, f4), visit(io, f5), visit(io, f6), visit(io, f7), visit(io, f8), visit(io, f9), visit(io, f10)); }
		else if constexpr (N == 12) { auto &[f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11] = item; (visit(io, f0), visit(io, f1), visit(io, f2), visit(io, f3), visit(io, f4), visit(io, f5), visit(io, f6), visit(io, f7), visit(io, f8), visit(io, f9), visit(io, f10), visit(io, f11)); }
		else if constexpr (N == 13) { auto &[f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12] = item; (visit(io, f0), visit(io, f1), visit(io, f2), visit(io, f3), visit(io, f4), visit(io, f5), visit(io, f6), visit(io, f7), visit(io, f8), visit(io, f9), visit(io, f10), visit(io, f11), visit(io, f12)); }
		else if constexpr (N == 14) { auto &[f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13] = item; (visit(io, f0), visit(io, f1), visit(io, f2), visit(io, f3), visit(io, f4), visit(io, f5), visit(io, f6), visit(io, f7), visit(io, f8), visit(io, f9), visit(io, f10), visit(io, f11), visit(io, f12), visit(io, f13)); }
		else if constexpr (N == 15) { auto &[f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14] = item; (visit(io, f0), visit(io, f1), visit(io, f2), visit(io, f3), visit(io, f4), visit(io, f5), visit(io, f6), visit(io, f7), visit(io, f8), visit(io, f9), visit(io, f10), visit(io, f11), visit(io, f12), visit(io, f13), visit(io, f14)); }
		else if constexpr (N == 16) { auto &[f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15] = item; (visit(io, f0), visit(io, f1), visit(io, f2), visit(io, f3), visit(io, f4), visit(io, f5), visit(io, f6), visit(io, f7), visit(io, f8), visit(io, f9), visit(io, f10), visit(io, f11), visit(io, f12), visit(io, f13), visit(io, f14), visit(io, f15)); }
		else if constexpr (N == 17) { auto &[f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16] = item; (visit(io, f0), visit(io, f1), visit(io, f2), visit(io, f3), visit(io, f4), visit(io, f5), visit(io, f6), visit(io, f7), visit(io, f8), visit(io, f9), visit(io, f10), visit(io, f11), visit(io, f12), visit(io, f13), visit(io, f14), visit(io, f15), visit(io, f16)); }
		else if constexpr (N == 18) { auto &[f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17] = item; (visit(io, f0), visit(io, f1), visit(io, f2), visit(io, f3), visit(io, f4), visit(io, f5), visit(io, f6), visit(io, f7), visit(io, f8), visit(io, f9), visit(io, f10), visit(io, f11), visit(io, f12), visit(io, f13), visit(io, f14), visit(io, f15), visit(io, f16), visit(io, f17)); }
		else if constexpr (N == 19) { auto &[f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18] = item; (visit(io, f0), visit(io, f1), visit(io, f2), visit(io, f3), visit(io, f4), visit(io, f5), visit(io, f6), visit(io, f7), visit(io, f8), visit(io, f9), visit(io, f10), visit(io, f11), visit(io, f12), visit(io, f13), visit(io, f14), visit(io, f15), visit(io, f16), visit(io, f17), visit(io, f18)); }
		else if constexpr (N == 20) { auto &[f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19] = item; (visit(io, f0), visit(io, f1), visit(io, f2), visit(io, f3), visit(io, f4), visit(io, f5), visit(io, f6), visit(io, f7), visit(io, f8), visit(io, f9), visit(io, f10), visit(io, f11), visit(io, f12), visit(io, f13), visit(io, f14), visit(io, f15), visit(io, f16), visit(io, f17), visit(io, f18), visit(io, f19)); }
	}
}

/** One of several structs: its number, and then its members. */
template <typename Tio, typename... Ts>
void Value(Tio &io, std::variant<Ts...> &value)
{
	static_assert(sizeof...(Ts) < 256);
	uint8_t number = static_cast<uint8_t>(value.index());
	io.Raw(&number, 1);
	if constexpr (Tio::READS) {
		if (number >= sizeof...(Ts) || io.Failed()) return io.Fail();
		using Maker = void (*)(std::variant<Ts...> &);
		static constexpr Maker MAKERS[] = {[](std::variant<Ts...> &v) { v.template emplace<Ts>(); }...};
		MAKERS[number](value);
	}
	std::visit([&io](auto &item) { Value(io, item); }, value);
}

} // namespace rf::net

#endif /* RIVERFOLD_NET_BYTES_H */
