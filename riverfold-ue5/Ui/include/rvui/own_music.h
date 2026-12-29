// Riverfold: the player's own music: MP3 files in a folder on this computer. Nothing of it is saved in a game or sent to anybody.
//
//     auto mine = std::make_shared<OwnMusic>(folder);     // Once, when the program begins. The folder is made when it is not there.
//     on a worker, every 5 seconds or so:   mine->Look(); // Notices new files. The first time it can take a while with many songs; the list grows meanwhile.
//     each picture:                         taste.mine = mine->State();
//
// When the jukebox begins a song with a number of Songs().size() or higher, it is one of these:
//     const OwnSong *song = OwnOf(taste, now.song);
//     auto feed = Feed::Open(song->file);                 // On a worker. Null: it cannot be played, so call mine->Broken(id) and box.Skip().
//     on a worker, some times in a second:  feed->Pump(); // Reads and decodes a small piece.
//     on the thread of the sound:           feed->Take(out, frames); // Never waits for the disk.
#pragma once
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace rvui {

struct OwnSong {
	std::filesystem::path file;
	std::string title, artist;             ///< From the tags, otherwise from the name of the file. The artist may be empty. Good UTF-8.
	double seconds = 0;
	bool gone = false;                     ///< The file is no longer there, or it could not be played. Its number is never used again while the program runs.
};
/** A picture of the folder. Never changed once made. */
struct OwnState {
	std::vector<OwnSong> songs;            ///< Their numbers stay the same: new ones come at the end.
	int32_t bad = 0;                       ///< Files that say they are MP3, but cannot be played.
	bool looked = false;                   ///< The whole folder was read once.
	bool folder = true;                    ///< False: the folder cannot be made or opened.
	int32_t Count() const { int32_t n = 0; for (const OwnSong &s : this->songs) n += !s.gone; return n; }
};

class OwnMusic {
public:
	static constexpr size_t MOST = 5000;   ///< Songs. More files are left out.
	static constexpr int DEEP = 4;         ///< Folders inside each other: people copy whole albums.
	explicit OwnMusic(std::filesystem::path folder);
	void Look();                           ///< On a worker, one at a time. A file that is still being copied comes with the next look.
	void Stop() { this->stop = true; }     ///< The program ends: Look() returns soon.
	void Broken(int32_t song);             ///< The number in OwnState::songs. It is not played again until the file changes.
	std::shared_ptr<const OwnState> State() const;
	const std::filesystem::path &Folder() const { return this->folder; } ///< For the button "Open the folder".
private:
	struct Known { uint64_t size = 0; int64_t time = 0; int32_t song = -1; bool read = false, bad = false; };
	void Publish();
	std::filesystem::path folder;
	std::map<std::filesystem::path, Known> known; ///< Only for Look().
	OwnState now;                          ///< Only for Look().
	mutable std::mutex lock;               ///< For the two below.
	std::shared_ptr<const OwnState> state;
	std::vector<int32_t> broken;
	std::atomic<bool> stop{false};
};

/** One MP3 file, decoded piece by piece. For one thread at a time. */
class SongFile {
public:
	static std::unique_ptr<SongFile> Open(const std::filesystem::path &file); ///< Null: it is no MP3 that can be played.
	~SongFile();
	SongFile(const SongFile &) = delete;
	int Rate() const;                      ///< Samples in a second, such as 44100.
	int Channels() const;                  ///< 1 or 2.
	size_t Read(int16_t *out, size_t frames); ///< A frame is one sample for each channel. Fewer than asked: the song is over.
	double Seconds();                      ///< Of the whole song. Can read the whole file, so only on a worker.
private:
	struct Inside;
	explicit SongFile(std::unique_ptr<Inside> inside);
	std::unique_ptr<Inside> in;
};

/** Between a worker that reads the file, and the thread of the sound that must never wait. About two seconds lie ready. */
class Feed {
public:
	static std::unique_ptr<Feed> Open(const std::filesystem::path &file); ///< With the first piece ready.
	int Rate() const { return this->song->Rate(); }
	int Channels() const { return this->song->Channels(); }
	bool Pump();                           ///< On a worker. False: the whole file has been read.
	size_t Take(int16_t *out, size_t frames); ///< On the thread of the sound. What is not there becomes silence. Gives how many frames were real.
	bool Over() const { return this->ended.load(std::memory_order_acquire) && this->put.load(std::memory_order_acquire) == this->taken.load(std::memory_order_acquire); }
private:
	std::unique_ptr<SongFile> song;
	std::vector<int16_t> ring;
	size_t room = 0;                       ///< Frames.
	std::atomic<uint64_t> put{0}, taken{0}; ///< Frames since the beginning.
	std::atomic<bool> ended{false};
};

struct Label { std::string title, artist; };
Label LabelOf(const std::filesystem::path &file); ///< From the tags, and what is missing from the name.
Label CleanName(const std::string &name);  ///< "03 - Some_Band - Some Song (Official Video) [www.site.com].mp3" gives "Some Song" by "Some Band".

} // namespace rvui
