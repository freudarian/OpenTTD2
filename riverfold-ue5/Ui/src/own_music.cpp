// Riverfold: the folder with the player's own music: which files there are, and how they are called.
#include "rvui/own_music.h"
#include "rv/archive.h"
#include "rv/safe.h"
#include <algorithm>
#include <array>
#include <fstream>

namespace rvui {

namespace fs = std::filesystem;

/* ---------------------------------------------------------------- Texts from tags */

static constexpr size_t MOST_LETTERS = 160;

static void Put(std::string &out, uint32_t c)
{
	if (c < 0x80) out += char(c);
	else if (c < 0x800) { out += char(0xC0 | c >> 6); out += char(0x80 | (c & 63)); }
	else if (c < 0x10000) { out += char(0xE0 | c >> 12); out += char(0x80 | (c >> 6 & 63)); out += char(0x80 | (c & 63)); }
	else if (c < 0x110000) { out += char(0xF0 | c >> 18); out += char(0x80 | (c >> 12 & 63)); out += char(0x80 | (c >> 6 & 63)); out += char(0x80 | (c & 63)); }
}
/** No line ends, no spaces around it, and not too long. Empty when it is no good text. */
static std::string Neat(std::string s)
{
	for (char &c : s) if (uint8_t(c) < 32 || c == 127) c = ' ';
	std::string out;
	for (char c : s) if (c != ' ' || (!out.empty() && out.back() != ' ')) out += c;
	while (!out.empty() && out.back() == ' ') out.pop_back();
	if (out.size() > MOST_LETTERS) {
		size_t n = MOST_LETTERS;
		while (n && (uint8_t(out[n]) & 0xC0) == 0x80) n--;
		out.resize(n);
		while (!out.empty() && out.back() == ' ') out.pop_back();
	}
	return rv::IsText(out) ? out : "";
}
static std::string OldText(const uint8_t *p, size_t n) { std::string out; for (size_t i = 0; i < n && p[i]; i++) Put(out, p[i]); return out; } ///< One byte for each letter.
/** The text of an ID3 frame: its first byte says how it is written. Only the first of several. */
static std::string FrameText(const std::vector<uint8_t> &b)
{
	if (b.size() < 2) return "";
	const uint8_t how = b[0];
	if (how == 0) return Neat(OldText(b.data() + 1, b.size() - 1));
	if (how == 3) { std::string s(b.begin() + 1, b.end()); return Neat(s.substr(0, s.find('\0'))); }
	if (how > 3) return "";
	size_t i = 1;
	bool large = how == 2; // The high byte first.
	if (b.size() >= 3 && b[1] == 0xFF && b[2] == 0xFE) { large = false; i = 3; } else if (b.size() >= 3 && b[1] == 0xFE && b[2] == 0xFF) { large = true; i = 3; }
	std::string out;
	auto unit = [&](size_t k) { return uint32_t(large ? b[k] << 8 | b[k + 1] : b[k + 1] << 8 | b[k]); };
	for (; i + 1 < b.size(); i += 2) {
		uint32_t c = unit(i);
		if (!c) break;
		if (c >= 0xD800 && c < 0xDC00 && i + 3 < b.size()) { const uint32_t low = unit(i + 2); if (low >= 0xDC00 && low < 0xE000) { c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00); i += 2; } }
		if (c >= 0xD800 && c < 0xE000) c = '?';
		Put(out, c);
	}
	return Neat(out);
}

