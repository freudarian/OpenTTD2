// Riverfold: decoding one MP3 file. The decoder is dr_mp3 by David Reid: public domain or MIT No Attribution, see the end of third/dr_mp3.h.
#include "rvui/own_music.h"
#include <algorithm>
#include <fstream>

/* Everything of the decoder stays inside this file, because Unreal may bring another copy of it. */
#define DRMP3_API static
#define DRMP3_PRIVATE static
#define DR_MP3_NO_STDIO
#define DR_MP3_IMPLEMENTATION
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#elif defined(_MSC_VER)
#pragma warning(push, 0)
#pragma warning(disable : 4505 4244 4267 4456 4457 4459 4701 4703 4702 6011 6385 6386)
#endif
#include "../third/dr_mp3.h"
#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#elif defined(_MSC_VER)
#pragma warning(pop)
#pragma warning(disable : 4505) // Functions of the decoder that nobody uses here: said at the end of the file.
#endif

namespace rvui {

struct SongFile::Inside {
	std::ifstream file;
	drmp3 mp3{};
	bool open = false;
	int rate = 0, channels = 0;
};
SongFile::SongFile(std::unique_ptr<Inside> inside) : in(std::move(inside)) {}
SongFile::~SongFile() { if (this->in->open) drmp3_uninit(&this->in->mp3); }

static size_t OnRead(void *user, void *out, size_t bytes)
{
	std::ifstream &f = *static_cast<std::ifstream *>(user);
	f.read(static_cast<char *>(out), std::streamsize(bytes));
	return size_t(f.gcount());
}
static drmp3_bool32 OnSeek(void *user, int offset, drmp3_seek_origin origin)
{
	std::ifstream &f = *static_cast<std::ifstream *>(user);
	f.clear();
	f.seekg(offset, origin == DRMP3_SEEK_SET ? std::ios::beg : origin == DRMP3_SEEK_CUR ? std::ios::cur : std::ios::end);
	return !f.fail();
}
static drmp3_bool32 OnTell(void *user, drmp3_int64 *at)
{
	std::ifstream &f = *static_cast<std::ifstream *>(user);
	f.clear();
	*at = drmp3_int64(f.tellg());
	return *at >= 0;
}

std::unique_ptr<SongFile> SongFile::Open(const std::filesystem::path &path)
{
	auto in = std::make_unique<Inside>();
	in->file.open(path, std::ios::binary);
	if (!in->file) return nullptr;
	if (!drmp3_init(&in->mp3, OnRead, OnSeek, OnTell, nullptr, &in->file, nullptr)) return nullptr;
	in->open = true;
	in->rate = int(in->mp3.sampleRate); in->channels = int(in->mp3.channels);
	auto song = std::unique_ptr<SongFile>(new SongFile(std::move(in)));
	if (song->Rate() < 8000 || song->Rate() > 48000 || song->Channels() < 1 || song->Channels() > 2) return nullptr;
	return song;
}
int SongFile::Rate() const { return this->in->rate; }
int SongFile::Channels() const { return this->in->channels; }
size_t SongFile::Read(int16_t *out, size_t frames) { return size_t(drmp3_read_pcm_frames_s16(&this->in->mp3, frames, out)); }
double SongFile::Seconds() { return double(drmp3_get_pcm_frame_count(&this->in->mp3)) / this->in->rate; }

/* ---------------------------------------------------------------- Feed */

std::unique_ptr<Feed> Feed::Open(const std::filesystem::path &file)
{
	auto song = SongFile::Open(file);
	if (!song) return nullptr;
	auto f = std::make_unique<Feed>();
	f->room = size_t(song->Rate()) * 2;
	f->ring.resize(f->room * size_t(song->Channels()));
	f->song = std::move(song);
	f->Pump();
	if (f->put == 0) return nullptr;
	return f;
}
bool Feed::Pump()
{
	const size_t wide = size_t(this->Channels());
	uint64_t at = this->put.load(std::memory_order_relaxed);
	while (!this->ended.load(std::memory_order_relaxed)) {
		const size_t free = this->room - size_t(at - this->taken.load(std::memory_order_acquire));
		const size_t begin = size_t(at % this->room), many = std::min({free, this->room - begin, size_t(8192)});
		if (!many) return true;
		const size_t got = this->song->Read(this->ring.data() + begin * wide, many);
		at += got;
		this->put.store(at, std::memory_order_release);
		if (got < many) this->ended.store(true, std::memory_order_release);
	}
	return false;
}
size_t Feed::Take(int16_t *out, size_t frames)
{
	const size_t wide = size_t(this->Channels());
	const uint64_t at = this->taken.load(std::memory_order_relaxed);
	const size_t many = size_t(std::min<uint64_t>(frames, this->put.load(std::memory_order_acquire) - at));
	const size_t begin = size_t(at % this->room), first = std::min(many, this->room - begin);
	std::copy_n(this->ring.data() + begin * wide, first * wide, out);
	std::copy_n(this->ring.data(), (many - first) * wide, out + first * wide);
	std::fill(out + many * wide, out + frames * wide, int16_t(0));
	this->taken.store(at + many, std::memory_order_release);
	return many;
}

} // namespace rvui
