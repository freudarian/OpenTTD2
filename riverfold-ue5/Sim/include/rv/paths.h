// Riverfold: names of files and texts. Windows allows names that are no proper text, and the conversions of the standard library throw there: see rv/safe.h.
#pragma once
#include "rv/archive.h"
#include <filesystem>
#include <string>

namespace rv {

/** A path as UTF-8. False when it is no proper text: such a file is not ours. */
inline bool TextOfPath(const std::filesystem::path &file, std::string &out)
{
	const auto &native = file.native();
	if constexpr (sizeof(std::filesystem::path::value_type) == 2) {
		for (size_t i = 0; i < native.size(); i++) {
			const auto c = static_cast<char16_t>(native[i]);
			if (c < 0xD800 || c > 0xDFFF) continue;
			if (c > 0xDBFF || i + 1 >= native.size()) return false;
			if (const auto next = static_cast<char16_t>(native[++i]); next < 0xDC00 || next > 0xDFFF) return false;
		}
	} else for (size_t i = 0; i < native.size(); i++) {
		const auto c = static_cast<unsigned char>(native[i]);
		const int more = c < 0x80 ? 0 : c >= 0xC2 && c < 0xE0 ? 1 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xF0 && c < 0xF5 ? 3 : -1;
		if (more < 0 || i + size_t(more) >= native.size() + (more == 0)) return false;
		for (int k = 0; k < more; k++) if ((static_cast<unsigned char>(native[++i]) & 0xC0) != 0x80) return false;
	}
	const std::u8string all = file.u8string(); // throws: no, because each letter was looked at.
	out.assign(reinterpret_cast<const char *>(all.c_str()), all.size());
	return true;
}
/** The last part of a path as UTF-8. Empty when it is no proper text. */
inline std::string NameOfPath(const std::filesystem::path &file) { std::string out; return TextOfPath(file.filename(), out) ? out : std::string(); }

/** A path from UTF-8. Empty when it is no proper text: then nothing is found there. */
inline std::filesystem::path PathOfText(const std::string &text)
{
	if (!IsText(text)) return {};
	return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t *>(text.data()), text.size())); // throws: no, because the text was looked at.
}

} // namespace rv