static Label TagsOf(std::ifstream &f)
{
	Label out;
	std::array<uint8_t, 10> h{};
	auto read = [&](void *to, size_t n) { f.read(static_cast<char *>(to), std::streamsize(n)); return size_t(f.gcount()) == n; };
	auto safe = [](const uint8_t *p) { return uint32_t(p[0] & 127) << 21 | uint32_t(p[1] & 127) << 14 | uint32_t(p[2] & 127) << 7 | uint32_t(p[3] & 127); };
	auto plain = [](const uint8_t *p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; };
	if (read(h.data(), 10) && h[0] == 'I' && h[1] == 'D' && h[2] == '3' && h[3] >= 2 && h[3] <= 4) {
		const int version = h[3];
		const bool all_split = h[5] & 0x80;
		const uint64_t end = 10 + uint64_t(safe(&h[6]));
		uint64_t at = 10;
		if (h[5] & 0x40 && version > 2) { uint8_t x[4]; if (read(x, 4)) at += version == 4 ? safe(x) : plain(x) + 4; }
		const size_t head = version == 2 ? 6 : 10;
		for (int n = 0; n < 200 && at + head < end && (out.title.empty() || out.artist.empty()); n++) {
			f.clear();
			f.seekg(std::streamoff(at));
			if (!read(h.data(), head) || !h[0]) break;
			const uint64_t size = version == 2 ? uint32_t(h[3]) << 16 | uint32_t(h[4]) << 8 | h[5] : version == 3 ? plain(&h[4]) : safe(&h[4]);
			const std::string name(h.begin(), h.begin() + (version == 2 ? 3 : 4));
			const bool title = name == "TIT2" || name == "TT2", artist = name == "TPE1" || name == "TP1";
			const bool packed = version == 4 ? h[9] & 0x0C : version == 3 && h[9] & 0xC0;
			if ((title || artist) && size > 1 && size < 20000 && !packed) {
				std::vector<uint8_t> b;
				b.resize(size_t(size));
				if (!read(b.data(), b.size())) break;
				if (version == 4 && h[9] & 1 && b.size() > 4) b.erase(b.begin(), b.begin() + 4); // Its length stands before it.
				if (all_split || (version == 4 && h[9] & 2)) { std::vector<uint8_t> joined; for (size_t i = 0; i < b.size(); i++) { joined.push_back(b[i]); if (b[i] == 0xFF && i + 1 < b.size() && !b[i + 1]) i++; } b = std::move(joined); }
				(title ? out.title : out.artist) = FrameText(b);
			}
			at += head + size;
		}
	}
	if (out.title.empty() || out.artist.empty()) {
		std::array<uint8_t, 128> t{};
		f.clear();
		f.seekg(-128, std::ios::end);
		if (f && read(t.data(), t.size()) && t[0] == 'T' && t[1] == 'A' && t[2] == 'G') {
			if (out.title.empty()) out.title = Neat(OldText(&t[3], 30));
			if (out.artist.empty()) out.artist = Neat(OldText(&t[33], 30));
		}
	}
	return out;
}

