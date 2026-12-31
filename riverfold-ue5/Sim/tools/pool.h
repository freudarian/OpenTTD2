// Riverfold: threads for programs without Unreal: the server and the tools.
#pragma once
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace rv {

/** Threads that wait for work. Many may ask at once, also from inside the work: who asks always helps. */
class Pool {
public:
	Pool() { const unsigned n = std::max(1u, std::min(16u, std::thread::hardware_concurrency())); for (unsigned i = 1; i < n; i++) this->threads.emplace_back([this] { this->Work(); }); }
	~Pool() { { std::lock_guard l(this->lock); this->stop = true; } this->wake.notify_all(); for (std::thread &t : this->threads) t.join(); }
	void Do(int count, const std::function<void(int)> &work)
	{
		if (count < 4 || this->threads.empty()) { for (int i = 0; i < count; i++) work(i); return; }
		auto job = std::make_shared<Job>();
		job->count = count; job->work = &work; job->left = count;
		{ std::lock_guard l(this->lock); this->jobs.push_back(job); }
		this->wake.notify_all();
		Help(*job);
		std::unique_lock l(job->lock);
		job->done.wait(l, [&] { return job->left == 0; });
	}
private:
	struct Job { int count = 0; const std::function<void(int)> *work = nullptr; std::atomic<int> next{0}; int left = 0; std::mutex lock; std::condition_variable done; };
	std::vector<std::thread> threads;
	std::deque<std::shared_ptr<Job>> jobs;
	std::mutex lock;
	std::condition_variable wake;
	bool stop = false;
	static void Help(Job &job)
	{
		int did = 0;
		for (int i; (i = job.next++) < job.count; did++) (*job.work)(i);
		if (!did) return;
		std::lock_guard l(job.lock);
		if ((job.left -= did) == 0) job.done.notify_all();
	}
	void Work()
	{
		std::unique_lock l(this->lock);
		for (;;) {
			this->wake.wait(l, [&] { return this->stop || !this->jobs.empty(); });
			if (this->stop) return;
			const std::shared_ptr<Job> job = this->jobs.front();
			if (job->next >= job->count) { this->jobs.pop_front(); continue; }
			l.unlock();
			Help(*job);
			l.lock();
		}
	}
};

} // namespace rv