/* Unreal is built without exceptions, so nothing here may throw: no regular expressions, and no conversion of the library, which stops at names that are no good text. */
static std::string Utf8(const fs::path &p)
{
	std::string out;
	const auto &all = p.native();
	if constexpr (sizeof(all[0]) == 1) out.assign(all.begin(), all.end());
	else for (size_t i = 0; i < all.size(); i++) {
		uint32_t c = uint16_t(all[i]);
		if (c >= 0xD800 && c < 0xDC00 && i + 1 < all.size() && uint16_t(all[i + 1]) >= 0xDC00 && uint16_t(all[i + 1]) < 0xE000) c = 0x10000 + ((c - 0xD800) << 10) + (uint16_t(all[++i]) - 0xDC00);
		Put(out, c >= 0xD800 && c < 0xE000 ? uint32_t('?') : c);
	}
	return out;
}
static std::string Lower(std::string s) { for (char &c : s) if (c >= 'A' && c <= 'Z') c = char(c + 32); return s; }
static bool Digit(char c) { return c >= '0' && c <= '9'; }
/** "[Official Video]" and such things. */
static std::string WithoutNoise(const std::string &s)
{
	static const char *const NOISE[] = {"official", "video", "audio", "lyric", "www.", ".com", ".net", ".org", "kbps", "320", "hq", "hd", "free download", "visualizer", "visualiser", "youtube"};
	std::string out;
	for (size_t i = 0; i < s.size(); i++) {
		if (s[i] == '(' || s[i] == '[' || s[i] == '{') if (const size_t end = s.find_first_of(")]}", i); end != std::string::npos) {
			const std::string inside = Lower(rv::Cut(s, i, end - i));
			if (std::any_of(std::begin(NOISE), std::end(NOISE), [&](const char *n) { return inside.find(n) != std::string::npos; })) { i = end; continue; }
		}
		out += s[i];
	}
	return out;
}
/** Addresses of sites, with the line before or behind them. */
static std::string WithoutSites(const std::string &s)
{
	std::vector<std::string> words;
	bool left = false;
	for (size_t i = 0; i < s.size();) {
		const size_t end = std::min(s.find(' ', i), s.size());
		const std::string word = rv::Cut(s, i, end - i), low = Lower(word);
		i = end + 1;
		if (low.empty()) continue;
		if (low.starts_with("http://") || low.starts_with("https://") || low.starts_with("www.") || (low.size() > 5 && (low.ends_with(".com") || low.ends_with(".net") || low.ends_with(".org")))) { left = true; continue; }
		words.push_back(word);
	}
	if (left) { while (!words.empty() && words.back() == "-") words.pop_back(); while (!words.empty() && words.front() == "-") words.erase(words.begin()); }
	std::string out;
	for (const std::string &w : words) { if (!out.empty()) out += ' '; out += w; }
	return out;
}
/** The number of the song on its album: "03 - ", "7. ", "(12) ", or "04 ". Not that of "1979" or "99 Balloons". */
static std::string WithoutNumber(const std::string &s)
{
	size_t i = !s.empty() && s[0] == '(', digits = i;
	while (i < s.size() && Digit(s[i])) i++;
	digits = i - digits;
	if (!digits || digits > 3) return s;
	bool sign = false;
	const size_t behind = i;
	while (i < s.size() && (s[i] == ' ' || s[i] == '.' || s[i] == ')' || s[i] == '-')) { sign |= s[i] != ' '; i++; }
	if (i == s.size() || i == behind || (!sign && !(digits == 2 && s[0] == '0'))) return s;
	if (Digit(s[i]) && s[i - 1] != ' ') return s; // "9.15" or "24-7".
	return rv::Cut(s, i);
}

Label CleanName(const std::string &file)
{
	std::string s = file;
	if (const size_t dot = s.rfind('.'); dot != std::string::npos && dot > 0 && s.size() - dot <= 5) s.resize(dot);
	std::replace(s.begin(), s.end(), '_', ' ');
	const std::string whole = Neat(s);
	s = Neat(WithoutNumber(Neat(WithoutSites(WithoutNoise(s)))));
	if (s.empty()) s = whole;
	Label out;
	/* "Artist - Title", also with a long line between them. */
	size_t cut = std::string::npos, wide = 3;
	for (const char *line : {" - ", " \xE2\x80\x93 ", " \xE2\x80\x94 "}) if (const size_t at = s.find(line); at < cut) { cut = at; wide = std::string(line).size(); }
	if (cut != std::string::npos && cut > 0 && cut + wide < s.size()) { out.artist = Neat(s.substr(0, cut)); out.title = Neat(rv::Cut(s, cut + wide)); }
	else out.title = s;
	if (out.title.empty()) out.title = "Unknown song";
	return out;
}
Label LabelOf(const fs::path &file)
{
	std::ifstream f(file, std::ios::binary);
	Label tags = f ? TagsOf(f) : Label{};
	if (!tags.title.empty() && !tags.artist.empty()) return tags;
	const Label name = CleanName(Utf8(file.filename()));
	if (tags.title.empty()) tags.title = name.title;
	if (tags.artist.empty()) tags.artist = name.artist;
	return tags;
}

/* ---------------------------------------------------------------- The folder */

OwnMusic::OwnMusic(fs::path where) : folder(std::move(where)), state(std::make_shared<OwnState>()) {}
std::shared_ptr<const OwnState> OwnMusic::State() const { std::lock_guard hold(this->lock); return this->state; }
void OwnMusic::Broken(int32_t song) { std::lock_guard hold(this->lock); this->broken.push_back(song); }
void OwnMusic::Publish()
{
	this->now.bad = 0;
	for (auto &[path, k] : this->known) this->now.bad += k.bad;
	auto next = std::make_shared<const OwnState>(this->now);
	std::lock_guard hold(this->lock);
	this->state = std::move(next);
}

void OwnMusic::Look()
{
	std::error_code e;
	fs::create_directories(this->folder, e);
	bool changed = false;
	const bool there = fs::is_directory(this->folder, e);
	if (there != this->now.folder) { this->now.folder = there; changed = true; }

	/* Those that could not be played. */
	std::vector<int32_t> failed;
	{ std::lock_guard hold(this->lock); failed.swap(this->broken); }
	for (int32_t n : failed) for (auto &[path, k] : this->known) if (k.song == n && !k.bad) { k.bad = true; this->now.songs[size_t(n)].gone = true; changed = true; }

	std::map<fs::path, Known> found;
	bool whole = there;
	if (there) {
		fs::recursive_directory_iterator i(this->folder, fs::directory_options::skip_permission_denied, e), end;
		while (!e && i != end && !this->stop && found.size() < MOST) {
			std::error_code w;
			if (i.depth() >= DEEP) i.disable_recursion_pending();
			const fs::path &p = i->path();
			std::string kind = Utf8(p.extension());
			for (char &c : kind) if (c >= 'A' && c <= 'Z') c = char(c + 32);
			/* Files that begin with a dot are made by other computers, and hold no music. */
			if (kind == ".mp3" && Utf8(p.filename())[0] != '.' && i->is_regular_file(w) && !w) {
				Known k;
				k.size = i->file_size(w);
				if (!w) k.time = int64_t(i->last_write_time(w).time_since_epoch().count());
				if (!w) found[p] = k;
			}
			i.increment(e);
		}
		whole = !e;
	}
	if (this->stop) return;

	/* Gone. When the folder could not be read to its end, nobody knows. */
	if (whole || !there) for (auto k = this->known.begin(); k != this->known.end();) {
		if (found.contains(k->first)) { ++k; continue; }
		if (k->second.song >= 0) this->now.songs[size_t(k->second.song)].gone = true;
		k = this->known.erase(k); changed = true;
	}
	const bool first = !this->now.looked;
	int news = 0;
	for (auto &[path, f] : found) {
		if (this->stop) return;
		auto [k, fresh] = this->known.try_emplace(path, f);
		Known &old = k->second;
		if (!fresh && old.size == f.size && old.time == f.time) { if (old.read) continue; }
		else if (!fresh) { old.size = f.size; old.time = f.time; old.read = false; continue; } // It grows, or was changed: wait until it rests.
		else if (!first) continue;         // New: it may still be on its way here. The next look takes it.
		old.read = true; old.bad = true; changed = true;
		if (old.song >= 0) { this->now.songs[size_t(old.song)].gone = true; old.song = -1; }
		if (auto song = SongFile::Open(path)) {
			OwnSong s;
			s.file = path; s.seconds = song->Seconds();
			if (s.seconds >= 1 && s.seconds < 24 * 3600 && s.seconds * 900 < double(f.size) + 60000) // Not a damaged file that claims many hours: no song has less than 1000 bytes in a second.
			{
				Label l = LabelOf(path);
				s.title = std::move(l.title); s.artist = std::move(l.artist);
				old.song = int32_t(this->now.songs.size()); old.bad = false;
				this->now.songs.push_back(std::move(s));
			}
		}
		if (++news % 20 == 0) this->Publish(); // So that the first ones can play already.
	}
	if (first) { this->now.looked = true; changed = true; }
	if (changed) this->Publish();
}

} // namespace rvui
